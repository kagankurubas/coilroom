#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <optional>

// Tap tempo: dugmeye basilan anlardan tempo (BPM) hesaplar.
//
// - Iki vurustan sonra sonuc verir; son en fazla 4 araligin ortalamasini alir
//   (elle vurmadaki titreme ortalamayla azalir).
// - 2 sn'den uzun ara: yeni seri baslar (eski vuruslar unutulur).
// - Ortalamadan %35'ten fazla sapan aralik: kullanici yeni bir tempo
//   vuruyor demektir; eski araliklar atilir, seri bu aralikla devam eder.
//
// Message thread (UI) sinifi; saat disaridan verilir, boylece test edilebilir.
class TapTempo
{
public:
    static constexpr double resetAfterSeconds = 2.0;
    static constexpr double maxDeviation = 0.35;
    static constexpr int maxIntervals = 4;

    // timeSeconds: monoton artan saat (or. Time::getMillisecondCounterHiRes()/1000).
    std::optional<double> tap (double timeSeconds) noexcept
    {
        if (hasLastTap)
        {
            const auto interval = timeSeconds - lastTap;

            if (interval <= 0.0 || interval > resetAfterSeconds)
            {
                numIntervals = 0;
            }
            else
            {
                if (numIntervals > 0 && std::abs (interval - average()) > maxDeviation * average())
                    numIntervals = 0;

                // Kaydirarak ekle (en eski atilir).
                if (numIntervals == maxIntervals)
                {
                    for (int i = 1; i < maxIntervals; ++i)
                        intervals[(size_t) i - 1] = intervals[(size_t) i];
                    --numIntervals;
                }
                intervals[(size_t) numIntervals++] = interval;
            }
        }

        hasLastTap = true;
        lastTap = timeSeconds;

        if (numIntervals == 0)
            return std::nullopt;
        return 60.0 / average();
    }

    void reset() noexcept
    {
        hasLastTap = false;
        numIntervals = 0;
    }

private:
    double average() const noexcept
    {
        double sum = 0.0;
        for (int i = 0; i < numIntervals; ++i)
            sum += intervals[(size_t) i];
        return sum / numIntervals;
    }

    std::array<double, maxIntervals> intervals {};
    int numIntervals = 0;
    bool hasLastTap = false;
    double lastTap = 0.0;
};
