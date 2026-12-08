#include "blocks/DelayBlock.h"

#include "tempo/NoteDivision.h"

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

    juce::NormalisableRange<float> skewed (float start, float end, float interval, float centre)
    {
        juce::NormalisableRange<float> range (start, end, interval);
        range.setSkewForCentre (centre);
        return range;
    }
}

DelayBlock::DelayBlock()
    : EffectBlock ("delay", "Delay")
{
}

float DelayBlock::computeTimeMs (bool sync, float timeMs, int division, double parameterBpm, double hostTempo) noexcept
{
    const auto ms = sync ? NoteDivision::toMs (division, hostTempo > 0.0 ? hostTempo : parameterBpm)
                         : (double) timeMs;
    return (float) juce::jlimit (20.0, (double) EchoDelay::maxTimeMs, ms);
}

bool DelayBlock::isSynced() const noexcept
{
    return readOr (parameterSources.sync, 0.0f) >= 0.5f;
}

bool DelayBlock::isParameterRelevant (const juce::String& parameterId) const
{
    const auto synced = isSynced();

    if (parameterId == makeParameterId ("time").getParamID())
        return ! synced;
    if (parameterId == makeParameterId ("division").getParamID())
        return synced;
    if (parameterId == makeParameterId ("bpm").getParamID())
        return synced && getHostTempo() <= 0.0; // host tempo verince BPM knob'u kullanilmaz
    return true;
}

//==============================================================================
void DelayBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    const EchoDelay::Settings defaults;

    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("time"), "Delay Time",
        skewed (20.0f, EchoDelay::maxTimeMs, 1.0f, 400.0f), defaults.timeMs, withUnit ("ms", 0)));
    group.addChild (std::make_unique<juce::AudioParameterBool> (
        makeParameterId ("sync"), "Delay Sync", false));
    group.addChild (std::make_unique<juce::AudioParameterChoice> (
        makeParameterId ("division"), "Delay Division", NoteDivision::names(), NoteDivision::defaultIndex));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("bpm"), "Delay BPM",
        juce::NormalisableRange<float> (40.0f, 240.0f, 0.1f), 120.0f, withUnit ("BPM", 1)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("feedback"), "Delay Feedback",
        juce::NormalisableRange<float> (0.0f, EchoDelay::maxFeedback * 100.0f, 0.5f), defaults.feedback * 100.0f,
        withUnit ("%", 0)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("mix"), "Delay Mix",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f), defaults.mix * 100.0f, withUnit ("%", 0)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("lowcut"), "Delay Low Cut",
        skewed (20.0f, 1000.0f, 1.0f, 150.0f), defaults.lowCutHz, withUnit ("Hz", 0)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("highcut"), "Delay High Cut",
        skewed (1000.0f, 20000.0f, 10.0f, 5000.0f), defaults.highCutHz, withUnit ("Hz", 0)));
    group.addChild (std::make_unique<juce::AudioParameterBool> (
        makeParameterId ("pingpong"), "Delay Ping-Pong", defaults.pingPong));
    group.addChild (std::make_unique<juce::AudioParameterBool> (
        makeParameterId ("trails"), "Delay Trails", defaults.trails));
}

void DelayBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("time"), get ("feedback"), get ("mix"), get ("lowcut"), get ("highcut"),
                      get ("pingpong"), get ("trails"), get ("sync"), get ("division"), get ("bpm") });
}

EchoDelay::Settings DelayBlock::readSettings() const noexcept
{
    EchoDelay::Settings settings;
    settings.timeMs    = computeTimeMs (isSynced(),
                                        readOr (parameterSources.timeMs, settings.timeMs),
                                        juce::roundToInt (readOr (parameterSources.division, (float) NoteDivision::defaultIndex)),
                                        readOr (parameterSources.bpm, 120.0f),
                                        getHostTempo());
    settings.feedback  = readOr (parameterSources.feedbackPercent, settings.feedback * 100.0f) * 0.01f;
    settings.mix       = readOr (parameterSources.mixPercent,      settings.mix * 100.0f) * 0.01f;
    settings.lowCutHz  = readOr (parameterSources.lowCutHz,        settings.lowCutHz);
    settings.highCutHz = readOr (parameterSources.highCutHz,       settings.highCutHz);
    settings.pingPong  = readOr (parameterSources.pingPong, settings.pingPong ? 1.0f : 0.0f) >= 0.5f;
    settings.trails    = readOr (parameterSources.trails,   settings.trails   ? 1.0f : 0.0f) >= 0.5f;
    effectiveTimeMs.store (settings.timeMs, std::memory_order_relaxed);
    return settings;
}

//==============================================================================
void DelayBlock::prepare (const juce::dsp::ProcessSpec& spec)
{
    delay.setSettings (readSettings()); // prepare, hedefleri bu ayarlara oturtur
    delay.prepare (spec.sampleRate);
}

void DelayBlock::reset() noexcept
{
    delay.setSettings (readSettings());
    delay.reset();
}

void DelayBlock::setEnabled (bool shouldBeEnabled) noexcept
{
    delay.setEnabled (shouldBeEnabled);
}

void DelayBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
{
    delay.setSettings (readSettings());
    delay.process (context.getOutputBlock());
}
