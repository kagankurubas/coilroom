#pragma once

#include "dsp/Biquad.h"
#include "dsp/DelayBuffer.h"
#include "mod/ModulationEffect.h"

// Donen hoparlor (Leslie tipi) simulasyonu.
//
//              +-- LP x2 (800 Hz) --> [drum rotoru] --+
//   in (mono) -+                                      +--> L / R mikrofonlar
//              +-- HP x2 (800 Hz) --> [horn rotoru] --+
//
// - Crossover: iki kez uygulanmis Butterworth = Linkwitz-Riley 4. derece;
//   iki bant toplaninca genlik yaniti duz kalir.
// - Her rotor bir aci (phase) tutar. Mikrofona gore aci theta iken:
//     Doppler : kaynak mikrofona yaklasip uzaklasir -> gecikme
//               base - D * cos(theta)   (kesirli delay okumasi, pitch kayar)
//     AM      : hoparlor mikrofona donukken (theta = 0) en yuksek, arkasi
//               donukken en dusuk seviye.
//   AM ortalamasi 1'e normalize: Depth degisince ortalama seviye degismez.
// - Iki mikrofon rotorun karsi taraflarinda (theta ve theta + 180 derece):
//   ses sol ile sag arasinda doner.
// - Hiz: Slow/Fast arasinda one-pole ile ivmelenir. Horn hafif (~0.6 sn),
//   drum agir (~2.5 sn hizlanma, ~3.5 sn yavaslama); bu fark Leslie'nin
//   karakteristik "acilma" sesini verir.
class RotaryEffect final : public ModulationEffect
{
public:
    void prepare (double sampleRate) override;
    void reset() noexcept override;
    void setControls (const ModulationControls&) noexcept override;
    void process (const juce::dsp::AudioBlock<float>& stereoBlock) noexcept override;

    bool usesParameter (const juce::String& suffix) const override
    {
        return suffix == "speed" || suffix == "depth";
    }

    // Test/teshis icin (audio thread degeri).
    float getHornSpeedHz() const noexcept { return (float) horn.speedHz; }
    float getDrumSpeedHz() const noexcept { return (float) drum.speedHz; }

    struct RotorSpec
    {
        double slowHz, fastHz;
        double accelerationSeconds, decelerationSeconds; // one-pole zaman sabitleri
        double dopplerMs;  // gecikme salinimi (+/-), ~ rotor yaricapi / ses hizi
        double amDepth;    // 0..1, arkasi donukken seviye dususu
    };

    static constexpr RotorSpec hornSpec { 0.83, 6.7, 0.6, 1.0, 0.35, 0.5 };
    static constexpr RotorSpec drumSpec { 0.67, 5.6, 2.5, 3.5, 0.15, 0.3 };
    static constexpr double crossoverHz = 800.0;

private:
    struct Rotor
    {
        RotorSpec spec {};
        DelayBuffer buffer;
        double phase = 0.0;   // 0..1 tur
        double speedHz = 0.0;
        double accelerationCoefficient = 0.0, decelerationCoefficient = 0.0;
        float dopplerSamples = 0.0f;

        void prepare (const RotorSpec&, double sampleRate, int bufferSamples);
        void updateSpeed (double targetHz) noexcept;
    };

    void processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept;

    static constexpr int controlBlockSize = 32;

    double sampleRate = 44100.0;
    ModulationControls controls;

    Biquad lowPass1, lowPass2, highPass1, highPass2;
    Rotor horn, drum;
    float baseDelaySamples = 0.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> depth;
};
