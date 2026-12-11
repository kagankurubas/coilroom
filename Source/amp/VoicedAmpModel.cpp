#include "amp/VoicedAmpModel.h"

namespace
{
    constexpr size_t oversamplingFactorLog2 = 2; // 2^2 = 4x
    constexpr double smoothingSeconds = 0.05;

    constexpr float toneRangeDb = 12.0f;          // ton knob'lari +-12 dB
    constexpr float masterRangeDb = 15.0f;        // master knob'u +-15 dB
    // Shelf koseleri gitarin, kabinden SONRA duyulan bandina gore: kabin ~80 Hz
    // altini ve ~5 kHz ustunu zaten keser. 120 Hz / 3.2 kHz'te knob'lar o kesik
    // bolgeleri degistiriyordu (Bass 0 -> 10, 100-300 Hz'te sadece ~7 dB).
    constexpr double bassShelfHz = 250.0;
    constexpr double trebleShelfHz = 2200.0;
    constexpr double toneQ = 0.707;

    // 0..10 knob -> +-range dB (5 = 0 dB)
    float knobToDb (float knob, float range) noexcept
    {
        return (juce::jlimit (0.0f, 10.0f, knob) - 5.0f) / 5.0f * range;
    }

    float dbToGain (float db) noexcept
    {
        return juce::Decibels::decibelsToGain (db, -100.0f);
    }
}

VoicedAmpModel::VoicedAmpModel (const AmpVoicing& voicingToUse)
    : voicing (voicingToUse),
      clipper (voicingToUse.bias)
{
    jassert (voicing.numStages >= 1 && voicing.numStages <= maxStages);

    interStageGain = dbToGain (voicing.interStageGainDb);
}

void VoicedAmpModel::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;

    // Oversampler kendi buffer'larini burada ayirir (allocation: audio thread disinda).
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        spec.numChannels, oversamplingFactorLog2,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampler->initProcessing ((size_t) controlBlockSize);

    const auto oversampledRate = sampleRate * (double) oversampler->getOversamplingFactor();

    inputHighPass.setCoefficients (BiquadCoefficients::highPass (sampleRate, voicing.inputHighPassHz, 0.707));
    preEmphasis.setCoefficients (BiquadCoefficients::peak (sampleRate, voicing.preEmphasisHz, 0.8, voicing.preEmphasisDb));
    postLowPass.setCoefficients (BiquadCoefficients::lowPass (sampleRate, voicing.postLowPassHz, 0.707));

    for (auto& filter : interStageHighPass)
        filter.setCoefficients (BiquadCoefficients::highPass (oversampledRate, voicing.interStageHighPassHz, 0.707));

    if (voicing.interStageLowPassHz > 0.0f)
        for (auto& filter : interStageLowPass)
            filter.setCoefficients (BiquadCoefficients::lowPass (oversampledRate, voicing.interStageLowPassHz, 0.707));

    for (auto* smoother : { &preGain, &outputGain })
        smoother->reset (sampleRate, smoothingSeconds);

    for (auto* smoother : { &bassDb, &midDb, &trebleDb })
        smoother->reset (sampleRate, smoothingSeconds);

    reset();
}

void VoicedAmpModel::reset() noexcept
{
    // Kontrolleri hedefe "snap" et: model yeni secildiginde 0'dan fade duyulmasin.
    for (auto* smoother : { &preGain, &outputGain })
        smoother->setCurrentAndTargetValue (smoother->getTargetValue());

    for (auto* smoother : { &bassDb, &midDb, &trebleDb })
        smoother->setCurrentAndTargetValue (smoother->getTargetValue());

    updateToneFilters();

    for (auto* filter : { &inputHighPass, &preEmphasis, &bassShelf, &midPeak, &trebleShelf, &postLowPass })
        filter->reset();

    for (auto& filter : interStageHighPass)
        filter.reset();

    for (auto& filter : interStageLowPass)
        filter.reset();

    for (auto& stage : previousStageInput)
        stage.fill (0.0f);

    if (oversampler != nullptr)
        oversampler->reset();
}

