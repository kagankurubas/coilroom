#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// dB cinsinden hedef alip, sample bazinda smooth edilmis lineer gain uygular.
//
// Neden smoothing: parametre block basina bir kez okunur. Gain bir block'tan
// digerine aniden ziplarsa dalga formunda basamak olusur ve "zipper noise"
// (citirti) duyulur. SmoothedValue, gecisi ~rampSeconds boyunca yayar.
//
// Multiplicative smoothing, gain'i dB uzayinda dogrusal degistirir; kulak
// seviyeyi logaritmik algiladigi icin gecis daha dogal duyulur.
// Dikkat: Multiplicative smoothing 0'a ulasamaz, bu yuzden min gain > 0
// olmali (parametre araligimiz en dusuk -60 dB = 0.001).
class GainStage
{
public:
    // Audio thread disinda (prepareToPlay) cagrilir.
    void prepare (double sampleRate, float initialDecibels)
    {
        gain.reset (sampleRate, rampSeconds);
        gain.setCurrentAndTargetValue (toGain (initialDecibels));
    }

    // Audio thread: allocation yok, lock yok.
    void setTargetDecibels (float decibels) noexcept
    {
        gain.setTargetValue (toGain (decibels));
    }

    void process (float* samples, int numSamples) noexcept
    {
        gain.applyGain (samples, numSamples);
    }

    // Tum kanallara AYNI gain egrisini uygular. (Kanal kanal process(float*)
    // cagirmak smoother'i her kanalda tekrar ilerletirdi.)
    void process (juce::AudioBuffer<float>& buffer, int numSamples) noexcept
    {
        gain.applyGain (buffer, numSamples);
    }

private:
    static float toGain (float decibels) noexcept
    {
        return juce::Decibels::decibelsToGain (decibels, -100.0f);
    }

    static constexpr double rampSeconds = 0.05;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> gain { 1.0f };
};
