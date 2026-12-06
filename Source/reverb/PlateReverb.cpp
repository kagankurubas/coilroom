#include "reverb/PlateReverb.h"

namespace
{
    constexpr double referenceRate = 29761.0; // makaledeki ornekleme hizi

    // Makaledeki degerler (29761 Hz'de ornek).
    constexpr std::array<double, 4> inputDiffuserSamples { 142, 107, 379, 277 };
    constexpr std::array<float, 4> inputDiffusion { 0.75f, 0.75f, 0.625f, 0.625f };
    constexpr float decayDiffusion1 = 0.70f; // modulasyonlu allpass
    constexpr float decayDiffusion2 = 0.50f;
    constexpr double modulationExcursion = 16.0;

    // Sol dal: 672 (mod AP), 4453, 1800 (AP), 3720. Sag dal: 908, 4217, 2656, 3163.
    // Bir "yarim tur" (bir dal) ortalama ~0.36 sn; decay bu sure uzerinden hesaplanir.
    constexpr double halfLoopSeconds = (672 + 4453 + 1800 + 3720 + 908 + 4217 + 2656 + 3163) / 2.0 / referenceRate;

    // Cikis tap'leri (makale, tablo 2): L icin
    //   +sag.delay1[266] +sag.delay1[2974] -sag.allpass[1913] +sag.delay2[1996]
    //   -sol.delay1[1990] -sol.allpass[187] -sol.delay2[1066]
    // R icin ayni yapi, dallar yer degistirmis.
    constexpr std::array<double, 7> leftTapSamples  { 266, 2974, 1913, 1996, 1990, 187, 1066 };
    constexpr std::array<double, 7> rightTapSamples { 353, 3627, 1228, 2673, 2111, 335, 121 };
}

PlateReverb::PlateReverb (const Voicing& voicingToUse)
    : voicing (voicingToUse)
{
}

float PlateReverb::scaled (double samplesAt29761) const noexcept
{
    return (float) (samplesAt29761 * sampleRate / referenceRate);
}

void PlateReverb::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    modulationSamples = scaled (modulationExcursion * voicing.modulationDepth);
    lfoIncrement = voicing.modulationHz / sampleRate;

    for (size_t i = 0; i < inputDiffusers.size(); ++i)
    {
        inputDiffuserLengths[i] = scaled (inputDiffuserSamples[i]);
        inputDiffusers[i].prepare ((int) inputDiffuserLengths[i] + 4);
    }

    auto prepareTank = [&] (Tank& tank, double modAp, double d1, double ap, double d2)
    {
        tank.modulatedAllpassLength = scaled (modAp);
        tank.delay1Length = scaled (d1);
        tank.allpassLength = scaled (ap);
        tank.delay2Length = scaled (d2);

        tank.modulatedAllpass.prepare ((int) std::ceil (tank.modulatedAllpassLength + modulationSamples) + 4);
        tank.delay1.prepare ((int) tank.delay1Length + 4);
        tank.allpass.prepare ((int) tank.allpassLength + 4);
        tank.delay2.prepare ((int) tank.delay2Length + 4);
    };

    prepareTank (left,  672, 4453, 1800, 3720);
    prepareTank (right, 908, 4217, 2656, 3163);

    for (size_t k = 0; k < leftTaps.size(); ++k)
    {
        leftTaps[k]  = scaled (leftTapSamples[k]);
        rightTaps[k] = scaled (rightTapSamples[k]);
    }

    bandwidth.setCutoff (voicing.bandwidthHz, sampleRate);
    outputGain = 0.6f * juce::Decibels::decibelsToGain (voicing.outputTrimDb);

    setSettings (settings);
    reset();
}

void PlateReverb::Tank::clear() noexcept
{
    modulatedAllpass.clear();
    allpass.clear();
    delay1.clear();
    delay2.clear();
    damping.clear();
    output = 0.0f;
}

void PlateReverb::reset() noexcept
{
    bandwidth.clear();
    for (auto& diffuser : inputDiffusers)
        diffuser.clear();
    left.clear();
    right.clear();
    lfoPhase = 0.0;
}

void PlateReverb::setSettings (const ReverbSettings& newSettings) noexcept
{
    settings = newSettings;

    // Her yarim turda sinyal iki kez 'decay' ile carpilir:
    // decay^(2 * RT60 / halfLoop) = 10^-3.
    const auto rt60 = juce::jmax (0.05, (double) settings.decaySeconds);
    decay = (float) juce::jmin (0.98, std::pow (10.0, -3.0 * halfLoopSeconds / (2.0 * rt60)));

    left.damping.setCutoff (settings.toneHz, sampleRate);
    right.damping.setCutoff (settings.toneHz, sampleRate);
}

float PlateReverb::Tank::process (float input, float modulation, float decayGain) noexcept
{
    // Makalede modulasyonlu allpass'in isareti ters (-0.7).
    auto x = modulatedAllpass.process (input, modulatedAllpassLength + modulation, -decayDiffusion1);
    x = delay1.process (x, delay1Length);
    x = damping.process (x) * decayGain;
    x = allpass.process (x, allpassLength, decayDiffusion2);
    output = delay2.process (x, delay2Length) * decayGain;
    return output;
}

void PlateReverb::process (const float* input, float* wetLeft, float* wetRight, int numSamples) noexcept
{
    for (int n = 0; n < numSamples; ++n)
    {
        // Cikis tap'leri: bu ornekteki yazmalardan ONCE (hepsi ayni andaki durumu okur).
        const auto& lt = leftTaps;
        const auto& rt = rightTaps;

        wetLeft[n] = outputGain * ( right.delay1.tap (lt[0]) + right.delay1.tap (lt[1])
                                  - right.allpass.tap (lt[2]) + right.delay2.tap (lt[3])
                                  - left.delay1.tap (lt[4]) - left.allpass.tap (lt[5]) - left.delay2.tap (lt[6]));

        wetRight[n] = outputGain * ( left.delay1.tap (rt[0]) + left.delay1.tap (rt[1])
                                   - left.allpass.tap (rt[2]) + left.delay2.tap (rt[3])
                                   - right.delay1.tap (rt[4]) - right.allpass.tap (rt[5]) - right.delay2.tap (rt[6]));

        // Giris: bandwidth + diffusion
        auto x = bandwidth.process (input[n]);
        for (size_t i = 0; i < inputDiffusers.size(); ++i)
            x = inputDiffusers[i].process (x, inputDiffuserLengths[i], inputDiffusion[i]);

        // Iki dal birbirinin bir onceki ciktisini alir ("8" sekli). Modulasyon
        // iki dalda 90 derece farkli (sin / cos): kuyruk daha genis ve canli.
        const auto angle = juce::MathConstants<double>::twoPi * lfoPhase;
        lfoPhase += lfoIncrement;
        lfoPhase -= std::floor (lfoPhase);

        const auto fromRight = right.output;
        const auto fromLeft  = left.output;
        left.process  (x + fromRight, modulationSamples * (float) std::sin (angle), decay);
        right.process (x + fromLeft,  modulationSamples * (float) std::cos (angle), decay);
    }
}
