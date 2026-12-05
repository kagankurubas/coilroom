#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"
#include "blocks/PassThroughBlock.h"

namespace
{
    // State XML'inde zincir sirasinin tutuldugu attribute.
    const juce::Identifier chainOrderProperty { "chainOrder" };

    // Varsayilan zincir. ID'ler parametre ID'lerine ve kayitli state'e girer:
    // yayinlandiktan sonra degistirmeyin. Liste sirasi = varsayilan sinyal sirasi.
    // Simdilik hepsi yer tutucu; gercek bloklar yazildikca burada degisecek.
    EffectChain::BlockList createDefaultBlocks()
    {
        EffectChain::BlockList blocks;
        blocks.push_back (std::make_unique<PassThroughBlock> ("gate",   "Gate"));
        blocks.push_back (std::make_unique<PassThroughBlock> ("drive",  "Drive"));
        blocks.push_back (std::make_unique<PassThroughBlock> ("amp",    "Amp"));
        blocks.push_back (std::make_unique<PassThroughBlock> ("eq",     "EQ"));
        blocks.push_back (std::make_unique<PassThroughBlock> ("delay",  "Delay"));
        blocks.push_back (std::make_unique<PassThroughBlock> ("reverb", "Reverb"));
        return blocks;
    }
}

MultiFxProcessor::MultiFxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::mono(),   true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      chain (createDefaultBlocks()),
      parameters (*this, nullptr, "PARAMETERS", Params::createLayout (chain))
{
    inputGainDb  = parameters.getRawParameterValue (Params::ID::inputGain.getParamID());
    outputGainDb = parameters.getRawParameterValue (Params::ID::outputGain.getParamID());
    jassert (inputGainDb != nullptr && outputGainDb != nullptr);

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
    // Sadece mono gitar girisi -> stereo cikis.
    return layouts.getMainInputChannelSet()  == juce::AudioChannelSet::mono()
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

    // Giris kanal 0'da (mono).
    inputGain.process (buffer.getWritePointer (0), numSamples);
    inputMeter.pushPeak (buffer.getMagnitude (0, 0, numSamples));

    // Zincir mono baslar, cikisi her zaman ilk 2 kanala yazar (mono -> stereo dahil).
    chain.process (buffer);

    outputGain.process (buffer, numSamples);
    outputMeter.pushPeak (buffer.getMagnitude (0, numSamples));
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

    parameters.replaceState (state);
    setChainOrder (ChainOrder::fromString (orderText, chain.getBlockIds()));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MultiFxProcessor();
}