void VoicedAmpModel::setControls (const AmpControls& controls) noexcept
{
    const auto gainDb = juce::jmap (juce::jlimit (0.0f, 10.0f, controls.gain), 0.0f, 10.0f,
                                    voicing.preGainMinDb, voicing.preGainMaxDb);
    preGain.setTargetValue (dbToGain (gainDb));
    outputGain.setTargetValue (dbToGain (knobToDb (controls.master, masterRangeDb) + voicing.outputTrimDb));

    bassDb.setTargetValue   (knobToDb (controls.bass,   toneRangeDb));
    midDb.setTargetValue    (knobToDb (controls.mid,    toneRangeDb));
    trebleDb.setTargetValue (knobToDb (controls.treble, toneRangeDb));
}

void VoicedAmpModel::updateToneFilters() noexcept
{
    bassShelf.setCoefficients   (BiquadCoefficients::lowShelf  (sampleRate, bassShelfHz,   toneQ, bassDb.getCurrentValue()));
    midPeak.setCoefficients     (BiquadCoefficients::peak      (sampleRate, voicing.midHz, toneQ, midDb.getCurrentValue()));
    trebleShelf.setCoefficients (BiquadCoefficients::highShelf (sampleRate, trebleShelfHz, toneQ, trebleDb.getCurrentValue()));
}

//==============================================================================
void VoicedAmpModel::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
{
    const auto& block = context.getOutputBlock();
    jassert (oversampler != nullptr && block.getNumChannels() <= Biquad::maxChannels);

    // Kucuk parcalar halinde isle: ton knob'u cevrilirken filtre katsayilari
    // her 32 ornekte bir guncellenir, boylece degisim yumusak olur.
    for (size_t offset = 0; offset < block.getNumSamples(); offset += (size_t) controlBlockSize)
    {
        const auto length = juce::jmin ((size_t) controlBlockSize, block.getNumSamples() - offset);
        processControlBlock (block.getSubBlock (offset, length));
    }
}

void VoicedAmpModel::processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto numSamples = (int) block.getNumSamples();

    if (bassDb.isSmoothing() || midDb.isSmoothing() || trebleDb.isSmoothing())
    {
        bassDb.skip (numSamples);
        midDb.skip (numSamples);
        trebleDb.skip (numSamples);
        updateToneFilters();
    }

    // --- Distortion oncesi (normal sample rate) ---
    inputHighPass.process (block);
    preEmphasis.process (block);
    applySmoothedGain (preGain, block, rampScratch);

    // --- Nonlineer kisim (4x sample rate) ---
    auto upsampled = oversampler->processSamplesUp (block);

    for (size_t channel = 0; channel < upsampled.getNumChannels(); ++channel)
    {
        auto* data = upsampled.getChannelPointer (channel);

        for (size_t i = 0; i < upsampled.getNumSamples(); ++i)
        {
            auto x = data[i];

            for (int stage = 0; stage < voicing.numStages; ++stage)
            {
                if (stage > 0)
                    x *= interStageGain;

                x = clipper.process (x, previousStageInput[(size_t) stage][channel]);
                x = interStageHighPass[(size_t) stage].processSample (channel, x);

                if (stage < voicing.numStages - 1 && voicing.interStageLowPassHz > 0.0f)
                    x = interStageLowPass[(size_t) stage].processSample (channel, x);
            }

            data[i] = x;
        }
    }

    auto output = block;
    oversampler->processSamplesDown (output);

    // --- Distortion sonrasi (normal sample rate) ---
    bassShelf.process (block);
    midPeak.process (block);
    trebleShelf.process (block);
    postLowPass.process (block);
    applySmoothedGain (outputGain, block, rampScratch);
}

void VoicedAmpModel::applySmoothedGain (GainSmoother& gain, const juce::dsp::AudioBlock<float>& block,
                                        std::array<float, controlBlockSize>& ramp) noexcept
{
    const auto numSamples = block.getNumSamples();

    if (! gain.isSmoothing())
    {
        block.multiplyBy (gain.getCurrentValue());
        return;
    }

    // Tum kanallar ayni egriyi kullanmali: once ramp'i hesapla.
    for (size_t i = 0; i < numSamples; ++i)
        ramp[i] = gain.getNextValue();

    for (size_t channel = 0; channel < block.getNumChannels(); ++channel)
        juce::FloatVectorOperations::multiply (block.getChannelPointer (channel), ramp.data(), (int) numSamples);
}
