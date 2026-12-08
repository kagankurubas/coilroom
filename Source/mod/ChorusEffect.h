#pragma once

#include "dsp/DelayBuffer.h"
#include "mod/ModulationEffect.h"

// Stereo chorus.
//
//   in (mono) --+---------------------------------------> dry (cos)  --+--> L
//               |                                                       |
//               +--> [delay, LFO ile 4..10 ms arasi kayar] -> wet L (sin) +
//               |                                                       |
//               +--> [ayni tampon, LFO 90 derece kaydirilmis] -> wet R --+--> R
//
// Fikir: sinyalin kisa (birkac ms) gecikmeli bir kopyasi, gecikmesi yavasca
// salinirken dry ile karistirilir. Gecikme degisirken kopyanin perdesi
// hafifce kayar (Doppler); dry ile toplaninca "iki gitar birlikte caliyor"
// genisligi olusur.
//
// - Gecikme: base 7 ms, Depth 1'de +-3 ms (4..10 ms). Tek bir tampondan iki
//   okuma (sol/sag), LFO fazlari 90 derece farkli: iki taraf farkli anlarda
//   tiz/pes olur, stereo genislik verir; mono toplamda ses kaybolmaz.
// - LFO: sinus, Rate 0.1..5 Hz. Rate degisince faz surekli kalir (tik yok).
// - Mix: esit guc (equal-power): dry = cos(mix*90), wet = sin(mix*90).
//   %0 = dry, %50 = klasik chorus, %100 = sadece wet (vibrato).
// - Depth ve Mix yumusatilir (SmoothedValue), knob cevirirken zipper yok.
//
// Thread: prepare audio thread disinda (allocation); digerleri audio thread'de.
class ChorusEffect final : public ModulationEffect
{
public:
    static constexpr double baseDelayMs = 7.0;
    static constexpr double maxSweepMs = 3.0;     // Depth 1'de +-
    static constexpr double stereoPhaseOffset = 0.25; // tur (90 derece)

    void prepare (double sampleRate) override;
    void reset() noexcept override;
    void setControls (const ModulationControls&) noexcept override;
    void process (const juce::dsp::AudioBlock<float>& stereoBlock) noexcept override;

    bool usesParameter (const juce::String& suffix) const override
    {
        return suffix == "rate" || suffix == "depth" || suffix == "mix";
    }

private:
    double sampleRate = 44100.0;
    ModulationControls controls;

    DelayBuffer buffer;
    double phase = 0.0; // 0..1 tur
    float baseDelaySamples = 0.0f, maxSweepSamples = 0.0f;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> depth, mix;
};
