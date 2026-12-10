#pragma once

#include "chain/EffectBlock.h"
#include "dsp/NoiseGate.h"
#include "dsp/PeakMeterSource.h"

#include <atomic>

// Noise gate blogu. Varsayilan yeri zincirin basi: gurultuyu amp'in gain'i
// buyutmeden once keser ve gitarin gercek dinamigini gorur.
class GateBlock final : public EffectBlock
{
public:
    GateBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    juce::String getDescription() const override
    {
        return "Noise gate: silences hiss and hum between notes. Lower threshold = opens for quieter playing; Range = how far it turns down.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    struct ParameterSources
    {
        const std::atomic<float>* thresholdDb = nullptr;
        const std::atomic<float>* holdMs      = nullptr;
        const std::atomic<float>* releaseMs   = nullptr;
        const std::atomic<float>* rangeDb     = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

    //==============================================================================
    // GUI gostergesi icin (lock-free; GUI thread okur, audio thread yazar).
    PeakMeterSource& getDetectorLevel() noexcept { return detectorLevel; }
    bool isOpenForDisplay() const noexcept { return openForDisplay.load (std::memory_order_relaxed); }
    float getThresholdDb() const noexcept;

    static constexpr float minThresholdDb = -90.0f;
    static constexpr float maxThresholdDb = -20.0f;

private:
    NoiseGate::Settings readSettings() const noexcept;

    NoiseGate gate;
    ParameterSources parameterSources;

    PeakMeterSource detectorLevel;
    std::atomic<bool> openForDisplay { false };
};
