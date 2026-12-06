#pragma once

#include "dsp/Biquad.h"

#include <array>

// 5 bantli parametrik EQ:
//
//   Low Cut (HPF) -> Low (shelf) -> Mid (peak) -> High (shelf) -> High Cut (LPF) -> Level
//
// Varsayilan ayarlar duzdur (gain'ler 0, cut'lar sinirda). Kazanci 0 dB olan
// shelf/peak filtresi matematiksel olarak birim filtredir (pay = payda).
//
// Knob cevrilirken: ayarlar 32 orneklik control block'larda hedefe dogru
// yumusak yaklasir (frekanslar oransal, dB'ler dogrusal), katsayilar sadece
// degisirken yeniden hesaplanir. Allocation yok: realtime guvenli.
class GuitarEq
{
public:
    struct Settings
    {
        float lowCutHz   = 20.0f;
        float lowFreqHz  = 120.0f;
        float lowGainDb  = 0.0f;
        float midFreqHz  = 800.0f;
        float midGainDb  = 0.0f;
        float midQ       = 0.7f;
        float highFreqHz = 4000.0f;
        float highGainDb = 0.0f;
        float highCutHz  = 20000.0f;
        float levelDb    = 0.0f;

        bool operator== (const Settings&) const = default;
    };

    void prepare (double sampleRate, int numChannels);
    void reset() noexcept;                       // smoothing'i atla, hedefe otur
    void setSettings (const Settings&) noexcept; // hedef
    void process (const juce::dsp::AudioBlock<float>&) noexcept;

    // Bu ayarlarin toplam genlik yaniti (dB). DSP ile ayni katsayilar: GUI
    // egrisi ve testler bunu kullanir.
    static double responseDb (const Settings&, double sampleRate, double frequency);

    static constexpr int numBands = 5;

private:
    static constexpr int controlBlockSize = 32;

    static std::array<BiquadCoefficients, numBands> makeCoefficients (const Settings&, double sampleRate);
    void applyCoefficients() noexcept;
    bool advanceSmoothing (int numSamples) noexcept;
    void processControlBlock (const juce::dsp::AudioBlock<float>&) noexcept;

    double sampleRate = 44100.0;
    Settings current, target;
    std::array<Biquad, numBands> filters;
};
