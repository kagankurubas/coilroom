#pragma once

#include "dsp/AdaaClipper.h"
#include "dsp/Biquad.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>
#include <vector>

// Fuzz kontrolleri, diger pedallar gibi 0..10 (5 = orta).
struct FuzzControls
{
    float fuzz  = 5.0f;
    float tone  = 5.0f;
    float level = 5.0f;
};

// Bir fuzz'in karakteri.
struct FuzzVoicing
{
    float inputHighPassHz;      // giris kuplaj kapasitoru: bas ne kadar clipping'e girer
    float gainMinDb, gainMaxDb; // Fuzz knob'u 0..10 -> 1. kademe kazanci
    float bias1;                // 1. kademe asimetrisi (germanyum: buyuk, cift harmonikler)

    // 2. kademe (Muff): araya giren bant ve kazanc. stage2GainDb = 0: tek kademe.
    float interHighPassHz, interLowPassHz;
    float stage2GainDb;
    float bias2;

    // Ton: scoopTone = Muff ton devresi (bas LPF ile tiz HPF arasinda karisim, ortada
    // orta frekans cukuru); degilse tek LPF (toneMinHz..toneMaxHz, ustel).
    bool scoopTone;
    float toneLowPassHz, toneHighPassHz; // scoopTone
    float toneMinHz, toneMaxHz;          // LPF ton
    float postLowPassHz;
    float outputTrimDb;                  // Level 5'te cikis kazanci (~bypass seviyesi)
};

// Fuzz pedali:
//
//   in -> HPF -> gain -> [ 4x: clip1 -> (HPF -> LPF -> gain2 -> clip2) ] -> ton -> post LPF -> level
//
// Drive'dan farki: kazanc cok yuksek (sinyal neredeyse kare dalga), temiz yol yok,
// clipping oncesi tizleri kesen op-amp LPF'i yok. Guitar volume'u kisinca giris
// clipping esiginin altina iner, ses temizlenir (Fuzz Face'in bilinen ozelligi).
class FuzzPedal
{
public:
    explicit FuzzPedal (const FuzzVoicing&);

    void prepare (const juce::dsp::ProcessSpec& spec); // allocation: audio thread disinda
    void reset() noexcept;
    void setControls (const FuzzControls&) noexcept;
    void process (const juce::dsp::AudioBlock<float>& block) noexcept;

private:
    static constexpr int controlBlockSize = 32;

    void processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept;

    const FuzzVoicing voicing;
    const AdaaClipper clipper1, clipper2;
    const float stage2Gain;
    double sampleRate = 44100.0;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    Biquad inputHighPass, interHighPass, interLowPass, toneLowPass, toneHighPass, postLowPass;

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> gain { 1.0f }, level { 1.0f }, toneHz { 5000.0f };
    juce::SmoothedValue<float> toneBlend { 0.5f };

    std::array<float, Biquad::maxChannels> previous1 {}, previous2 {};
    std::array<std::array<float, controlBlockSize>, Biquad::maxChannels> highBand {};
};

struct FuzzPedalEntry
{
    juce::String name;
    std::unique_ptr<FuzzPedal> pedal;
};

// Tip parametresinin secenek sirasinda; sira state'e girer, yeni tipler SONA.
std::vector<FuzzPedalEntry> createFuzzPedals();
