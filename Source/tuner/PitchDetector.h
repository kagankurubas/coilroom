#pragma once

#include <juce_core/juce_core.h>

#include <optional>
#include <vector>

#include "dsp/Biquad.h"

// Monofonik perde (temel frekans) bulucu: YIN algoritmasi
// (de Cheveigne & Kawahara, 2002).
//
// Fikir: periyodik bir sinyal, periyodu kadar kaydirilinca kendine benzer.
// Her 'tau' kaydirmasi icin fark fonksiyonu d(tau) = sum (x[j] - x[j+tau])^2
// hesaplanir, ortalamaya gore normalize edilir (d'), esigin altina dusen ILK
// cukur periyottur. Ilk cukuru almak oktav hatalarini (periyodun katlarini
// secmeyi) onler. Parabolik interpolasyon ornek-alti hassasiyet verir.
//
// Maliyet O(pencere x maksimum periyot). 88.2 kHz ve ustunde sinyal once
// 32-48 kHz'e indirilir (low-pass + decimation). Daha asagi inmek ucuzlatir ama
// tiz notalarda periyot birkac ornege iner ve hassasiyet duser (16 kHz'de
// 1.3 kHz'de ~3 cent). 48 kHz'de bir analiz ~1 ms (tuner ~20 Hz'de calisir).
//
// Audio thread'de KULLANILMAZ (message thread / tuner timer'i). Allocation
// sadece prepare()'de.
class PitchDetector
{
public:
    static constexpr double minHz = 38.0;   // bas gitar E1 (41.2 Hz) dahil
    static constexpr double maxHz = 1400.0; // tiz E telinde 17. perde civari

    struct Result
    {
        double frequencyHz = 0.0;
        double clarity = 0.0; // 1 = tamamen periyodik, 0 = gurultu
    };

    void prepare (double inputSampleRate);

    // detect()'e verilmesi gereken ornek sayisi (giris rate'inde).
    int getRequiredSamples() const noexcept { return requiredSamples; }

    // En az getRequiredSamples() ornek. Sessizlik/gurultu: std::nullopt.
    std::optional<Result> detect (const float* samples, int numSamples);

private:
    double inputRate = 48000.0, rate = 48000.0; // rate: decimation sonrasi
    int decimation = 3;
    int tauMin = 1, tauMax = 1, window = 1;
    int warmup = 0;          // filtre gecici rejimi icin atilan (decimated) ornek
    int requiredSamples = 0;

    BiquadCoefficients antiAlias;
    std::vector<float> decimated;
    std::vector<double> difference, normalised;
};
