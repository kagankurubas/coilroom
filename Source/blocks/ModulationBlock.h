#pragma once

#include "chain/EffectBlock.h"
#include "chain/TransitionFader.h"
#include "mod/ModulationEffect.h"

#include <atomic>

// Modulation blogu: tip secici (Rotary, Chorus) + ortak kontroller.
// AmpBlock ile ayni duzen: tum tipler prepare'de hazirlanir, sadece aktif olan
// islenir; tip degisimi TransitionFader ile kis-degistir-ac.
class ModulationBlock final : public EffectBlock
{
public:
    ModulationBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    juce::String getDescription() const override
    {
        return "Modulation. Rotary = Leslie speaker (Speed Slow/Fast, Depth). Chorus = stereo chorus (Rate, Depth, Mix). Knobs the selected type does not use are ignored.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    bool producesStereo() const noexcept override { return true; }

    // "mod_type" hep; digerleri secili tipin usesParameter()'ina gore.
    bool isParameterRelevant (const juce::String& parameterId) const override;

    struct ParameterSources
    {
        const std::atomic<float>* type         = nullptr;
        const std::atomic<float>* speed        = nullptr; // choice: 0 = Slow, 1 = Fast
        const std::atomic<float>* depthPercent = nullptr;
        const std::atomic<float>* rateHz       = nullptr; // chorus
        const std::atomic<float>* mixPercent   = nullptr; // chorus
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

    int getNumTypes() const noexcept { return (int) effects.size(); }
    ModulationEffect& getActiveEffect() noexcept { return *effects[(size_t) activeType].effect; }

private:
    ModulationControls readControls() const noexcept;
    int readRequestedType() const noexcept;

    std::vector<ModulationEffectEntry> effects;
    ParameterSources parameterSources;

    int activeType = 0;
    TransitionFader typeFader;
};
