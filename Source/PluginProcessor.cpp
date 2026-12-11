#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "preset/ChainState.h"
#include "dsp/OutputLimiter.h"
#include "blocks/AmpBlock.h"
#include "blocks/CabBlock.h"
#include "blocks/DelayBlock.h"
#include "blocks/DriveBlock.h"
#include "blocks/FuzzBlock.h"
#include "blocks/EqBlock.h"
#include "blocks/GateBlock.h"
#include "blocks/ModulationBlock.h"
#include "blocks/ReverbBlock.h"

namespace
{
    // Host state'inde son yuklenen/kaydedilen preset'in adi (sadece gosterim icin).
    const juce::Identifier presetNameProperty { "presetName" };
    const juce::Identifier presetModifiedProperty { "presetModified" };

    // Varsayilan zincir. ID'ler parametre ID'lerine ve kayitli state'e girer:
    // yayinlandiktan sonra degistirmeyin. Liste sirasi = varsayilan sinyal sirasi.
    EffectChain::BlockList createDefaultBlocks()
    {
        EffectChain::BlockList blocks;
        blocks.push_back (std::make_unique<GateBlock>());
        blocks.push_back (std::make_unique<FuzzBlock>());
        blocks.push_back (std::make_unique<DriveBlock>());
        blocks.push_back (std::make_unique<AmpBlock>());
        blocks.push_back (std::make_unique<CabBlock>());
        blocks.push_back (std::make_unique<EqBlock>());
        blocks.push_back (std::make_unique<ModulationBlock>());
        blocks.push_back (std::make_unique<DelayBlock>());
        blocks.push_back (std::make_unique<ReverbBlock>());
        return blocks;
    }
}

// Standalone'da giris STEREO: JUCE'un Standalone ses ayarlari penceresi
// kanallari hep cift ("Input 1 + 2") gosteriyor, tek kanal secilemiyor.
// Iki kanali da alip gitarin oldugu kanali "Input Channel" ile seciyoruz.
// Plugin (VST3) olarak mono kalir; host isterse stereo da kabul edilir.
juce::AudioProcessor::BusesProperties MultiFxProcessor::makeBuses()
{
    const auto isStandalone = juce::PluginHostType::getPluginLoadedAs()
                              == juce::AudioProcessor::wrapperType_Standalone;

    return BusesProperties()
        .withInput  ("Input",  isStandalone ? juce::AudioChannelSet::stereo()
                                            : juce::AudioChannelSet::mono(), true)
        .withOutput ("Output", juce::AudioChannelSet::stereo(), true);
}

MultiFxProcessor::MultiFxProcessor()
    : AudioProcessor (makeBuses()),
      chain (createDefaultBlocks()),
      parameters (*this, nullptr, "PARAMETERS", Params::createLayout (chain)),
      presetManager (parameters, chain, [this] (const ChainOrder& order) { setChainOrder (order); },
                     PresetManager::getDefaultUserDirectory())
{
    inputGainDb  = parameters.getRawParameterValue (Params::ID::inputGain.getParamID());
    outputGainDb = parameters.getRawParameterValue (Params::ID::outputGain.getParamID());
    inputChannel = parameters.getRawParameterValue (Params::ID::inputChannel.getParamID());
    jassert (inputGainDb != nullptr && outputGainDb != nullptr && inputChannel != nullptr);

    chain.attachParameters (parameters);

    presetManager.addChangeListener (this);
    refreshProgramCache();
    startTimerHz (20); // Program Change gecikmesi en fazla ~50 ms
}

MultiFxProcessor::~MultiFxProcessor()
{
    stopTimer();
    presetManager.removeChangeListener (this);
}

//==============================================================================
// Preset'ler = host program'lari.
void MultiFxProcessor::setCurrentProgram (int index)
{
    // Host projeyi acarken kayitli program'i tekrar secebilir: ayni preset'i
    // yeniden yuklemek projede kaydedilmis degisiklikleri silerdi.
    if (index != currentProgramIndex.load())
        pendingProgram.push (index);
}

const juce::String MultiFxProcessor::getProgramName (int index)
{
    const juce::ScopedLock lock (programNamesLock);
    return programNames[index]; // aralik disi: bos string
}

void MultiFxProcessor::timerCallback()
{
    // Basarisizsa (bos yuva) sessizce yok sayilir: canli calarken dialog acilmaz.
    if (const auto program = pendingProgram.take(); program >= 0)
        presetManager.loadByIndex (program);
}

void MultiFxProcessor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refreshProgramCache();
    updateHostDisplay (ChangeDetails().withProgramChanged (true));
}

void MultiFxProcessor::refreshProgramCache()
{
    const auto presets = presetManager.getPresets();

    juce::StringArray names;
    for (const auto& preset : presets)
        if (names.size() < numPrograms)
            names.add (preset.name);

    {
        const juce::ScopedLock lock (programNamesLock);
        programNames.swapWith (names);
    }

    currentProgramIndex.store (presetManager.indexOfCurrent (presets));
}

//==============================================================================
void MultiFxProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // Audio thread baslamadan once cagrilir: allocation/hazirlik burada yapilir.
    // Smoother'lari mevcut parametre degerine "snap" ediyoruz ki playback
    // basladiginda 0 dB'den hedefe dogru bir fade duyulmasin.
    inputGain.prepare  (sampleRate, inputGainDb->load());
    outputGain.prepare (sampleRate, outputGainDb->load());
    chain.prepare (sampleRate, samplesPerBlock);

    tunerMuteGain.reset (sampleRate, 0.01);
    tunerMuteGain.setCurrentAndTargetValue (tunerActive.load() && tunerMute.load() ? 0.0f : 1.0f);
}

