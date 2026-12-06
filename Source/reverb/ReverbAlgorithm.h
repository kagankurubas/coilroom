#pragma once

#include "dsp/DelayBuffer.h"

#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

// Reverb algoritmalarinin ortak ayarlari.
struct ReverbSettings
{
    float decaySeconds = 2.5f; // RT60: kuyrugun 60 dB sonmesi icin gecen sure
    float toneHz = 6000.0f;    // kuyrugun tizi: dongudeki damping filtresinin kesim frekansi
};

// Reverb algoritmasi: SADECE wet (islenmis) sinyali uretir. Dry/wet karisimi,
// pre-delay, giris kesimi (trails) ve low cut ReverbBlock'ta, tum tipler icin
// ortak yapilir.
//
// Thread sozlesmesi: prepare audio thread disinda; digerleri audio thread'de,
// allocation/lock yok.
class ReverbAlgorithm
{
public:
    virtual ~ReverbAlgorithm() = default;

    virtual void prepare (double sampleRate) = 0;
    virtual void reset() noexcept = 0; // kuyrugu temizler
    virtual void setSettings (const ReverbSettings&) noexcept = 0;

    // Mono giris -> stereo wet. numSamples kadar.
    virtual void process (const float* input, float* wetLeft, float* wetRight, int numSamples) noexcept = 0;
};

struct ReverbAlgorithmEntry
{
    juce::String name;
    std::unique_ptr<ReverbAlgorithm> algorithm;
};

// Tip parametresinin secenek sirasinda; sira state'e girer, yeni tipler SONA.
std::vector<ReverbAlgorithmEntry> createReverbAlgorithms();

//==============================================================================
// Algoritmalarin yapi taslari. DelayBuffer: oku -> yaz -> ilerle.

// Duz gecikme hatti; tap() ile ic noktalarindan okunabilir.
struct ReverbDelay
{
    DelayBuffer buffer;

    void prepare (int maxDelaySamples) { buffer.prepare (1, maxDelaySamples); }
    void clear() noexcept              { buffer.clear(); }

    float process (float x, float delaySamples) noexcept
    {
        const auto y = buffer.read (0, delaySamples);
        buffer.write (0, x);
        buffer.advance();
        return y;
    }

    // 'offset' ornek once hatta giren deger (process'ten ONCE cagrilmali).
    float tap (float offset) const noexcept { return buffer.read (0, offset); }
};

// Schroeder allpass: H(z) = (g + z^-D) / (1 + g z^-D). Genlik yaniti duz;
// sadece fazi (zamani) dagitir: tek bir darbeyi yogun bir yansima bulutuna
// cevirir ("diffusion").
struct ReverbAllpass
{
    DelayBuffer buffer;

    void prepare (int maxDelaySamples) { buffer.prepare (1, maxDelaySamples); }
    void clear() noexcept              { buffer.clear(); }

    float process (float x, float delaySamples, float g) noexcept
    {
        const auto delayed = buffer.read (0, delaySamples);
        const auto v = x - g * delayed;
        buffer.write (0, v);
        buffer.advance();
        return delayed + g * v;
    }

    float tap (float offset) const noexcept { return buffer.read (0, offset); }
};

// Tek kutuplu low-pass (damping / bandwidth).
struct OnePoleLowPass
{
    float coefficient = 1.0f, state = 0.0f;

    void setCutoff (double hz, double sampleRate) noexcept
    {
        coefficient = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi
                                               * juce::jmin (hz, 0.45 * sampleRate) / sampleRate));
    }

    float process (float x) noexcept { return state += coefficient * (x - state); }
    void clear() noexcept { state = 0.0f; }
};
