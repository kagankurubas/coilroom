#pragma once

#include <juce_dsp/juce_dsp.h>

#include <vector>

// "Kis -> degistir -> ac" gecisleri icin kisa fade.
//
// Sinyal yolunda ani bir degisiklik (zincir sirasi, amp modeli) dalga formunda
// basamak yaratir ve "tik" sesi olarak duyulur. Cozum: once ciktiyi ~10 ms'de
// sifira indir, sessizken degisikligi yap, sonra tekrar ac.
//
// Kullanim (audio thread, her block basinda):
//   if (degisiklikIsteniyor) { if (fader.isSilent()) { degistir(); fader.beginFadeIn(); }
//                              else fader.beginFadeOut(); }
//   else fader.beginFadeIn();
//   ... isle ...
//   fader.apply (block);
class TransitionFader
{
public:
    // Audio thread disinda.
    void prepare (double sampleRate, int maxBlockSize, double fadeSeconds = 0.01)
    {
        gain.reset (sampleRate, fadeSeconds);
        gain.setCurrentAndTargetValue (1.0f);
        ramp.assign ((size_t) juce::jmax (1, maxBlockSize), 0.0f);
    }

    void beginFadeOut() noexcept { gain.setTargetValue (0.0f); }
    void beginFadeIn() noexcept  { gain.setTargetValue (1.0f); }

    bool isSilent() const noexcept
    {
        return ! gain.isSmoothing() && gain.getCurrentValue() <= 0.0f;
    }

    void apply (const juce::dsp::AudioBlock<float>& block) noexcept
    {
        if (! gain.isSmoothing())
        {
            if (gain.getCurrentValue() <= 0.0f)
                block.clear();
            return; // tam acik: dokunma
        }

        const auto numSamples = block.getNumSamples();
        jassert (numSamples <= ramp.size());

        // Ramp'i bir kez hesapla, tum kanallara ayni egriyi uygula.
        for (size_t i = 0; i < numSamples; ++i)
            ramp[i] = gain.getNextValue();

        for (size_t channel = 0; channel < block.getNumChannels(); ++channel)
            juce::FloatVectorOperations::multiply (block.getChannelPointer (channel),
                                                   ramp.data(), (int) numSamples);
    }

private:
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> gain { 1.0f };
    std::vector<float> ramp;
};
