#include "blocks/AmpBlock.h"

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

AmpBlock::AmpBlock()
    : EffectBlock ("amp", "Amp"),
      models (createAmpModels())
{
    jassert (! models.empty());
}

//==============================================================================
void AmpBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    juce::StringArray modelNames;
    for (const auto& entry : models)
        modelNames.add (entry.name);

    group.addChild (std::make_unique<juce::AudioParameterChoice> (makeParameterId ("model"), "Amp Model", modelNames, 0));

    // Parametre ismi host'ta gorunur; panel "Amp " onekini atar.
    auto addKnob = [&] (const juce::String& suffix, const juce::String& label, float defaultValue)
    {
        group.addChild (std::make_unique<juce::AudioParameterFloat> (
            makeParameterId (suffix), "Amp " + label,
            juce::NormalisableRange<float> (0.0f, 10.0f, 0.01f), defaultValue, knobAttributes()));
    };

    addKnob ("gain",   "Gain",   5.0f);
    addKnob ("bass",   "Bass",   5.0f);
    addKnob ("mid",    "Mid",    5.0f);
    addKnob ("treble", "Treble", 5.0f);
    addKnob ("master", "Master", 5.0f);
}

void AmpBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("model"), get ("gain"), get ("bass"), get ("mid"), get ("treble"), get ("master") });
}

//==============================================================================
AmpControls AmpBlock::readControls() const noexcept
{
    const AmpControls defaults;
    return { readOr (parameterSources.gain,   defaults.gain),
             readOr (parameterSources.bass,   defaults.bass),
             readOr (parameterSources.mid,    defaults.mid),
             readOr (parameterSources.treble, defaults.treble),
             readOr (parameterSources.master, defaults.master) };
}

int AmpBlock::readRequestedModel() const noexcept
{
    // Choice parametresinin ham degeri secenek index'idir (float olarak).
    const auto index = juce::roundToInt (readOr (parameterSources.model, 0.0f));
    return juce::jlimit (0, getNumModels() - 1, index);
}

void AmpBlock::prepare (const juce::dsp::ProcessSpec& spec)
{
    for (auto& entry : models)
        entry.model->prepare (spec);

    modelFader.prepare (spec.sampleRate, (int) spec.maximumBlockSize);
    activeModel = readRequestedModel();
    reset();
}

void AmpBlock::reset() noexcept
{
    auto& model = *models[(size_t) activeModel].model;
    model.setControls (readControls());
    model.reset();
}

void AmpBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
{
    const auto requested = readRequestedModel();

    if (requested == activeModel)
    {
        modelFader.beginFadeIn();
    }
    else if (! modelFader.isSilent())
    {
        modelFader.beginFadeOut(); // eski model kisilirken calismaya devam eder
    }
    else
    {
        activeModel = requested;
        reset();
        modelFader.beginFadeIn();
    }

    auto& model = *models[(size_t) activeModel].model;
    model.setControls (readControls());
    model.process (context);

    modelFader.apply (context.getOutputBlock());
}
