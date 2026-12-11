#pragma once

#include "chain/EffectBlock.h"
#include "chain/TransitionFader.h"
#include "fuzz/FuzzPedal.h"

#include <atomic>

// Fuzz blogu: tip secici (Face, Muff) + Fuzz, Tone, Level. DriveBlock ile ayni
// duzen: tip degisimi TransitionFader ile kis-degistir-ac; ayni anda tek pedal.
// Yeni projelerde kapali baslar (isOnByDefault): Drive ile ust uste acik gelmesin.
class FuzzBlock final : public EffectBlock
{
public:
    FuzzBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    bool isOnByDefault() const noexcept override { return false; }
    juce::String getDescription() const override
    {
        return "Fuzz pedal, usually first in the chain. Face = Fuzz Face style germanium fuzz, warm and round, cleans up when the guitar volume is lowered; Muff = Big Muff style, thick, long sustain, Tone scoops the mids. Level 5 = same loudness as bypassed.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    struct ParameterSources
    {
        const std::atomic<float>* type  = nullptr;
        const std::atomic<float>* fuzz  = nullptr;
        const std::atomic<float>* tone  = nullptr;
        const std::atomic<float>* level = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

    int getNumTypes() const noexcept   { return (int) pedals.size(); }
    int getActiveType() const noexcept { return activeType; }

private:
    FuzzControls readControls() const noexcept;
    int readRequestedType() const noexcept;
    FuzzPedal& activePedal() noexcept { return *pedals[(size_t) activeType].pedal; }

    std::vector<FuzzPedalEntry> pedals;
    ParameterSources parameterSources;

    int activeType = 0;
    TransitionFader typeFader;
};
