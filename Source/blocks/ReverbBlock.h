#pragma once

#include "chain/EffectBlock.h"
#include "dsp/Biquad.h"
#include "reverb/ReverbAlgorithm.h"

#include <array>
#include <atomic>

// Reverb blogu: tip secici (Room, Hall, Vintage) + ortak kontroller.
//
//   in --+-------------------------------------------------------(+)--> out
//        |                                                         ^
//        +-> mono -> * giris (trails) -> pre-delay -> [algoritma] -> low cut -> * mix
//
// - On/off'u kendi yonetir (Delay ile ayni): kapatilinca girise yeni ses
//   girmez; Trails aciksa kuyruk doga sonar, kapaliysa ~50 ms'de kisilir.
//   Kuyruk bitince blok bosta kalir (CPU harcamaz).
// - Tip degisimi: wet kisa bir fade ile kisilir, yeni algoritma temiz
//   baslar, wet geri acilir (dry hic kesilmez).
class ReverbBlock final : public EffectBlock
{
public:
    ReverbBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    juce::String getDescription() const override
    {
        return "Reverb. Room, Hall, or Vintage (plate-like). Decay in seconds, Pre-Delay before the reverb starts, Tone = high-frequency damping, Low Cut, Mix.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    bool producesStereo() const noexcept override   { return true; }
    bool handlesOwnBypass() const noexcept override { return true; }
    void setEnabled (bool shouldBeEnabled) noexcept override;

    struct ParameterSources
    {
        const std::atomic<float>* type        = nullptr;
        const std::atomic<float>* decay       = nullptr; // sn
        const std::atomic<float>* preDelayMs  = nullptr;
        const std::atomic<float>* toneHz      = nullptr;
        const std::atomic<float>* lowCutHz    = nullptr;
        const std::atomic<float>* mixPercent  = nullptr;
        const std::atomic<float>* trails      = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

    int getNumTypes() const noexcept   { return (int) algorithms.size(); }
    int getActiveType() const noexcept { return activeType; }
    bool isIdle() const noexcept       { return idle; }

    static constexpr float maxPreDelayMs = 250.0f;

private:
    struct Settings
    {
        int type;
        ReverbSettings reverb;
        float preDelayMs, lowCutHz, mix;
        bool trails;
    };

    Settings readSettings() const noexcept;
    void applySettings (const Settings&) noexcept;
    void processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept;
    void clearTail() noexcept;

    static constexpr int controlBlockSize = 32;

    std::vector<ReverbAlgorithmEntry> algorithms;
    ParameterSources parameterSources;
    double sampleRate = 44100.0;

    int activeType = 0;
    bool enabled = true;
    bool idle = false;
    int silentSamples = 0;

    ReverbDelay preDelay;
    Biquad lowCut;
    float currentLowCutHz = -1.0f;

    using Smoother = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;
    Smoother inputGain, wetGain, mix, typeFade, preDelaySamples;

    std::array<float, controlBlockSize> monoScratch {}, wetLeftScratch {}, wetRightScratch {};
};
