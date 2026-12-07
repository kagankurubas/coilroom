#pragma once

#include <array>
#include <atomic>
#include <cstdint>

// Audio thread -> tuner analizi (message thread) icin "en son ornekler" halkasi.
//
// Tek yazar (audio thread), tek okuyucu. Lock yok, allocation yok: dizi sabit
// boyutlu ve nesneyle birlikte olusur. Okuyucu kuyruk gibi her ornegi almaz;
// sadece en son N ornegi kopyalar (tuner icin yeterli, yazar hic beklemez).
// Kopyalarken yazar o bolgenin uzerine yazmissa okuma gecersiz sayilir.
// Elemanlar relaxed atomic: x86'da duz load/store, ama C++ acisindan da data
// race yok.
class TunerInput
{
public:
    static constexpr int capacity = 1 << 15; // 32768 ornek: 192 kHz'de bile ~170 ms

    // Audio thread.
    void push (const float* samples, int numSamples) noexcept
    {
        auto position = written.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
            buffer[(size_t) ((position + (std::uint64_t) i) & mask)].store (samples[i], std::memory_order_relaxed);

        written.store (position + (std::uint64_t) numSamples, std::memory_order_release);
    }

    // Okuyucu: en son 'numSamples' ornegi eskiden yeniye 'destination'a kopyalar.
    // Yeterli ornek yoksa ya da kopyalarken uzerine yazildiysa false.
    bool readLatest (float* destination, int numSamples) const noexcept
    {
        if (numSamples <= 0 || numSamples > capacity / 2)
            return false;

        const auto end = written.load (std::memory_order_acquire);
        if (end < (std::uint64_t) numSamples)
            return false;

        const auto start = end - (std::uint64_t) numSamples;
        for (int i = 0; i < numSamples; ++i)
            destination[i] = buffer[(size_t) ((start + (std::uint64_t) i) & mask)].load (std::memory_order_relaxed);

        // Kopyalarken yazar 'start'a kadar dolasip geldiyse veri bozuk.
        std::atomic_thread_fence (std::memory_order_acquire);
        return written.load (std::memory_order_relaxed) - start <= (std::uint64_t) capacity;
    }

    // Simdiye kadar yazilan ornek sayisi (okuyucu yeni veri gelip gelmedigini anlar).
    std::uint64_t getTotalWritten() const noexcept { return written.load (std::memory_order_acquire); }

private:
    static constexpr std::uint64_t mask = (std::uint64_t) capacity - 1;

    std::array<std::atomic<float>, (size_t) capacity> buffer {};
    std::atomic<std::uint64_t> written { 0 };
};
