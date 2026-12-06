#include "blocks/EqBlock.h"

namespace
{
    float readOr (const std::atomic<float>* source, float fallback) noexcept
    {
        return source != nullptr ? source->load (std::memory_order_relaxed) : fallback;
    }

    juce::String formatHz (float hz)
    {
        return hz >= 1000.0f ? juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz"
                             : juce::String (juce::roundToInt (hz)) + " Hz";
    }

    juce::AudioParameterFloatAttributes hzAttributes()
    {
        return juce::AudioParameterFloatAttributes().withLabel ("Hz")
            .withStringFromValueFunction ([] (float value, int) { return formatHz (value); });
    }

    juce::AudioParameterFloatAttributes dbAttributes()
    {
        return juce::AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float value, int)
            {
                return (value > 0.0f ? "+" : "") + juce::String (value, 1) + " dB";
            });
    }

    // Frekans knob'u kulak gibi: her oktav ayni aci (logaritmik).
    juce::NormalisableRange<float> frequencyRange (float low, float high)
    {
        return { low, high,
                 [] (float start, float end, float proportion) { return start * std::pow (end / start, proportion); },
                 [] (float start, float end, float value) { return std::log (value / start) / std::log (end / start); },
                 [] (float start, float end, float value) { return juce::jlimit (start, end, value); } };
    }
}

EqBlock::EqBlock()
    : EffectBlock ("eq", "EQ")
{
}

//==============================================================================
void EqBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    const GuitarEq::Settings defaults;

    auto addHz = [&] (const juce::String& suffix, const juce::String& label, float low, float high, float value)
    {
        group.addChild (std::make_unique<juce::AudioParameterFloat> (
            makeParameterId (suffix), "EQ " + label, frequencyRange (low, high), value, hzAttributes()));
    };

    auto addDb = [&] (const juce::String& suffix, const juce::String& label, float value)
    {
        group.addChild (std::make_unique<juce::AudioParameterFloat> (
            makeParameterId (suffix), "EQ " + label, juce::NormalisableRange<float> (-12.0f, 12.0f, 0.1f), value, dbAttributes()));
    };

    addHz ("lowcut",    "Low Cut",   20.0f,   600.0f,   defaults.lowCutHz);
    addHz ("low_freq",  "Low Freq",  50.0f,   500.0f,   defaults.lowFreqHz);
    addDb ("low_gain",  "Low",                          defaults.lowGainDb);
    addHz ("mid_freq",  "Mid Freq",  150.0f,  5000.0f,  defaults.midFreqHz);
    addDb ("mid_gain",  "Mid",                          defaults.midGainDb);

    juce::NormalisableRange<float> qRange (0.3f, 4.0f, 0.01f);
    qRange.setSkewForCentre (1.0f);
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("mid_q"), "EQ Mid Q", qRange, defaults.midQ,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float value, int) { return juce::String (value, 2); })));

    addHz ("high_freq", "High Freq", 1500.0f, 12000.0f, defaults.highFreqHz);
    addDb ("high_gain", "High",                         defaults.highGainDb);
    addHz ("highcut",   "High Cut",  1500.0f, 20000.0f, defaults.highCutHz);
    addDb ("level",     "Level",                        defaults.levelDb);
}

void EqBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("lowcut"), get ("low_freq"), get ("low_gain"), get ("mid_freq"), get ("mid_gain"),
                      get ("mid_q"), get ("high_freq"), get ("high_gain"), get ("highcut"), get ("level") });
}

GuitarEq::Settings EqBlock::readSettings() const noexcept
{
    GuitarEq::Settings s;
    const auto& p = parameterSources;
    s.lowCutHz   = readOr (p.lowCutHz,   s.lowCutHz);
    s.lowFreqHz  = readOr (p.lowFreqHz,  s.lowFreqHz);
    s.lowGainDb  = readOr (p.lowGainDb,  s.lowGainDb);
    s.midFreqHz  = readOr (p.midFreqHz,  s.midFreqHz);
    s.midGainDb  = readOr (p.midGainDb,  s.midGainDb);
    s.midQ       = readOr (p.midQ,       s.midQ);
    s.highFreqHz = readOr (p.highFreqHz, s.highFreqHz);
    s.highGainDb = readOr (p.highGainDb, s.highGainDb);
    s.highCutHz  = readOr (p.highCutHz,  s.highCutHz);
    s.levelDb    = readOr (p.levelDb,    s.levelDb);
    return s;
}

//==============================================================================
void EqBlock::prepare (const juce::dsp::ProcessSpec& spec)
{
    eq.prepare (spec.sampleRate, (int) spec.numChannels);
    reset();
}

void EqBlock::reset() noexcept
{
    eq.setSettings (readSettings());
    eq.reset();
}

void EqBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
{
    eq.setSettings (readSettings());
    eq.process (context.getOutputBlock());
}
