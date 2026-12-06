#pragma once

#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

// Modulation blogundaki tum efekt tiplerinin (rotary; ileride chorus,
// flanger, phaser) paylastigi kontroller.
struct ModulationControls
{
    bool  fast  = false; // rotary: Slow/Fast
    float depth = 0.8f;  // 0..1
    // Mix bilerek yok: rotary'de dry ile Doppler'li sesi karistirmak chorus/
    // flanger benzeri sondurmeler uretir. Chorus eklenince (orada anlamli)
    // yeni bir parametre olarak eklenecek.
};

// Modulation efekti interface'i (AmpModel ile ayni fikir). Efektler her zaman
// stereo cikis uretir: process 2 kanalli block alir, giris iki kanalin
// ortalamasi kabul edilir (zincir mono ise iki kanal zaten ayni).
//
// Thread sozlesmesi: prepare audio thread disinda; digerleri audio thread'de,
// allocation/lock yok.
class ModulationEffect
{
public:
    virtual ~ModulationEffect() = default;

    virtual void prepare (double sampleRate) = 0;

    // Ic state'i temizler, kontrolleri smoothing'siz hedeflere oturtur.
    virtual void reset() noexcept = 0;

    virtual void setControls (const ModulationControls&) noexcept = 0;

    // 2 kanal, in-place.
    virtual void process (const juce::dsp::AudioBlock<float>& stereoBlock) noexcept = 0;
};

struct ModulationEffectEntry
{
    juce::String name;
    std::unique_ptr<ModulationEffect> effect;
};

// Tip parametresinin secenek sirasinda. Sira state'e girer: yeni tipler
// SADECE sona eklenmeli.
std::vector<ModulationEffectEntry> createModulationEffects();
