#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "chain/StateMigration.h"
#include "dsp/OutputLimiter.h"
#include "blocks/AmpBlock.h"
#include "blocks/CabBlock.h"
#include "blocks/DelayBlock.h"
#include "blocks/DriveBlock.h"
#include "blocks/GateBlock.h"
#include "blocks/ModulationBlock.h"
#include "blocks/PassThroughBlock.h"
#include "blocks/ReverbBlock.h"

namespace
{
    // State XML'inde zincir sirasinin tutuldugu attribute.
    const juce::Identifier chainOrderProperty { "chainOrder" };

    // Bloklarin parametre olmayan ayarlari: <BLOCKS><BLOCK id="cab" irFile="..."/></BLOCKS>
    const juce::Identifier blocksTag { "BLOCKS" };
    const juce::Identifier blockTag  { "BLOCK" };
    const juce::Identifier blockIdProperty { "id" };

    // Varsayilan zincir. ID'ler parametre ID'lerine ve kayitli state'e girer:
    // yayinlandiktan sonra degistirmeyin. Liste sirasi = varsayilan sinyal sirasi.
    // PassThroughBlock = henuz yazilmamis blok; gercekleri yazildikca degisecek.
    EffectChain::BlockList createDefaultBlocks()
    {
        EffectChain::BlockList blocks;
        blocks.push_back (std::make_unique<GateBlock>());
        blocks.push_back (std::make_unique<DriveBlock>());
        blocks.push_back (std::make_unique<AmpBlock>());
        blocks.push_back (std::make_unique<CabBlock>());
        blocks.push_back (std::make_unique<PassThroughBlock> ("eq",     "EQ"));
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
      parameters (*this, nullptr, "PARAMETERS", Params::createLayout (chain))
{
    inputGainDb  = parameters.getRawParameterValue (Params::ID::inputGain.getParamID());
    outputGainDb = parameters.getRawParameterValue (Params::ID::outputGain.getParamID());
    inputChannel = parameters.getRawParameterValue (Params::ID::inputChannel.getParamID());
    jassert (inputGainDb != nullptr && outputGainDb != nullptr && inputChannel != nullptr);

    chain.attachParameters (parameters);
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
void MultiFxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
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

    inputGain.process (buffer.getWritePointer (0), numSamples);
    inputMeter.pushPeak (buffer.getMagnitude (0, 0, numSamples));

    // Zincir mono baslar, cikisi her zaman ilk 2 kanala yazar (mono -> stereo dahil).
    chain.process (buffer);

    outputGain.process (buffer, numSamples);

    // Meter limiter ONCESINI gosterir: kirmizi = limiter calisiyor, seviyeyi kis.
    outputMeter.pushPeak (buffer.getMagnitude (0, numSamples));

    for (int channel = 0; channel < numOutputs; ++channel)
        OutputLimiter::process (buffer.getWritePointer (channel), numSamples);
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
// Host'un projeyi kaydedip geri yuklemesi icin (preset sistemi degil).
// Audio thread'de cagrilmaz; allocation serbest.
void MultiFxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // copyState() derin kopya dondurur: sira bilgisini paylasilan state'e degil
    // bu kopyaya yaziyoruz, boylece baska thread'lerle yaris olmaz.
    auto state = parameters.copyState();
    state.setProperty (chainOrderProperty, chain.getRequestedOrder().toString (chain.getBlockIds()), nullptr);

    juce::ValueTree blocks (blocksTag);
    for (int i = 0; i < chain.getNumBlocks(); ++i)
    {
        juce::ValueTree blockState (blockTag);
        blockState.setProperty (blockIdProperty, chain.getBlock (i).getId(), nullptr);
        chain.getBlock (i).saveState (blockState);
        blocks.appendChild (blockState, nullptr);
    }
    state.appendChild (blocks, nullptr);

    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void MultiFxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr || ! xml->hasTagName (parameters.state.getType()))
        return;

    auto state = juce::ValueTree::fromXml (*xml);

    // Eski/eksik/bozuk sira bilgisi de gecerli bir siraya donusur (fromString).
    const auto orderText = state.getProperty (chainOrderProperty).toString();
    state.removeProperty (chainOrderProperty, nullptr);

    // Blok ayarlarini APVTS state'ine karistirmadan ayir.
    const auto blocks = state.getChildWithName (blocksTag);
    state.removeChild (blocks, nullptr);

    // Eksik parametreler varsayilana; kayit aninda yazilmamis bloklar kapali.
    StateMigration::prepareForLoad (state, parameters, chain);

    parameters.replaceState (state);
    setChainOrder (ChainOrder::fromString (orderText, chain.getBlockIds()));

    // Eski projede blogun kaydi yoksa gecersiz ValueTree gider: blok varsayilana doner.
    for (int i = 0; i < chain.getNumBlocks(); ++i)
        chain.getBlock (i).loadState (blocks.getChildWithProperty (blockIdProperty, chain.getBlock (i).getId()));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MultiFxProcessor();
}
