#include "drive/DrivePedal.h"

namespace
{
    constexpr size_t oversamplingFactorLog2 = 2; // 4x
    constexpr double smoothingSeconds = 0.05;
    constexpr float levelRangeDb = 12.0f;        // Level knob'u +-12 dB

    float dbToGain (float db) noexcept { return juce::Decibels::decibelsToGain (db, -100.0f); }
}

DrivePedal::DrivePedal (const DriveVoicing& voicingToUse)
    : voicing (voicingToUse),
      clipper (voicingToUse.bias)
{
}

void DrivePedal::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;

    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        spec.numChannels, oversamplingFactorLog2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampler->initProcessing ((size_t) controlBlockSize);

    preHighPass.setCoefficients (BiquadCoefficients::highPass (sampleRate, voicing.preHighPassHz, voicing.preHighPassQ));
    emphasis.setCoefficients (BiquadCoefficients::peak (sampleRate, voicing.emphasisHz, 0.8, voicing.emphasisDb));
    postLowPass.setCoefficients (BiquadCoefficients::lowPass (sampleRate, voicing.postLowPassHz, 0.707));

    for (auto* smoother : { &gain, &level, &toneHz })
        smoother->reset (sampleRate, smoothingSeconds);

    reset();
}

void DrivePedal::reset() noexcept
{
    for (auto* smoother : { &gain, &level, &toneHz })
        smoother->setCurrentAndTargetValue (smoother->getTargetValue());

    toneLowPass.setCoefficients (BiquadCoefficients::lowPass (sampleRate, toneHz.getCurrentValue(), 0.707));

    for (auto* filter : { &preHighPass, &emphasis, &toneLowPass, &postLowPass })
        filter->reset();

    previousClipInput.fill (0.0f);
    opAmpState.fill (0.0f);

    if (oversampler != nullptr)
        oversampler->reset();
}

void DrivePedal::setControls (const DriveControls& controls) noexcept
{
    auto knob = [] (float value) { return juce::jlimit (0.0f, 10.0f, value) / 10.0f; };

    gain.setTargetValue (dbToGain (juce::jmap (knob (controls.gain), voicing.gainMinDb, voicing.gainMaxDb)));
    level.setTargetValue (dbToGain ((knob (controls.level) - 0.5f) * 2.0f * levelRangeDb + voicing.outputTrimDb));

    // Ustel esleme: knob'un her birimi frekansi ayni oranda degistirir (kulak boyle duyar).
    toneHz.setTargetValue (voicing.toneMinHz * std::pow (voicing.toneMaxHz / voicing.toneMinHz, knob (controls.tone)));
}

void DrivePedal::process (const juce::dsp::AudioBlock<float>& block) noexcept
{
    jassert (oversampler != nullptr && block.getNumChannels() <= Biquad::maxChannels);

    for (size_t offset = 0; offset < block.getNumSamples(); offset += (size_t) controlBlockSize)
    {
        const auto length = juce::jmin ((size_t) controlBlockSize, block.getNumSamples() - offset);
        processControlBlock (block.getSubBlock (offset, length));
    }
}

