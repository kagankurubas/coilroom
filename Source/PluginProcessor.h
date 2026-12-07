#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "chain/EffectChain.h"
#include "dsp/GainStage.h"
#include "dsp/PeakMeterSource.h"
#include "preset/PresetManager.h"

class MultiFxProcessor final : public juce::AudioProcessor
{
public:
    MultiFxProcessor();
    ~MultiFxProcessor() override = default;

    //==============================================================================
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    //==============================================================================
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    const juce::String getName() const override { return JucePlugin_Name; }

    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    int getNumPrograms() override    { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    //==============================================================================
    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    //==============================================================================
    juce::AudioProcessorValueTreeState& getValueTreeState() noexcept { return parameters; }
    PeakMeterSource& getInputMeter() noexcept  { return inputMeter; }
    PeakMeterSource& getOutputMeter() noexcept { return outputMeter; }

    // Blok seti sabit oldugu icin GUI'den okunmasi thread-safe. Non-const surum,
    // bloklarin message-thread API'leri icin (or. CabBlock IR yukleme).
    const EffectChain& getChain() const noexcept { return chain; }
    EffectChain& getChain() noexcept { return chain; }

    // Zincir sirasi (message thread). Sira host parametresi degil, plugin
    // state'inin parcasi. Degisince chainOrderChanged async bildirim yapar.
    ChainOrder getChainOrder() const noexcept { return chain.getRequestedOrder(); }
    void setChainOrder (const ChainOrder& newOrder);
    juce::ChangeBroadcaster chainOrderChanged;

    PresetManager& getPresetManager() noexcept { return presetManager; }

private:
    static BusesProperties makeBuses();

    // Uye sirasi onemli: parametre layout'u zincirdeki bloklardan uretildigi
    // icin 'chain', 'parameters'dan ONCE tanimlanmali (once o olusturulur).
    EffectChain chain;
    juce::AudioProcessorValueTreeState parameters;
    PresetManager presetManager; // parameters ve chain'den SONRA

    // APVTS'in parametre degerlerini tuttugu atomic'lere constructor'da bir kez
    // pointer aliyoruz. processBlock icinde string ile arama (getRawParameterValue)
    // yapmak hem yavas hem de String karsilastirmasi demek.
    std::atomic<float>* inputGainDb  = nullptr;
    std::atomic<float>* outputGainDb = nullptr;
    std::atomic<float>* inputChannel = nullptr; // 0 = Input 1, 1 = Input 2

    GainStage inputGain;
    GainStage outputGain;

    PeakMeterSource inputMeter;
    PeakMeterSource outputMeter;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultiFxProcessor)
};
