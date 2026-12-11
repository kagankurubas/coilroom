#include "fuzz/FuzzPedal.h"

namespace
{
    constexpr size_t oversamplingFactorLog2 = 2; // 4x
    constexpr int oversamplingFactor = 1 << oversamplingFactorLog2;
    constexpr double smoothingSeconds = 0.05;
    constexpr float levelRangeDb = 12.0f;        // Level knob'u +-12 dB

    float dbToGain (float db) noexcept { return juce::Decibels::decibelsToGain (db, -100.0f); }
}

FuzzPedal::FuzzPedal (const FuzzVoicing& voicingToUse)
    : voicing (voicingToUse),
      clipper1 (voicingToUse.bias1),
      clipper2 (voicingToUse.bias2),
      stage2Gain (dbToGain (voicingToUse.stage2GainDb))
{
}

void FuzzPedal::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;

    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        spec.numChannels, oversamplingFactorLog2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampler->initProcessing ((size_t) controlBlockSize);

    const auto oversampledRate = sampleRate * oversamplingFactor;
    inputHighPass.setCoefficients (BiquadCoefficients::highPass (sampleRate, voicing.inputHighPassHz, 0.707));
    if (voicing.stage2GainDb > 0.0f)
    {
        interHighPass.setCoefficients (BiquadCoefficients::highPass (oversampledRate, voicing.interHighPassHz, 0.707));
        interLowPass.setCoefficients (BiquadCoefficients::lowPass (oversampledRate, voicing.interLowPassHz, 0.707));
    }
    if (voicing.scoopTone)
    {
        toneLowPass.setCoefficients (BiquadCoefficients::lowPass (sampleRate, voicing.toneLowPassHz, 0.5));
        toneHighPass.setCoefficients (BiquadCoefficients::highPass (sampleRate, voicing.toneHighPassHz, 0.5));
    }
    postLowPass.setCoefficients (BiquadCoefficients::lowPass (sampleRate, voicing.postLowPassHz, 0.707));

    for (auto* smoother : { &gain, &level, &toneHz })
        smoother->reset (sampleRate, smoothingSeconds);
    toneBlend.reset (sampleRate, smoothingSeconds);

    reset();
}

void FuzzPedal::reset() noexcept
{
    for (auto* smoother : { &gain, &level, &toneHz })
        smoother->setCurrentAndTargetValue (smoother->getTargetValue());
    toneBlend.setCurrentAndTargetValue (toneBlend.getTargetValue());

    if (! voicing.scoopTone)
        toneLowPass.setCoefficients (BiquadCoefficients::lowPass (sampleRate, toneHz.getCurrentValue(), 0.707));

    for (auto* filter : { &inputHighPass, &interHighPass, &interLowPass, &toneLowPass, &toneHighPass, &postLowPass })
        filter->reset();

    previous1.fill (0.0f);
    previous2.fill (0.0f);

    if (oversampler != nullptr)
        oversampler->reset();
}

void FuzzPedal::setControls (const FuzzControls& controls) noexcept
{
    auto knob = [] (float value) { return juce::jlimit (0.0f, 10.0f, value) / 10.0f; };

    gain.setTargetValue (dbToGain (juce::jmap (knob (controls.fuzz), voicing.gainMinDb, voicing.gainMaxDb)));
    level.setTargetValue (dbToGain ((knob (controls.level) - 0.5f) * 2.0f * levelRangeDb + voicing.outputTrimDb));
    if (! voicing.scoopTone)
        toneHz.setTargetValue (voicing.toneMinHz * std::pow (voicing.toneMaxHz / voicing.toneMinHz, knob (controls.tone)));
    toneBlend.setTargetValue (knob (controls.tone));
}

void FuzzPedal::process (const juce::dsp::AudioBlock<float>& block) noexcept
{
    jassert (oversampler != nullptr && block.getNumChannels() <= Biquad::maxChannels);

    for (size_t offset = 0; offset < block.getNumSamples(); offset += (size_t) controlBlockSize)
    {
        const auto length = juce::jmin ((size_t) controlBlockSize, block.getNumSamples() - offset);
        processControlBlock (block.getSubBlock (offset, length));
    }
}