void DrivePedal::processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto numChannels = block.getNumChannels();
    const auto numSamples = block.getNumSamples();

    if (toneHz.isSmoothing())
    {
        toneHz.skip ((int) numSamples);
        toneLowPass.setCoefficients (BiquadCoefficients::lowPass (sampleRate, toneHz.getCurrentValue(), 0.707));
    }

    // Temiz yol (TS'deki gibi clipping'e girmeyen tam bant sinyal).
    for (size_t channel = 0; channel < numChannels; ++channel)
        std::copy_n (block.getChannelPointer (channel), numSamples, clean[channel].data());

    // Clipping'e giren bant
    preHighPass.process (block);
    emphasis.process (block);

    // Gain: tum kanallar ayni rampayi kullanir.
    std::array<float, controlBlockSize> ramp {};
    for (size_t i = 0; i < numSamples; ++i)
        ramp[i] = gain.getNextValue();
    for (size_t channel = 0; channel < numChannels; ++channel)
        juce::FloatVectorOperations::multiply (block.getChannelPointer (channel), ramp.data(), (int) numSamples);

    // Op-amp gain-bandwidth: yuksek gain'de clipping'e giren tizleri kes.
    if (voicing.gainBandwidthHz > 0.0f)
    {
        const auto cutoff = juce::jmin ((double) voicing.gainBandwidthHz / juce::jmax (1.0f, gain.getCurrentValue()),
                                        0.45 * sampleRate);
        const auto coefficient = (float) (1.0 - std::exp (-juce::MathConstants<double>::twoPi * cutoff / sampleRate));

        for (size_t channel = 0; channel < numChannels; ++channel)
        {
            auto* data = block.getChannelPointer (channel);
            auto state = opAmpState[channel];
            for (size_t i = 0; i < numSamples; ++i)
                data[i] = state += coefficient * (data[i] - state);
            opAmpState[channel] = state;
        }
    }

    // Nonlineer kisim 4x orneklemede
    auto upsampled = oversampler->processSamplesUp (block);
    const auto headroom = voicing.clipHeadroom;

    for (size_t channel = 0; channel < upsampled.getNumChannels(); ++channel)
    {
        auto* data = upsampled.getChannelPointer (channel);
        for (size_t i = 0; i < upsampled.getNumSamples(); ++i)
            data[i] = headroom * clipper.process (data[i] / headroom, previousClipInput[channel]);
    }

    auto output = block;
    oversampler->processSamplesDown (output);

    // Temiz yolu ekle, ton, seviye
    for (size_t channel = 0; channel < numChannels; ++channel)
        juce::FloatVectorOperations::addWithMultiply (block.getChannelPointer (channel), clean[channel].data(),
                                                      voicing.cleanBlend, (int) numSamples);

    toneLowPass.process (block);
    postLowPass.process (block);

    for (size_t i = 0; i < numSamples; ++i)
        ramp[i] = level.getNextValue();
    for (size_t channel = 0; channel < numChannels; ++channel)
        juce::FloatVectorOperations::multiply (block.getChannelPointer (channel), ramp.data(), (int) numSamples);
}

//==============================================================================
// Voicing'ler. Trim (DriveTests seviye/tepe raporlari), knob'lar 5 iken:
// - Distortion: cikis RMS'i = giris RMS'i (yogun clipping, tepeler zaten dusuk).
// - Overdrive: mizrap darbesinin TEPESI = giristeki tepe. Temiz sinyal de
//   eklendigi icin darbeler kirpilmadan gecer; RMS'e gore ayarlaninca tepeler
//   +3 dB tasip cikisi clip ediyordu. RMS'i bu yuzden bypass'tan ~3 dB dusuk.
// Boost'ta trim 0: Gain knob'u dogrudan yukseltme miktaridir (Gain 0 = bypass
// seviyesi), amaci amp'i daha sert surmek; ustlerde yumusakca kirilir.
//
// Overdrive GBW: TS'de kesim = 1 / (2 pi * R_f * 51 pF), gain = R_f / 4.7k
// -> kesim * gain ~ 660 kHz (Drive max'ta ~6.6 kHz).
namespace
{
    //                                  preHP   Q     emphHz   emphDb gainMin gainMax  GBW        bias   headroom clean toneMin  toneMax   postLPF   trim
    const DriveVoicing overdrive  {     720.0f, 0.5f, 1000.0f, 0.0f,  6.0f,  40.0f,  660000.0f, 0.00f, 1.0f,  1.0f,  700.0f,  6000.0f,  8000.0f,  -8.9f };
    const DriveVoicing distortion {     450.0f, 0.6f, 1800.0f, 4.0f, 15.0f,  55.0f,       0.0f, 0.05f, 1.0f,  0.0f, 1000.0f, 14000.0f, 12000.0f, -13.6f };
    const DriveVoicing boost      {      40.0f, 0.7f, 1000.0f, 0.0f,  0.0f,  24.0f,       0.0f, 0.00f, 1.0f,  0.0f, 1500.0f, 20000.0f, 18000.0f,   0.0f };
}

std::vector<DrivePedalEntry> createDrivePedals()
{
    std::vector<DrivePedalEntry> pedals;
    pedals.push_back ({ "Overdrive",  std::make_unique<DrivePedal> (overdrive) });
    pedals.push_back ({ "Distortion", std::make_unique<DrivePedal> (distortion) });
    pedals.push_back ({ "Boost",      std::make_unique<DrivePedal> (boost) });
    return pedals;
}
