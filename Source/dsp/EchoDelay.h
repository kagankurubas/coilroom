#pragma once

#include "dsp/Biquad.h"
#include "dsp/DelayBuffer.h"

#include <array>

// Gitar delay'i (echo).
//
//            +-----------------------------------------+
//            |                                          |
//   in --+--(+)--> [delay] --> [low cut + high cut] --+--> * mix --(+)--> out
//        |   ^                                         |            ^
//        |   +------ saturate <-- * feedback <---------+            |
//        +----------------------------------------------------------+ (dry hep gecer)
//
// - Filtreler hem ilk yankiyi hem tekrarlari etkiler: her tekrar biraz daha
//   koyulasir (analog/tape delay karakteri) ve bas birikip camurlasmaz.
// - Feedback yolundaki yumusak saturasyon (tanh), yuksek feedback'te sinyalin
//   kontrolsuz buyumesini engeller.
// - Ping-pong: giris sadece sol hatta girer, tekrarlar sol <-> sag gider gelir.
// - Gecikme suresi degisince okuma noktasi hiz sinirli olarak kayar ("tape"
//   gibi kisa bir pitch kaymasi duyulur; tik ya da tersten calma olmaz).
//
// On/off (trails): kapatilinca delay'e yeni sinyal GIRMEZ. trails acik ise
// mevcut yankilar sonene kadar duyulur; kapali ise yankilar ~50 ms'de kisilir.
// Kuyruk tamamen sonunce delay "idle" olur ve hic CPU harcamaz.
class EchoDelay
{
public:
    struct Settings
    {
        float timeMs    = 400.0f;
        float feedback  = 0.35f;  // 0..0.95
        float mix       = 0.25f;  // yanki seviyesi, 0..1 (dry hep tam seviyede)
        float lowCutHz  = 100.0f;
        float highCutHz = 6000.0f;
        bool pingPong   = false;
        bool trails     = true;
    };

    static constexpr float maxTimeMs = 2000.0f;
    static constexpr float maxFeedback = 0.95f;

    void prepare (double sampleRate);      // allocation: audio thread disinda
    void reset() noexcept;                 // buffer'i temizler, smoother'lari hedefe oturtur

    void setSettings (const Settings&) noexcept;
    void setEnabled (bool shouldBeEnabled) noexcept;

    // 1 veya 2 kanal, in-place.
    void process (const juce::dsp::AudioBlock<float>& block) noexcept;

    bool isIdle() const noexcept { return idle; }

private:
    void updateGainTargets() noexcept;
    void updateFilters() noexcept;
    void processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept;

    static constexpr int controlBlockSize = 32;

    double sampleRate = 44100.0;
    Settings settings;
    bool enabled = true;

    DelayBuffer buffer;
    Biquad lowCut, highCut;

    float nextDelaySamples() noexcept;

    // double: float'ta ~30000 ornekte cozunurluk ~0.002; kucuk glide adimlari
    // kaybolur ve gecikme hedefin birkac ornek gerisinde takili kalirdi.
    double currentDelaySamples = 0.0, targetDelaySamples = 0.0;
    double glideCoefficient = 0.0;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> feedback, mix, inputGain, wetGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> lowCutHz { 100.0f }, highCutHz { 6000.0f };

    bool idle = false;
    int silentSamples = 0;
};
