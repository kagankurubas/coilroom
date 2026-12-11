// Pedal satiri: 9. ve 10. blok eklenince pedallar ust uste binmemeli, oklar
// (en az PedalLayout::minGap) kaybolmamali.
#include "ui/PedalLayout.h"

#include <juce_core/juce_core.h>

class PedalLayoutTests final : public juce::UnitTest
{
public:
    PedalLayoutTests() : juce::UnitTest ("PedalLayout", "UI") {}

    void runTest() override
    {
        constexpr int area = 690; // 1040 px pencerede pedal alani (ChainView, paylar disinda)

        beginTest ("8 pedala kadar tam genislik");
        for (int count = 1; count <= 8; ++count)
            expectEquals (PedalLayout::compute (area, count).pedalWidth, PedalLayout::fullWidth);

        beginTest ("9-12 pedal: alana sigar, araliklar en az minGap, pedallar okunur genislikte");
        for (int count = 2; count <= 12; ++count)
        {
            const auto layout = PedalLayout::compute (area, count);
            expectGreaterOrEqual (layout.spacing, PedalLayout::minGap, juce::String (count) + " pedal: aralik");
            expectLessOrEqual (layout.x (count - 1) + layout.pedalWidth, area, juce::String (count) + " pedal: sag kenar");

            if (count <= 10)
                expectGreaterOrEqual (layout.pedalWidth, 54, juce::String (count) + " pedal: genislik");
        }
    }
};

static PedalLayoutTests pedalLayoutTests;
