#pragma once

#include "chain/EffectBlock.h"
#include "dsp/EchoDelay.h"

#include <atomic>

// Stereo echo/delay blogu. Zincirin ilk stereo blogu: kendisinden sonraki
// bloklar iki kanal isler. On/off'u kendi yonetir (trails, bkz. EchoDelay).
//
// Sure iki sekilde: Sync kapali -> Time (ms). Sync acik -> Division x tempo;
// tempo host'tan (DAW) gelir, host vermiyorsa (Standalone) BPM parametresi.
// Tap dugmesi (UI) BPM'i, Sync kapaliysa Time'i da ayarlar. Tempo degisince
// sure, ms knob'u cevrilmis gibi kayarak (tik yok) yeni degere gider.
class DelayBlock final : public EffectBlock
{
public:
    DelayBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    juce::String getDescription() const override
    {
        return "Stereo echo. Time in ms, or Sync on to follow the tempo with Division (BPM knob when the host gives no tempo). Feedback = repeats; Low/High Cut darken the repeats; Ping-Pong bounces left/right; Trails keeps echoes ringing when switched off.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    bool producesStereo() const noexcept override   { return true; }
    bool handlesOwnBypass() const noexcept override { return true; }
    void setEnabled (bool shouldBeEnabled) noexcept override;

    void setHostTempo (double bpm) noexcept override { hostBpm.store (bpm, std::memory_order_relaxed); }
    bool isParameterRelevant (const juce::String& parameterId) const override;

    // UI icin: host tempo'su (0 = yok) ve su an kullanilan gecikme suresi.
    double getHostTempo() const noexcept      { return hostBpm.load (std::memory_order_relaxed); }
    float getEffectiveTimeMs() const noexcept { return effectiveTimeMs.load (std::memory_order_relaxed); }
    bool isSynced() const noexcept;

    // Ayarlardan gecikme suresi (ms), [20, maxTimeMs] araliginda.
    static float computeTimeMs (bool sync, float timeMs, int division, double parameterBpm, double hostBpm) noexcept;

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
        const std::atomic<float>* sync            = nullptr;
        const std::atomic<float>* division        = nullptr;
        const std::atomic<float>* bpm             = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

private:
    EchoDelay::Settings readSettings() const noexcept;

    EchoDelay delay;
    ParameterSources parameterSources;

    std::atomic<double> hostBpm { 0.0 };
    mutable std::atomic<float> effectiveTimeMs { 0.0f }; // readSettings yazar (UI gosterimi)
};
