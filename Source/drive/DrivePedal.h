#pragma once

#include "dsp/AdaaClipper.h"
#include "dsp/Biquad.h"

#include <juce_dsp/juce_dsp.h>

#include <array>
#include <memory>
#include <vector>

// Pedal kontrolleri, amp gibi 0..10 (5 = orta).
struct DriveControls
{
    float gain  = 5.0f;
    float tone  = 5.0f;
    float level = 5.0f;
};

// Bir pedalin karakterini belirleyen sayilar.
struct DriveVoicing
{
    // Clipping'e giren bant: bas kesimi (Tube Screamer'da ~720 Hz: bas
    // clipping'e girmez, ses sikilasir) ve orta vurgusu.
    float preHighPassHz, preHighPassQ;
    float emphasisHz, emphasisDb;

    float gainMinDb, gainMaxDb; // Gain knob'u 0..10 -> bu aralik

    // Op-amp'in gain-bandwidth siniri: gain arttikca clipping ONCESI tizler
    // kesilir (kesim = gainBandwidthHz / gain). TS'de feedback'teki 51 pF bunu
    // yapar: tel/fret surtunmesi gibi tiz gurultu clipping'e 40 dB ile girip
    // cıtırtıya donusmez. 0 = yok.
    float gainBandwidthHz;

    float bias;          // asimetrik clipping (cift harmonikler); 0 = simetrik
    float clipHeadroom;  // clipping esigi; buyuk = daha temiz (Boost)
    float cleanBlend;    // temiz sinyalin cikisa eklenme orani (TS: 1)

    float toneMinHz, toneMaxHz; // Tone knob'u -> LPF kesim frekansi (ustel)
    float postLowPassHz;
    float outputTrimDb;         // Level 5'te cikis kazanci (Overdrive/Distortion: ~bypass seviyesi)
};

// Waveshaper tabanli pedal:
//
//   in --+-> HPF -> emphasis -> gain -> op-amp LPF -> [ 4x oversample -> ADAA clip -> downsample ] --+
//        |                                                                            (+) -> tone LPF -> post LPF -> level
//        +------------------------------- * cleanBlend -----------------------------+
class DrivePedal
{
public:
    explicit DrivePedal (const DriveVoicing&);

    void prepare (const juce::dsp::ProcessSpec& spec); // allocation: audio thread disinda
    void reset() noexcept;
    void setControls (const DriveControls&) noexcept;
    void process (const juce::dsp::AudioBlock<float>& block) noexcept;

private:
    static constexpr int controlBlockSize = 32;

    void processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept;

    const DriveVoicing voicing;
    const AdaaClipper clipper;
    double sampleRate = 44100.0;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    Biquad preHighPass, emphasis, toneLowPass, postLowPass;

    // Op-amp LPF (tek kutuplu), katsayi gain'e gore control block basina.
    std::array<float, Biquad::maxChannels> opAmpState {};

    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> gain { 1.0f }, level { 1.0f }, toneHz { 5000.0f };

    std::array<float, Biquad::maxChannels> previousClipInput {};
    std::array<std::array<float, controlBlockSize>, Biquad::maxChannels> clean {};
};

struct DrivePedalEntry
{
    juce::String name;
    std::unique_ptr<DrivePedal> pedal;
};

// Tip parametresinin secenek sirasinda; sira state'e girer, yeni tipler SONA.
std::vector<DrivePedalEntry> createDrivePedals();
