#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>

// MIDI Program Change -> preset secimi.
//
// Preset yuklemek (dosya okuma, APVTS replaceState) audio thread'de yapilamaz.
// Bu yuzden audio thread sadece gelen program numarasini bir atomic'e yazar;
// message thread'deki bir timer onu alip PresetManager::loadByIndex ile yukler.
// Ayni block'ta birden fazla Program Change gelirse sonuncusu gecerli.
namespace ProgramChange
{
    // Audio thread: block'taki son Program Change'in numarasi (0-127), yoksa -1.
    // Ham byte'lara bakar: MidiMessage kurmaz, allocation yok. Tum kanallar (omni).
    inline int findLast (const juce::MidiBuffer& midi) noexcept
    {
        int program = -1;
        for (const auto metadata : midi)
            if (metadata.numBytes >= 2 && (metadata.data[0] & 0xf0) == 0xc0)
                program = metadata.data[1] & 0x7f;

        return program;
    }

    // Tek yazar (audio thread ya da host'un setCurrentProgram'i), tek okuyucu
    // (message thread timer'i). Lock-free; okunmamis eski istegin uzerine yazilir.
    class Pending
    {
    public:
        void push (int program) noexcept
        {
            if (program >= 0)
                value.store (program, std::memory_order_release);
        }

        // Bekleyen istek varsa dondurur ve temizler, yoksa -1.
        int take() noexcept { return value.exchange (-1, std::memory_order_acq_rel); }

    private:
        std::atomic<int> value { -1 };
    };
}
