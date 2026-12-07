#include "tuner/PitchDetector.h"

namespace
{
    constexpr double targetRate = 32000.0; // bkz. PitchDetector.h: hassasiyet / maliyet
    constexpr double threshold = 0.12;      // d' bu degerin altina dusen ilk cukur = periyot
    constexpr double unvoicedLimit = 0.35;  // en iyi cukur bile bunun ustundeyse: perde yok
    constexpr double silenceRms = 1.0e-4;   // -80 dBFS
}

void PitchDetector::prepare (double inputSampleRate)
{
    inputRate = inputSampleRate;
    decimation = juce::jmax (1, (int) std::floor (inputRate / targetRate));
    rate = inputRate / decimation;

    tauMin = juce::jmax (2, (int) std::floor (rate / maxHz));
    tauMax = (int) std::ceil (rate / minHz);
    window = tauMax; // en dusuk perdenin en az 2 periyodu: window + tauMax
    warmup = (int) std::ceil (0.004 * rate);

    requiredSamples = (warmup + window + tauMax + 2) * decimation;

    // Iki kademe 2. derece low-pass (24 dB/oktav), yeni Nyquist'in %70'i.
    antiAlias = BiquadCoefficients::lowPass (inputRate, 0.35 * rate, 0.707);

    decimated.assign ((size_t) (warmup + window + tauMax + 2), 0.0f);
    difference.assign ((size_t) tauMax + 2, 0.0);
    normalised.assign ((size_t) tauMax + 2, 0.0);
}

std::optional<PitchDetector::Result> PitchDetector::detect (const float* samples, int numSamples)
{
    if (numSamples < requiredSamples)
        return std::nullopt;

    // En son requiredSamples ornegi kullan.
    samples += numSamples - requiredSamples;

    // DC'yi cikar, sessizligi ele.
    double mean = 0.0, sumSquares = 0.0;
    for (int i = 0; i < requiredSamples; ++i)
        mean += samples[i];
    mean /= requiredSamples;
    for (int i = 0; i < requiredSamples; ++i)
        sumSquares += juce::square (samples[i] - mean);

    if (std::sqrt (sumSquares / requiredSamples) < silenceRms)
        return std::nullopt;

    // Low-pass + decimation.
    Biquad first, second;
    first.setCoefficients (antiAlias);
    second.setCoefficients (antiAlias);
    for (int i = 0, d = 0; d < (int) decimated.size(); ++i)
    {
        const auto y = second.processSample (0, first.processSample (0, (float) (samples[i] - mean)));
        if (i % decimation == 0)
            decimated[(size_t) d++] = y;
    }

    const auto* x = decimated.data() + warmup;

    // Fark fonksiyonu ve kumulatif ortalamaya gore normalizasyon.
    double runningSum = 0.0;
    normalised[0] = 1.0;
    for (int tau = 1; tau <= tauMax + 1; ++tau)
    {
        double sum = 0.0;
        for (int j = 0; j < window; ++j)
        {
            const double delta = (double) x[j] - (double) x[j + tau];
            sum += delta * delta;
        }
        difference[(size_t) tau] = sum;
        runningSum += sum;
        normalised[(size_t) tau] = runningSum > 0.0 ? sum * tau / runningSum : 1.0;
    }

    // Esigin altindaki ilk cukur; yoksa en derin cukur.
    int best = -1;
    for (int tau = tauMin; tau <= tauMax; ++tau)
    {
        if (normalised[(size_t) tau] < threshold)
        {
            while (tau + 1 <= tauMax && normalised[(size_t) tau + 1] < normalised[(size_t) tau])
                ++tau;
            best = tau;
            break;
        }
    }

    if (best < 0)
    {
        best = tauMin;
        for (int tau = tauMin + 1; tau <= tauMax; ++tau)
            if (normalised[(size_t) tau] < normalised[(size_t) best])
                best = tau;

        if (normalised[(size_t) best] > unvoicedLimit)
            return std::nullopt;
    }

    // Ham fark fonksiyonunda parabolik interpolasyon (ornek-alti periyot).
    auto period = (double) best;
    if (best > 1 && best <= tauMax)
    {
        const auto a = difference[(size_t) best - 1];
        const auto b = difference[(size_t) best];
        const auto c = difference[(size_t) best + 1];
        const auto denominator = a - 2.0 * b + c;
        if (denominator > 0.0)
            period += juce::jlimit (-1.0, 1.0, 0.5 * (a - c) / denominator);
    }

    const auto frequency = rate / period;
    if (frequency < minHz * 0.97 || frequency > maxHz * 1.03)
        return std::nullopt;

    return Result { frequency, juce::jlimit (0.0, 1.0, 1.0 - normalised[(size_t) best]) };
}
