#include <juce_core/juce_core.h>

#include "dsp/OutputLimiter.h"

class OutputLimiterTests final : public juce::UnitTest
{
public:
    OutputLimiterTests() : juce::UnitTest ("OutputLimiter", "DSP") {}

    void runTest() override
    {
        beginTest ("Esik (-3 dBFS) altinda sinyale dokunmaz");
        {
            bool untouched = true;
            for (float x = -OutputLimiter::threshold; x <= OutputLimiter::threshold; x += 0.001f)
                untouched = untouched && OutputLimiter::process (x) == x;
            expect (untouched);
        }

        beginTest ("Ustunde 1.0'i asla gecmez, monoton ve surekli");
        {
            float previous = OutputLimiter::process (0.0f), previousX = 0.0f;
            bool monotonic = true, bounded = true, continuous = true;
            for (int step = 1; step < 40000; ++step)
            {
                const auto x = (float) step * 0.0005f;
                const auto y = OutputLimiter::process (x);
                monotonic  = monotonic && y >= previous;
                bounded    = bounded && y <= 1.0f && OutputLimiter::process (-x) == -y;
                continuous = continuous && (y - previous) <= (x - previousX) + 1.0e-6f; // egim <= 1, sicrama yok
                previous = y;
                previousX = x;
            }
            expect (monotonic);
            expect (bounded);
            expect (continuous);
        }
    }
};

static OutputLimiterTests outputLimiterTests;
