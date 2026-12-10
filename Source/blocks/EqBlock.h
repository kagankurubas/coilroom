#pragma once

#include "chain/EffectBlock.h"
#include "eq/GuitarEq.h"

#include <atomic>

// 5 bantli parametrik EQ blogu (bkz. GuitarEq). Varsayilan yeri cab'in
// arkasi: amp + cab'in toplam sesini sekillendirir.
class EqBlock final : public EffectBlock
{
public:
    EqBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    juce::String getDescription() const override
    {
        return "Post-cab EQ: low cut, low shelf, parametric mid (frequency, gain, Q), high shelf, high cut, output level.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    struct ParameterSources
    {
        const std::atomic<float>* lowCutHz   = nullptr;
        const std::atomic<float>* lowFreqHz  = nullptr;
        const std::atomic<float>* lowGainDb  = nullptr;
        const std::atomic<float>* midFreqHz  = nullptr;
        const std::atomic<float>* midGainDb  = nullptr;
        const std::atomic<float>* midQ       = nullptr;
        const std::atomic<float>* highFreqHz = nullptr;
        const std::atomic<float>* highGainDb = nullptr;
        const std::atomic<float>* highCutHz  = nullptr;
        const std::atomic<float>* levelDb    = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

    // Parametrelerin su anki degerleri (atomic okuma: GUI thread'den de cagrilabilir).
    GuitarEq::Settings readSettings() const noexcept;

private:
    GuitarEq eq;
    ParameterSources parameterSources;
};
