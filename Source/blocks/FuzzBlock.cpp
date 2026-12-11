#include "blocks/FuzzBlock.h"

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

FuzzBlock::FuzzBlock()
    : EffectBlock ("fuzz", "Fuzz"),
      pedals (createFuzzPedals())
{
    jassert (! pedals.empty());
}

//==============================================================================
void FuzzBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    juce::StringArray typeNames;
    for (const auto& entry : pedals)
        typeNames.add (entry.name);

    group.addChild (std::make_unique<juce::AudioParameterChoice> (makeParameterId ("type"), "Fuzz Type", typeNames, 0));

    const FuzzControls defaults;
    auto addKnob = [&] (const juce::String& suffix, const juce::String& label, float defaultValue)
    {
        group.addChild (std::make_unique<juce::AudioParameterFloat> (
            makeParameterId (suffix), "Fuzz " + label,
            juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), defaultValue, knobAttributes()));
    };

    addKnob ("gain",  "Fuzz",  defaults.fuzz);  // ID fuzz_gain (drive_gain gibi), etiket "Fuzz"
    addKnob ("tone",  "Tone",  defaults.tone);
    addKnob ("level", "Level", defaults.level);
}

void FuzzBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("type"), get ("gain"), get ("tone"), get ("level") });
}

FuzzControls FuzzBlock::readControls() const noexcept
{
    const FuzzControls defaults;
    return { readOr (parameterSources.fuzz,  defaults.fuzz),
             readOr (parameterSources.tone,  defaults.tone),
             readOr (parameterSources.level, defaults.level) };
}

int FuzzBlock::readRequestedType() const noexcept
{
    return juce::jlimit (0, getNumTypes() - 1, juce::roundToInt (readOr (parameterSources.type, 0.0f)));
}

//==============================================================================
void FuzzBlock::prepare (const juce::dsp::ProcessSpec& spec)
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

void FuzzBlock::reset() noexcept
{
    activePedal().setControls (readControls());
    activePedal().reset();
}

void FuzzBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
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
