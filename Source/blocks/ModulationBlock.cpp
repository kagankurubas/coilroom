#include "blocks/ModulationBlock.h"

namespace
{
    float readOr (const std::atomic<float>* source, float fallback) noexcept
    {
        return source != nullptr ? source->load (std::memory_order_relaxed) : fallback;
    }

    juce::AudioParameterFloatAttributes percent()
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel ("%")
            .withStringFromValueFunction ([] (float value, int) { return juce::String (value, 0) + " %"; });
    }
}

ModulationBlock::ModulationBlock()
    : EffectBlock ("mod", "Mod"),
      effects (createModulationEffects())
{
    jassert (! effects.empty());
}

//==============================================================================
void ModulationBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    juce::StringArray typeNames;
    for (const auto& entry : effects)
        typeNames.add (entry.name);

    const ModulationControls defaults;

    group.addChild (std::make_unique<juce::AudioParameterChoice> (makeParameterId ("type"), "Mod Type", typeNames, 0));
    group.addChild (std::make_unique<juce::AudioParameterChoice> (makeParameterId ("speed"), "Mod Speed",
                                                                  juce::StringArray { "Slow", "Fast" }, defaults.fast ? 1 : 0));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("depth"), "Mod Depth", juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f),
        defaults.depth * 100.0f, percent()));
}

void ModulationBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("type"), get ("speed"), get ("depth") });
}

//==============================================================================
ModulationControls ModulationBlock::readControls() const noexcept
{
    ModulationControls controls;
    controls.fast  = readOr (parameterSources.speed, controls.fast ? 1.0f : 0.0f) >= 0.5f;
    controls.depth = readOr (parameterSources.depthPercent, controls.depth * 100.0f) * 0.01f;
    return controls;
}

int ModulationBlock::readRequestedType() const noexcept
{
    const auto index = juce::roundToInt (readOr (parameterSources.type, 0.0f));
    return juce::jlimit (0, getNumTypes() - 1, index);
}

void ModulationBlock::prepare (const juce::dsp::ProcessSpec& spec)
{
    for (auto& entry : effects)
    {
        entry.effect->setControls (readControls());
        entry.effect->prepare (spec.sampleRate);
    }

    typeFader.prepare (spec.sampleRate, (int) spec.maximumBlockSize);
    activeType = readRequestedType();
    reset();
}

void ModulationBlock::reset() noexcept
{
    auto& effect = getActiveEffect();
    effect.setControls (readControls());
    effect.reset();
}

void ModulationBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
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

    auto& effect = getActiveEffect();
    effect.setControls (readControls());
    effect.process (context.getOutputBlock());

    typeFader.apply (context.getOutputBlock());
}
