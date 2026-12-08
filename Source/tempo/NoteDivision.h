#pragma once

#include <juce_core/juce_core.h>

#include <array>

// Tempo'ya bagli sureler icin nota bolumleri. Carpanlar dortluk notaya
// (1 vurus) gore: noktali = 1.5x, triole = 2/3x.
//
// Sira parametre secenek sirasidir ve state'e girer: yeni bolumler SADECE
// sona eklenmeli.
namespace NoteDivision
{
    struct Entry
    {
        const char* name;
        double beats; // dortluk cinsinden uzunluk
    };

    inline constexpr std::array<Entry, 9> all { {
        { "1/2",   2.0 },
        { "1/4.",  1.5 },
        { "1/4",   1.0 },
        { "1/4T",  2.0 / 3.0 },
        { "1/8.",  0.75 },
        { "1/8",   0.5 },
        { "1/8T",  1.0 / 3.0 },
        { "1/16.", 0.375 },
        { "1/16",  0.25 },
    } };

    inline constexpr int defaultIndex = 2; // 1/4

    inline juce::StringArray names()
    {
        juce::StringArray result;
        for (const auto& entry : all)
            result.add (entry.name);
        return result;
    }

    // Audio thread'de de cagrilir: allocation yok.
    inline double toMs (int index, double bpm) noexcept
    {
        const auto& entry = all[(size_t) juce::jlimit (0, (int) all.size() - 1, index)];
        return 60000.0 / juce::jmax (1.0, bpm) * entry.beats;
    }
}
