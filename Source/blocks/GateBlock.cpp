#include "blocks/GateBlock.h"

namespace
{
    float readOr (const std::atomic<float>* source, float fallback) noexcept
    {
        return source != nullptr ? source->load (std::memory_order_relaxed) : fallback;
    }

    juce::AudioParameterFloatAttributes withUnit (const juce::String& unit, int decimals)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel (unit)
            .withStringFromValueFunction ([unit, decimals] (float value, int)
            {
                return juce::String (value, decimals) + " " + unit;
            });
    }
}

GateBlock::GateBlock()
    : EffectBlock ("gate", "Gate")
{
}

//==============================================================================
void GateBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    const NoiseGate::Settings defaults;

    juce::NormalisableRange<float> releaseRange (5.0f, 2000.0f, 1.0f);
    releaseRange.setSkewForCentre (150.0f);

    juce::NormalisableRange<float> holdRange (0.0f, 500.0f, 1.0f);
    holdRange.setSkewForCentre (50.0f);

    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("threshold"), "Gate Threshold",
        juce::NormalisableRange<float> (minThresholdDb, maxThresholdDb, 0.5f), defaults.thresholdDb, withUnit ("dB", 1)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("hold"), "Gate Hold", holdRange, defaults.holdMs, withUnit ("ms", 0)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("release"), "Gate Release", releaseRange, defaults.releaseMs, withUnit ("ms", 0)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("range"), "Gate Range",
        juce::NormalisableRange<float> (-80.0f, 0.0f, 0.5f), defaults.rangeDb, withUnit ("dB", 1)));
}

void GateBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("threshold"), get ("hold"), get ("release"), get ("range") });
}

NoiseGate::Settings GateBlock::readSettings() const noexcept
{
    NoiseGate::Settings settings;
    settings.thresholdDb = readOr (parameterSources.thresholdDb, settings.thresholdDb);
    settings.holdMs      = readOr (parameterSources.holdMs,      settings.holdMs);
    settings.releaseMs   = readOr (parameterSources.releaseMs,   settings.releaseMs);
    settings.rangeDb     = readOr (parameterSources.rangeDb,     settings.rangeDb);
    return settings;
}

float GateBlock::getThresholdDb() const noexcept
{
    return readOr (parameterSources.thresholdDb, NoiseGate::Settings().thresholdDb);
}

//==============================================================================
void GateBlock::prepare (const juce::dsp::ProcessSpec& spec)
{
    gate.prepare (spec.sampleRate);
    reset();
}

void GateBlock::reset() noexcept
{
    gate.setSettings (readSettings());
    gate.reset();
}

void GateBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
{
    // Esik/zamanlar block basina bir kez guncellenir. Gain zaten kendi
    // icinde yumusak degistigi icin ayri smoothing gerekmez.
    gate.setSettings (readSettings());
    gate.process (context.getOutputBlock());

    detectorLevel.pushPeak (gate.getBlockMaxEnvelope());
    openForDisplay.store (gate.isOpen(), std::memory_order_relaxed);
}
