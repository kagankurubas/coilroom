#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Parameters.h"

MultiFxProcessor::MultiFxProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::mono(),   true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", Params::createLayout())
{
    inputGainDb  = parameters.getRawParameterValue (Params::ID::inputGain.getParamID());
    outputGainDb = parameters.getRawParameterValue (Params::ID::outputGain.getParamID());
    jassert (inputGainDb != nullptr && outputGainDb != nullptr);
}

//==============================================================================
void MultiFxProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    // Audio thread baslamadan once cagrilir: allocation/hazirlik burada yapilir.
    // Smoother'lari mevcut parametre degerine "snap" ediyoruz ki playback
    // basladiginda 0 dB'den hedefe dogru bir fade duyulmasin.
    inputGain.prepare  (sampleRate, inputGainDb->load());
    outputGain.prepare (sampleRate, outputGainDb->load());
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

    if (numSamples == 0 || numInputs == 0)
    {
        buffer.clear();
        return;
    }

    // Parametreleri block basina bir kez oku. relaxed yeterli: tek bir float
    // degeri okuyoruz, baska verilerle siralama garantisine ihtiyac yok.
    inputGain.setTargetDecibels  (inputGainDb->load  (std::memory_order_relaxed));
    outputGain.setTargetDecibels (outputGainDb->load (std::memory_order_relaxed));

    // Mono isleme: tum zincir kanal 0 uzerinde calisir.
    auto* mono = buffer.getWritePointer (0);

    inputGain.process (mono, numSamples);
    inputMeter.pushPeak (buffer.getMagnitude (0, 0, numSamples));

    // ---- Ileride: effect chain / amp model burada (mono, in-place) ----

    outputGain.process (mono, numSamples);
    outputMeter.pushPeak (buffer.getMagnitude (0, 0, numSamples));

    // Mono -> stereo: kanal 0'i diger cikis kanallarina kopyala.
    for (int channel = 1; channel < numOutputs; ++channel)
        buffer.copyFrom (channel, 0, mono, numSamples);
}

//==============================================================================
juce::AudioProcessorEditor* MultiFxProcessor::createEditor()
{
    return new MultiFxEditor (*this);
}

//==============================================================================
// Host'un projeyi kaydedip geri yuklemesi icin (preset sistemi degil).
// Message thread'de cagrilir, allocation serbest.
void MultiFxProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = parameters.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void MultiFxProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
            parameters.replaceState (juce::ValueTree::fromXml (*xml));
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MultiFxProcessor();
}