bool MultiFxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Mono (veya kanal secilebilen stereo) giris -> stereo cikis.
    const auto input = layouts.getMainInputChannelSet();
    return (input == juce::AudioChannelSet::mono() || input == juce::AudioChannelSet::stereo())
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

//==============================================================================
// AUDIO THREAD. Burada: allocation yok (new, vector::push_back, String olusturma),
// lock yok (mutex, MessageManagerLock), sistem cagrisi / dosya / log yok.
void MultiFxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    // Program Change: sadece numarayi kaydet; yukleme message thread'de (timerCallback).
    pendingProgram.push (ProgramChange::findLast (midi));

    // Cok kucuk float'lar (denormal) CPU'da 100x yavas islenir; FTZ/DAZ aciyoruz.
    juce::ScopedNoDenormals noDenormals;

    const auto numSamples = buffer.getNumSamples();
    const auto numInputs  = getTotalNumInputChannels();
    const auto numOutputs = getTotalNumOutputChannels();

    // Giris olmayan cikis kanallarinda onceki block'tan kalan cop olabilir.
    for (int channel = numInputs; channel < numOutputs; ++channel)
        buffer.clear (channel, 0, numSamples);

    if (numSamples == 0 || numInputs == 0)
        return;

    // Parametreleri block basina bir kez oku. relaxed yeterli: tek bir float
    // degeri okuyoruz, baska verilerle siralama garantisine ihtiyac yok.
    inputGain.setTargetDecibels  (inputGainDb->load  (std::memory_order_relaxed));
    outputGain.setTargetDecibels (outputGainDb->load (std::memory_order_relaxed));

    // Giris stereo ise secilen kanali kanal 0'a al: zincirin geri kalani hep
    // kanal 0'dan mono okur. Kanal 1'deki diger giris (or. mikrofon) zincir
    // tarafindan uzerine yazilir, cikisa sizmaz.
    if (numInputs > 1 && juce::roundToInt (inputChannel->load (std::memory_order_relaxed)) == 1)
        buffer.copyFrom (0, 0, buffer.getReadPointer (1), numSamples);

    const auto tunerOn = tunerActive.load (std::memory_order_relaxed);
    if (tunerOn)
        tunerInput.push (buffer.getReadPointer (0), numSamples); // sadece kopya: lock/allocation yok

    inputGain.process (buffer.getWritePointer (0), numSamples);
    inputMeter.pushPeak (buffer.getMagnitude (0, 0, numSamples));

    // Host tempo'su (delay sync). getPosition() processBlock icinden cagrilmak
    // icin tasarlanmis: lock/allocation yok. Standalone'da play head yok -> 0.
    double hostBpm = 0.0;
    if (auto* currentPlayHead = getPlayHead())
        if (const auto position = currentPlayHead->getPosition())
            if (const auto bpm = position->getBpm())
                hostBpm = *bpm;

    for (int i = 0; i < chain.getNumBlocks(); ++i)
        chain.getBlock (i).setHostTempo (hostBpm);

    // Zincir mono baslar, cikisi her zaman ilk 2 kanala yazar (mono -> stereo dahil).
    chain.process (buffer);

    outputGain.process (buffer, numSamples);

    // Meter limiter ONCESINI gosterir: kirmizi = limiter calisiyor, seviyeyi kis.
    outputMeter.pushPeak (buffer.getMagnitude (0, numSamples));

    for (int channel = 0; channel < numOutputs; ++channel)
        OutputLimiter::process (buffer.getWritePointer (channel), numSamples);

    // Tuner Mute: zincir calismaya devam eder (kuyruklar dogal biter), sadece cikis kisilir.
    tunerMuteGain.setTargetValue (tunerOn && tunerMute.load (std::memory_order_relaxed) ? 0.0f : 1.0f);
    if (tunerMuteGain.isSmoothing() || tunerMuteGain.getTargetValue() < 1.0f)
        tunerMuteGain.applyGain (buffer, numSamples);
}

//==============================================================================
void MultiFxProcessor::setChainOrder (const ChainOrder& newOrder)
{
    if (newOrder == chain.getRequestedOrder())
        return;

    chain.requestOrder (newOrder);
    chainOrderChanged.sendChangeMessage();
}

//==============================================================================
juce::AudioProcessorEditor* MultiFxProcessor::createEditor()
{
    return new MultiFxEditor (*this);
}

//==============================================================================
// Host'un projeyi kaydedip geri yuklemesi icin. Preset'lerle ayni format
// (ChainState), ama global ayarlar (input/output gain, giris kanali) dahil.
// Audio thread'de cagrilmaz; allocation serbest.
void MultiFxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = ChainState::capture (parameters, chain, ChainState::Scope::everything);
    state.setProperty (presetNameProperty, presetManager.getCurrentPresetName(), nullptr);
    state.setProperty (presetModifiedProperty, presetManager.isModified(), nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void MultiFxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    auto state = juce::ValueTree::fromXml (*xml);
    const auto presetName = state.getProperty (presetNameProperty).toString();
    const auto presetModified = (bool) state.getProperty (presetModifiedProperty, false);
    state.removeProperty (presetNameProperty, nullptr);
    state.removeProperty (presetModifiedProperty, nullptr);

    if (const auto order = ChainState::restore (state, parameters, chain, ChainState::Scope::everything))
    {
        // Proje yuklenmeden once gelmis bir program istegi projenin uzerine yazmasin.
        pendingProgram.take();

        setChainOrder (*order);
        presetManager.restoreSession (presetName, presetModified);
        refreshProgramCache(); // hemen: host hemen ardindan getCurrentProgram sorabilir
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MultiFxProcessor();
}
