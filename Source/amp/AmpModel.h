#pragma once

#include <juce_dsp/juce_dsp.h>

#include <memory>
#include <vector>

// Tum amp modellerinin paylastigi kontroller. Hepsi 0..10 (amp knob'u gibi),
// 5 = notr. Her model bunlari kendi karakterine gore yorumlar.
struct AmpControls
{
    float gain   = 5.0f;
    float bass   = 5.0f;
    float mid    = 5.0f;
    float treble = 5.0f;
    float master = 5.0f;
};

// Amp modeli interface'i. AmpBlock aktif modeli bu interface uzerinden kullanir;
// modelin icinde ne oldugunu (waveshaper, neural network...) bilmez.
//
// Thread sozlesmesi EffectBlock ile ayni: prepare audio thread disinda,
// diger her sey audio thread'de ve allocation/lock icermez.
class AmpModel
{
public:
    virtual ~AmpModel() = default;

    // spec.numChannels her zaman 2 (zincir stereo'ya acilmis olabilir).
    virtual void prepare (const juce::dsp::ProcessSpec& spec) = 0;

    // Ic state'i temizler ve kontrolleri smoothing'siz hedef degerlere oturtur.
    virtual void reset() noexcept = 0;

    // Her process'ten once cagrilir. Model degisimleri kendisi smooth eder.
    virtual void setControls (const AmpControls& controls) noexcept = 0;

    virtual void process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept = 0;
};

struct AmpModelEntry
{
    juce::String name;
    std::unique_ptr<AmpModel> model;
};

// Mevcut tum modeller, model parametresinin secenek sirasinda.
// Sira state'e (index olarak) girer: yeni modeller SADECE sona eklenmeli.
std::vector<AmpModelEntry> createAmpModels();
