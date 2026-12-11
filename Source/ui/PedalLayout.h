#pragma once

#include <algorithm>

// Pedal satirinin yerlesimi (ChainView). 8 pedala kadar pedallar tam
// genislikte (72 px) ve aralarinda en az minGap var. Daha fazla pedal sigmazsa
// pedallar daralir: aradaki bosluk (ok ve surukle-birak isareti) minGap'in
// altina inmez, pedallar ust uste binmez. Test: Tests/PedalLayoutTests.cpp.
struct PedalLayout
{
    static constexpr int fullWidth = 72, minGap = 16;

    int pedalWidth = fullWidth;
    int spacing = 0; // bir pedalin sagi ile sonrakinin solu arasi

    static PedalLayout compute (int areaWidth, int count)
    {
        PedalLayout layout;
        if (count <= 1)
            return layout;

        layout.pedalWidth = std::max (1, std::min (fullWidth, (areaWidth - (count - 1) * minGap) / count));
        layout.spacing = (areaWidth - layout.pedalWidth * count) / (count - 1);
        return layout;
    }

    int x (int position) const { return position * (pedalWidth + spacing); }
};
