#pragma once

#include <juce_core/juce_core.h>

#include <cmath>

// Frekans -> en yakin nota (esit tampere) ve sapma (cent).
namespace Tuning
{
    struct Note
    {
        int midi = 0;        // 69 = A4
        double cents = 0.0;  // -50..+50: + = tiz (gevset), - = pes (sik)

        juce::String getName() const
        {
            static const char* const names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
            return names[((midi % 12) + 12) % 12];
        }

        int getOctave() const noexcept { return midi / 12 - 1; } // 60 = C4

        // Notanin tam (0 cent) frekansi.
        double getTargetHz (double a4Hz = 440.0) const noexcept
        {
            return a4Hz * std::pow (2.0, (midi - 69) / 12.0);
        }
    };

    inline Note fromFrequency (double hz, double a4Hz = 440.0)
    {
        const auto exact = 69.0 + 12.0 * std::log2 (hz / a4Hz);
        Note note;
        note.midi = (int) std::lround (exact);
        note.cents = (exact - note.midi) * 100.0;
        return note;
    }
}
