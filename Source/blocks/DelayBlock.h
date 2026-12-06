#pragma once

#include "chain/EffectBlock.h"
#include "dsp/EchoDelay.h"

#include <atomic>

// Stereo echo/delay blogu. Zincirin ilk stereo blogu: kendisinden sonraki
// bloklar iki kanal isler. On/off'u kendi yonetir (trails, bkz. EchoDelay).
class DelayBlock final : public EffectBlock
{
public:
    DelayBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    bool producesStereo() const noexcept override   { return true; }
    bool handlesOwnBypass() const noexcept override { return true; }
    void setEnabled (bool shouldBeEnabled) noexcept override;

    bool isIdle() const noexcept { return delay.isIdle(); }

    struct ParameterSources
    {
        const std::atomic<float>* timeMs          = nullptr;
        const std::atomic<float>* feedbackPercent = nullptr;
        const std::atomic<float>* mixPercent      = nullptr;
        const std::atomic<float>* lowCutHz        = nullptr;
        const std::atomic<float>* highCutHz       = nullptr;
        const std::atomic<float>* pingPong        = nullptr;
        const std::atomic<float>* trails          = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

private:
    EchoDelay::Settings readSettings() const noexcept;

    EchoDelay delay;
    ParameterSources parameterSources;
};
