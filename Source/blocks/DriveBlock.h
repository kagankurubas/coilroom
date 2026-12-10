#pragma once

#include "chain/EffectBlock.h"
#include "chain/TransitionFader.h"
#include "drive/DrivePedal.h"

#include <atomic>

// Drive blogu: pedal tipi secici (Overdrive, Distortion, Boost) + Gain, Tone,
// Level. AmpBlock ile ayni duzen: tip degisimi TransitionFader ile
// kis-degistir-ac; ayni anda tek pedal calisir.
class DriveBlock final : public EffectBlock
{
public:
    DriveBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    juce::String getDescription() const override
    {
        return "Pedal in front of the amp. Overdrive = Tube Screamer style mid boost, Distortion = RAT style, Boost = clean level boost. Level 5 = same loudness as bypassed.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    struct ParameterSources
    {
        const std::atomic<float>* type  = nullptr;
        const std::atomic<float>* gain  = nullptr;
        const std::atomic<float>* tone  = nullptr;
        const std::atomic<float>* level = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

    int getNumTypes() const noexcept   { return (int) pedals.size(); }
    int getActiveType() const noexcept { return activeType; }

private:
    DriveControls readControls() const noexcept;
    int readRequestedType() const noexcept;
    DrivePedal& activePedal() noexcept { return *pedals[(size_t) activeType].pedal; }

    std::vector<DrivePedalEntry> pedals;
    ParameterSources parameterSources;

    int activeType = 0;
    TransitionFader typeFader;
};
