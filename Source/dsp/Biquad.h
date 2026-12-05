#pragma once

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <cmath>
#include <complex>

// 2. dereceden IIR filtre (biquad), RBJ "Audio EQ Cookbook" formulleri.
//
// Neden kendi sinifimiz: juce::dsp::IIR::Coefficients reference-counted bir
// nesne; her yeni katsayi seti olusturmak heap allocation demek. Ton knob'u
// cevrilirken katsayilari audio thread'de surekli yeniden hesapliyoruz, bu
// yuzden allocation yapmayan, sadece 5 float tutan bir yapi kullaniyoruz.
struct BiquadCoefficients
{
    float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f, a1 = 0.0f, a2 = 0.0f; // a0 = 1'e normalize

    static BiquadCoefficients lowPass (double sampleRate, double frequency, double q)
    {
        const auto w = omega (sampleRate, frequency), cosW = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        return normalise ((1.0 - cosW) / 2.0, 1.0 - cosW, (1.0 - cosW) / 2.0,
                          1.0 + alpha, -2.0 * cosW, 1.0 - alpha);
    }

    static BiquadCoefficients highPass (double sampleRate, double frequency, double q)
    {
        const auto w = omega (sampleRate, frequency), cosW = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        return normalise ((1.0 + cosW) / 2.0, -(1.0 + cosW), (1.0 + cosW) / 2.0,
                          1.0 + alpha, -2.0 * cosW, 1.0 - alpha);
    }

    static BiquadCoefficients peak (double sampleRate, double frequency, double q, double gainDb)
    {
        const auto A = std::pow (10.0, gainDb / 40.0);
        const auto w = omega (sampleRate, frequency), cosW = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        return normalise (1.0 + alpha * A, -2.0 * cosW, 1.0 - alpha * A,
                          1.0 + alpha / A, -2.0 * cosW, 1.0 - alpha / A);
    }

    static BiquadCoefficients lowShelf (double sampleRate, double frequency, double q, double gainDb)
    {
        const auto A = std::pow (10.0, gainDb / 40.0);
        const auto w = omega (sampleRate, frequency), cosW = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const auto k = 2.0 * std::sqrt (A) * alpha;
        return normalise (A * ((A + 1.0) - (A - 1.0) * cosW + k),
                          2.0 * A * ((A - 1.0) - (A + 1.0) * cosW),
                          A * ((A + 1.0) - (A - 1.0) * cosW - k),
                          (A + 1.0) + (A - 1.0) * cosW + k,
                          -2.0 * ((A - 1.0) + (A + 1.0) * cosW),
                          (A + 1.0) + (A - 1.0) * cosW - k);
    }

    static BiquadCoefficients highShelf (double sampleRate, double frequency, double q, double gainDb)
    {
        const auto A = std::pow (10.0, gainDb / 40.0);
        const auto w = omega (sampleRate, frequency), cosW = std::cos (w), alpha = std::sin (w) / (2.0 * q);
        const auto k = 2.0 * std::sqrt (A) * alpha;
        return normalise (A * ((A + 1.0) + (A - 1.0) * cosW + k),
                          -2.0 * A * ((A - 1.0) + (A + 1.0) * cosW),
                          A * ((A + 1.0) + (A - 1.0) * cosW - k),
                          (A + 1.0) - (A - 1.0) * cosW + k,
                          2.0 * ((A - 1.0) - (A + 1.0) * cosW),
                          (A + 1.0) - (A - 1.0) * cosW - k);
    }

    // Test/analiz icin: verilen frekanstaki kazanc (lineer).
    double magnitudeAt (double sampleRate, double frequency) const
    {
        const auto z = std::polar (1.0, -omega (sampleRate, frequency)); // z^-1
        const auto numerator   = (double) b0 + (double) b1 * z + (double) b2 * z * z;
        const auto denominator = 1.0 + (double) a1 * z + (double) a2 * z * z;
        return std::abs (numerator / denominator);
    }

private:
    static double omega (double sampleRate, double frequency)
    {
        // Nyquist'e cok yakin frekanslar filtreyi kararsiz yapar; sinirla.
        const auto f = juce::jlimit (1.0, sampleRate * 0.49, frequency);
        return juce::MathConstants<double>::twoPi * f / sampleRate;
    }

    static BiquadCoefficients normalise (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { (float) (b0 / a0), (float) (b1 / a0), (float) (b2 / a0), (float) (a1 / a0), (float) (a2 / a0) };
    }
};

// Kanal basina ayri state tutan biquad (en fazla 2 kanal).
// Transposed Direct Form II: float'ta sayisal olarak iyi davranir ve katsayilar
// calisirken degistirilebilir.
class Biquad
{
public:
    static constexpr size_t maxChannels = 2;

    void setCoefficients (const BiquadCoefficients& newCoefficients) noexcept { c = newCoefficients; }

    void reset() noexcept
    {
        z1.fill (0.0f);
        z2.fill (0.0f);
    }

    float processSample (size_t channel, float x) noexcept
    {
        const auto y = c.b0 * x + z1[channel];
        z1[channel] = c.b1 * x - c.a1 * y + z2[channel];
        z2[channel] = c.b2 * x - c.a2 * y;
        return y;
    }

    void process (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        jassert (block.getNumChannels() <= maxChannels);

        for (size_t channel = 0; channel < block.getNumChannels(); ++channel)
        {
            auto* data = block.getChannelPointer (channel);
            for (size_t i = 0; i < block.getNumSamples(); ++i)
                data[i] = processSample (channel, data[i]);
        }
    }

private:
    BiquadCoefficients c;
    std::array<float, maxChannels> z1 {}, z2 {};
};
