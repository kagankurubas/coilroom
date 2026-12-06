#include "blocks/DriveBlock.h"

namespace
{
    float readOr (const std::atomic<float>* source, float fallback) noexcept
    {
        return source != nullptr ? source->load (std::memory_order_relaxed) : fallback;
    }

    juce::AudioParameterFloatAttributes knobAttributes()
    {
        return juce::AudioParameterFloatAttributes()
            .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 1); });
    }
}

DriveBlock::DriveBlock()
    : EffectBlock ("drive", "Drive"),
      pedals (createDrivePedals())
{
    jassert (! pedals.empty());
}

//==============================================================================
void DriveBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    juce::StringArray typeNames;
    for (const auto& entry : pedals)
        typeNames.add (entry.name);

    group.addChild (std::make_unique<juce::AudioParameterChoice> (makeParameterId ("type"), "Drive Type", typeNames, 0));

    const DriveControls defaults;
    auto addKnob = [&] (const juce::String& suffix, const juce::String& label, float defaultValue)
    {
        group.addChild (std::make_unique<juce::AudioParameterFloat> (
            makeParameterId (suffix), "Drive " + label,
            juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), defaultValue, knobAttributes()));
    };

    addKnob ("gain",  "Gain",  defaults.gain);
    addKnob ("tone",  "Tone",  defaults.tone);
    addKnob ("level", "Level", defaults.level);
}

void DriveBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("type"), get ("gain"), get ("tone"), get ("level") });
}

DriveControls DriveBlock::readControls() const noexcept
{
    const DriveControls defaults;
    return { readOr (parameterSources.gain,  defaults.gain),
             readOr (parameterSources.tone,  defaults.tone),
             readOr (parameterSources.level, defaults.level) };
}

int DriveBlock::readRequestedType() const noexcept
{
    return juce::jlimit (0, getNumTypes() - 1, juce::roundToInt (readOr (parameterSources.type, 0.0f)));
}

//==============================================================================
void DriveBlock::prepare (const juce::dsp::ProcessSpec& spec)
{
    for (auto& entry : pedals)
    {
        entry.pedal->setControls (readControls());
        entry.pedal->prepare (spec);
    }

    typeFader.prepare (spec.sampleRate, (int) spec.maximumBlockSize);
    activeType = readRequestedType();
    reset();
}

void DriveBlock::reset() noexcept
{
    activePedal().setControls (readControls());
    activePedal().reset();
}

void DriveBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
{
    const auto requested = readRequestedType();

    if (requested == activeType)
    {
        typeFader.beginFadeIn();
    }
    else if (! typeFader.isSilent())
    {
        typeFader.beginFadeOut();
    }
    else
    {
        activeType = requested;
        reset();
        typeFader.beginFadeIn();
    }

    activePedal().setControls (readControls());
    activePedal().process (context.getOutputBlock());

    typeFader.apply (context.getOutputBlock());
}
