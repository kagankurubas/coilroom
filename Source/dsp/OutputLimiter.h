#pragma once

#include <cmath>

// Cikis korumasi. Ses karti 0 dBFS ustunu sert keser (digital clipping);
// keskin koseler cıtırtı olarak duyulur. Bu sinirlayici esigin altinda sinyale
// HIC dokunmaz, ustunde tanh egrisiyle yumusakca 1.0'a yaklasir (asla gecmez):
//
//   |x| <= t :  y = x
//   |x| >  t :  y = sign(x) * (t + (1 - t) * tanh((|x| - t) / (1 - t)))
//
// Esikte egim 1 (kirilma noktasi yok). Gecikme yok, durum yok: realtime guvenli.
// Normal calismada devreye girmemeli; girdiginde meter kirmizi yanar.
namespace OutputLimiter
{
    constexpr float threshold = 0.7079458f; // -3 dBFS

    inline float process (float x) noexcept
    {
        const auto magnitude = std::abs (x);
        if (magnitude <= threshold)
            return x;

        constexpr auto range = 1.0f - threshold;
        const auto limited = threshold + range * std::tanh ((magnitude - threshold) / range);
        return x < 0.0f ? -limited : limited;
    }

    inline void process (float* data, int numSamples) noexcept
    {
        for (int i = 0; i < numSamples; ++i)
            data[i] = process (data[i]);
    }
}