void FuzzPedal::processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto numChannels = block.getNumChannels();
    const auto numSamples = block.getNumSamples();

    if (! voicing.scoopTone && toneHz.isSmoothing())
    {
        toneHz.skip ((int) numSamples);
        toneLowPass.setCoefficients (BiquadCoefficients::lowPass (sampleRate, toneHz.getCurrentValue(), 0.707));
    }

    inputHighPass.process (block);

    std::array<float, controlBlockSize> ramp {};
    for (size_t i = 0; i < numSamples; ++i)
        ramp[i] = gain.getNextValue();
    for (size_t channel = 0; channel < numChannels; ++channel)
        juce::FloatVectorOperations::multiply (block.getChannelPointer (channel), ramp.data(), (int) numSamples);

    // Nonlineer kisim 4x orneklemede (kademeler arasi filtreler de).
    auto upsampled = oversampler->processSamplesUp (block);
    const auto twoStages = voicing.stage2GainDb > 0.0f;

    for (size_t channel = 0; channel < upsampled.getNumChannels(); ++channel)
    {
        auto* data = upsampled.getChannelPointer (channel);
        auto& p1 = previous1[channel];
        auto& p2 = previous2[channel];

        for (size_t i = 0; i < upsampled.getNumSamples(); ++i)
        {
            auto x = clipper1.process (data[i], p1);

            if (twoStages)
            {
                x = interLowPass.processSample (channel, interHighPass.processSample (channel, x));
                x = clipper2.process (stage2Gain * x, p2);
            }

            data[i] = x;
        }
    }

    auto output = block;
    oversampler->processSamplesDown (output);

    // Ton
    if (voicing.scoopTone)
    {
        // Muff: (1 - t) * bas LPF + t * tiz HPF. Ortada iki egri ayrilir: orta frekans cukuru.
        for (size_t channel = 0; channel < numChannels; ++channel)
        {
            auto* data = block.getChannelPointer (channel);
            for (size_t i = 0; i < numSamples; ++i)
                highBand[channel][i] = toneHighPass.processSample (channel, data[i]);
        }
        toneLowPass.process (block);

        for (size_t i = 0; i < numSamples; ++i)
            ramp[i] = toneBlend.getNextValue();
        for (size_t channel = 0; channel < numChannels; ++channel)
        {
            auto* data = block.getChannelPointer (channel);
            for (size_t i = 0; i < numSamples; ++i)
                data[i] += ramp[i] * (highBand[channel][i] - data[i]);
        }
    }
    else
    {
        toneBlend.skip ((int) numSamples);
        toneLowPass.process (block);
    }

    postLowPass.process (block);

    for (size_t i = 0; i < numSamples; ++i)
        ramp[i] = level.getNextValue();
    for (size_t channel = 0; channel < numChannels; ++channel)
        juce::FloatVectorOperations::multiply (block.getChannelPointer (channel), ramp.data(), (int) numSamples);
}

//==============================================================================
// Voicing'ler. Trim: Level 5, Fuzz 5'te cikis RMS'i ~ giris RMS'i (FuzzTests seviye raporu).
//
// Face: iki transistorlu germanyum fuzz. Genis bant girer (kuplaj ~90 Hz), tek ve
//   asimetrik kademe (bias -> cift harmonikler, sicak ve yuvarlak), orijinalde ton
//   knob'u yok: burada tizleri yumusatan bir LPF.
// Muff: iki clipping kademesi, arada bant (~100 Hz - 3 kHz), cok yuksek sustain;
//   ton devresi 400 Hz LPF ile 1.2 kHz HPF'i karistirir, ortada orta cukuru.
namespace
{
    //                         inHP    gMin   gMax   bias1  intHP   intLP    g2     bias2  scoop  toneLP  toneHP   tMin     tMax     post      trim
    const FuzzVoicing face { 90.0f,  18.0f, 46.0f, 0.35f,   0.0f,     0.0f,  0.0f, 0.0f,  false,   0.0f,    0.0f, 1500.0f, 9000.0f, 10000.0f, -18.7f };
    const FuzzVoicing muff { 60.0f,  14.0f, 44.0f, 0.05f, 100.0f,  3000.0f, 20.0f, 0.0f,  true,  400.0f, 1200.0f,    0.0f,    0.0f,  9000.0f, -10.5f };
}

std::vector<FuzzPedalEntry> createFuzzPedals()
{
    std::vector<FuzzPedalEntry> pedals;
    pedals.push_back ({ "Face", std::make_unique<FuzzPedal> (face) });
    pedals.push_back ({ "Muff", std::make_unique<FuzzPedal> (muff) });
    return pedals;
}
