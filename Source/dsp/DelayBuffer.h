#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <vector>

// Cok kanalli halka (circular) gecikme tamponu, kesirli okuma ile.
//
// Kullanim (ornek basina):  y = read (ch, d);  write (ch, x);  ... advance();
// Bu siralamada, tam sayi d icin y(n) = x(n - d): yazilan ornek tam d ornek
// sonra okunur. Kesirli d'de 4 noktali Hermite interpolasyonu kullanilir;
// gecikme suresi kayarken ("tape" etkisi) dogrusal interpolasyondan daha
// temiz duyulur.
//
// Boyut 2'nin kuvvetine yuvarlanir: indeks sarmasi '%' yerine '&' (maske)
// ile yapilir, hizlidir.
class DelayBuffer
{
public:
    static constexpr float minDelaySamples = 3.0f; // Hermite icin gereken en az gecmis

    // Audio thread disinda (allocation).
    void prepare (int numChannels, int maxDelaySamples)
    {
        const auto size = juce::nextPowerOfTwo (maxDelaySamples + 4);
        mask = size - 1;
        data.assign ((size_t) numChannels, std::vector<float> ((size_t) size, 0.0f));
        writeIndex = 0;
    }

    void clear() noexcept
    {
        for (auto& channel : data)
            std::fill (channel.begin(), channel.end(), 0.0f);
        writeIndex = 0;
    }

    float read (size_t channel, float delaySamples) const noexcept
    {
        const auto& buffer = data[channel];
        const auto position = (float) writeIndex - juce::jlimit (minDelaySamples, (float) (mask - 3), delaySamples);
        const auto whole = (int) std::floor (position);
        const auto t = position - (float) whole;

        const auto ym1 = buffer[(size_t) ((whole - 1) & mask)];
        const auto y0  = buffer[(size_t) ( whole      & mask)];
        const auto y1  = buffer[(size_t) ((whole + 1) & mask)];
        const auto y2  = buffer[(size_t) ((whole + 2) & mask)];

        const auto c1 = 0.5f * (y1 - ym1);
        const auto c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const auto c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * t + c2) * t + c1) * t + y0;
    }

    void write (size_t channel, float sample) noexcept
    {
        data[channel][(size_t) (writeIndex & mask)] = sample;
    }

    void advance() noexcept { writeIndex = (writeIndex + 1) & mask; }

private:
    std::vector<std::vector<float>> data;
    int mask = 0;
    int writeIndex = 0;
};
