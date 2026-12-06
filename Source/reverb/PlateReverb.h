#pragma once

#include "reverb/ReverbAlgorithm.h"

#include <array>

// Vintage: Dattorro plate tanki (J. Dattorro, "Effect Design Part 1",
// JAES 1997) - 80'lerin donanim reverb'lerindeki klasik yapi.
//
//   in -> bandwidth LPF -> 4 giris allpass --+------------------------+
//                                            v                        v
//            +--> mod. allpass -> gecikme -> damping -> * decay -> allpass -> gecikme -> * decay --+
//   sol dal  |                                                                                    | sag dala
//            +------------------------------------------- sag daldan <----------------------------+
//   (sag dal ayni yapi, farkli uzunluklar; iki dal "8" seklinde birbirini besler)
//
// - Cikis, iki dalin icinden 7'ser noktadan (tap) alinir: L ve R farkli
//   noktalardan -> dogal genis stereo.
// - Vintage karakter: giris bandi dar (koyu, eski donanimlarin dusuk ornekleme
//   hizi gibi), donguki allpass'lar daha derin ve yavas modulasyonlu (kuyruk
//   chorus'lu, "yuzen" bir ses verir).
// - Uzunluklar makaledeki 29761 Hz'e gore; sample rate'e olceklenir.
class PlateReverb final : public ReverbAlgorithm
{
public:
    struct Voicing
    {
        float bandwidthHz;    // giris LPF'i
        float modulationDepth; // makaledeki 16 ornek salinimin kati
        float modulationHz;
        float outputTrimDb;
    };

    explicit PlateReverb (const Voicing&);

    void prepare (double sampleRate) override;
    void reset() noexcept override;
    void setSettings (const ReverbSettings&) noexcept override;
    void process (const float* input, float* wetLeft, float* wetRight, int numSamples) noexcept override;

private:
    struct Tank
    {
        ReverbAllpass modulatedAllpass, allpass;
        ReverbDelay delay1, delay2;
        OnePoleLowPass damping;
        float modulatedAllpassLength = 0, delay1Length = 0, allpassLength = 0, delay2Length = 0;
        float output = 0.0f; // bir onceki ornegin cikisi: diger dala gider

        void clear() noexcept;
        float process (float input, float modulation, float decay) noexcept;
    };

    float scaled (double samplesAt29761) const noexcept;

    const Voicing voicing;
    double sampleRate = 44100.0;
    ReverbSettings settings;

    OnePoleLowPass bandwidth;
    std::array<ReverbAllpass, 4> inputDiffusers;
    std::array<float, 4> inputDiffuserLengths {};

    Tank left, right;
    float decay = 0.5f;
    float modulationSamples = 0.0f;
    double lfoPhase = 0.0, lfoIncrement = 0.0;

    // Cikis tap'leri (ornek, olceklenmis).
    std::array<float, 7> leftTaps {}, rightTaps {};
    float outputGain = 0.6f;
};
