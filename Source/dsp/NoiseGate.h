#pragma once

#include <juce_dsp/juce_dsp.h>

#include <cmath>

// Noise gate: sinyal esigin altina dusunce sesi kisar (calmadigin anlardaki
// ugultu/hisirti gider), esigi asinca hemen acar.
//
// Ornek basina akis:
//   1. Detektor: kanallarin mutlak degerinin en buyugu -> envelope (hizli
//      yukselir, ~20 ms'de duser; boylece dusuk notalarin her dalga dongusunde
//      gate kapanip acilmaz).
//   2. Durum makinesi (hysteresis + hold):
//        kapali -> envelope > acilma esigi  => ac
//        acik   -> envelope > kapanma esigi => hold sayacini yenile
//                  degilse hold bitene kadar bekle, sonra kapat
//      Kapanma esigi acilmanin 'hysteresisDb' altinda: esik civarindaki sinyal
//      gate'i surekli ac-kapa yapmaz ("chattering").
//   3. Gain, hedefe (acik: 1, kapali: range) one-pole filtreyle gider:
//      acilirken attack, kapanirken release zaman sabitiyle. Ani gain
//      degisimi tik olarak duyulurdu.
//
// Stereo'da iki kanal ayni gain'i kullanir (linked): stereo goruntu kaymaz.
class NoiseGate
{
public:
    struct Settings
    {
        float thresholdDb  = -60.0f;
        float hysteresisDb = 4.0f;
        float attackMs     = 0.5f;
        float holdMs       = 20.0f;
        float releaseMs    = 100.0f; // zaman sabiti: gain bu surede yolun ~%63'unu kapatir
        float rangeDb      = -80.0f; // kapaliyken uygulanan kisma
    };

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        detectorCoefficient = timeConstantToCoefficient (detectorReleaseMs);
        setSettings (settings);
        reset();
    }

    // Kapali baslar; ilk notada attack suresi (0.5 ms) icinde acilir.
    void reset() noexcept
    {
        envelope = 0.0f;
        open = false;
        holdCounter = 0;
        gain = rangeGain;
    }

    // Audio thread'den cagrilabilir: sadece aritmetik.
    void setSettings (const Settings& newSettings) noexcept
    {
        settings = newSettings;
        openThreshold  = dbToGain (settings.thresholdDb);
        closeThreshold = dbToGain (settings.thresholdDb - settings.hysteresisDb);
        rangeGain      = dbToGain (settings.rangeDb);
        attackCoefficient  = timeConstantToCoefficient (settings.attackMs);
        releaseCoefficient = timeConstantToCoefficient (settings.releaseMs);
        holdSamples = juce::roundToInt (settings.holdMs * 0.001 * sampleRate);
    }

    void process (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        const auto numChannels = block.getNumChannels();
        blockMaxEnvelope = 0.0f;

        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            float peak = 0.0f;
            for (size_t channel = 0; channel < numChannels; ++channel)
                peak = juce::jmax (peak, std::abs (block.getSample ((int) channel, (int) i)));

            processDetector (peak);
            blockMaxEnvelope = juce::jmax (blockMaxEnvelope, envelope);

            for (size_t channel = 0; channel < numChannels; ++channel)
                block.getChannelPointer (channel)[i] *= gain;
        }
    }

    // Teshis/gorsel gosterge icin (process'in calistigi thread'den).
    bool isOpen() const noexcept         { return open; }
    float getCurrentGain() const noexcept { return gain; }
    float getEnvelope() const noexcept   { return envelope; }
    float getBlockMaxEnvelope() const noexcept { return blockMaxEnvelope; } // son process()'teki en yuksek

private:
    void processDetector (float peak) noexcept
    {
        envelope = juce::jmax (peak, envelope * detectorCoefficient);

        if (! open)
        {
            if (envelope > openThreshold)
            {
                open = true;
                holdCounter = holdSamples;
            }
        }
        else if (envelope > closeThreshold)
        {
            holdCounter = holdSamples;
        }
        else if (holdCounter > 0)
        {
            --holdCounter;
        }
        else
        {
            open = false;
        }

        const auto target = open ? 1.0f : rangeGain;
        const auto coefficient = target > gain ? attackCoefficient : releaseCoefficient;
        gain = target + coefficient * (gain - target);
    }

    float timeConstantToCoefficient (float milliseconds) const noexcept
    {
        if (milliseconds <= 0.0f)
            return 0.0f; // aninda
        return (float) std::exp (-1.0 / (milliseconds * 0.001 * sampleRate));
    }

    static float dbToGain (float db) noexcept { return juce::Decibels::decibelsToGain (db, -120.0f); }

    static constexpr float detectorReleaseMs = 20.0f;

    double sampleRate = 44100.0;
    Settings settings;

    float openThreshold = 0.0f, closeThreshold = 0.0f, rangeGain = 0.0f;
    float attackCoefficient = 0.0f, releaseCoefficient = 0.0f, detectorCoefficient = 0.0f;
    int holdSamples = 0;

    float envelope = 0.0f;
    float blockMaxEnvelope = 0.0f;
    float gain = 0.0f;
    bool open = false;
    int holdCounter = 0;
};
