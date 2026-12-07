#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "chain/EffectChain.h"
#include "dsp/GainStage.h"
#include "dsp/PeakMeterSource.h"
#include "preset/PresetManager.h"
#include "preset/ProgramChange.h"
#include "tuner/TunerInput.h"

class MultiFxProcessor final : public juce::AudioProcessor,
                               private juce::Timer,
                               private juce::ChangeListener
{
public:
    MultiFxProcessor();
    ~MultiFxProcessor() override;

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

    bool acceptsMidi() const override  { return true; } // Program Change -> preset
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    //==============================================================================
    // Host program'lari = preset listesi (getPresets sirasi: once factory, sonra
    // kullanici). Sayi sabit 128 (MIDI Program Change araligi; VST3 bunu
    // baslangicta bir kez okur), bos yuvalarin adi bos. setCurrentProgram
    // herhangi bir thread'den gelebilir: sadece istegi kuyruga yazar.
    int getNumPrograms() override    { return numPrograms; }
    int getCurrentProgram() override { return juce::jmax (0, currentProgramIndex.load()); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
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

    // Tuner (message thread ayarlar, audio thread okur). Acikken giris sinyali
    // (secilen kanal, input gain'den once) TunerInput'a kopyalanir; Mute aciksa
    // cikis ~10 ms'de tiksiz kisilir. Kapaliyken audio thread'e maliyeti yok.
    const TunerInput& getTunerInput() const noexcept { return tunerInput; }
    void setTunerActive (bool active) noexcept { tunerActive.store (active, std::memory_order_relaxed); }
    void setTunerMute (bool mute) noexcept     { tunerMute.store (mute, std::memory_order_relaxed); }
    bool isTunerMuted() const noexcept         { return tunerMute.load (std::memory_order_relaxed); }

private:
    static BusesProperties makeBuses();

    static constexpr int numPrograms = 128;

    void timerCallback() override;                                  // bekleyen Program Change'i yukler
    void changeListenerCallback (juce::ChangeBroadcaster*) override; // preset degisti
    void refreshProgramCache();

    // Uye sirasi onemli: parametre layout'u zincirdeki bloklardan uretildigi
    // icin 'chain', 'parameters'dan ONCE tanimlanmali (once o olusturulur).
    EffectChain chain;
    juce::AudioProcessorValueTreeState parameters;
    PresetManager presetManager; // parameters ve chain'den SONRA

    ProgramChange::Pending pendingProgram;
    juce::CriticalSection programNamesLock; // host thread'leri icin (audio thread kullanmaz)
    juce::StringArray programNames;
    std::atomic<int> currentProgramIndex { -1 };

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

    TunerInput tunerInput; // ~128 KB sabit halka: allocation yok
    std::atomic<bool> tunerActive { false }, tunerMute { false };
    juce::SmoothedValue<float> tunerMuteGain { 1.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultiFxProcessor)
};
