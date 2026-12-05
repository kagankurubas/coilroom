#pragma once

#include <atomic>

// Audio thread -> GUI thread peak seviye aktarimi. Lock-free.
//
// Audio thread her block'un peak'ini push eder; GUI timer'i, son okumadan bu
// yana gorulen EN YUKSEK peak'i alip sifirlar. Boylece GUI 30 Hz'de okurken
// arada gecen birkac block'taki kisa bir tepe kaybolmaz.
class PeakMeterSource
{
public:
    static_assert (std::atomic<float>::is_always_lock_free,
                   "atomic<float> lock-free degilse audio thread'de kullanilamaz");

    // Audio thread. "fetch-max": sadece yeni deger buyukse yazar.
    void pushPeak (float peak) noexcept
    {
        auto previous = maxPeak.load (std::memory_order_relaxed);
        while (peak > previous
               && ! maxPeak.compare_exchange_weak (previous, peak, std::memory_order_relaxed))
        {
            // compare_exchange_weak basarisiz olursa 'previous' guncellenir; tekrar dene.
        }
    }

    // GUI thread. Biriken peak'i okur ve sifirlar (tek atomik islem).
    float takePeak() noexcept
    {
        return maxPeak.exchange (0.0f, std::memory_order_relaxed);
    }

private:
    std::atomic<float> maxPeak { 0.0f };
};
