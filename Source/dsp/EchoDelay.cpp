#include "dsp/EchoDelay.h"

namespace
{
    constexpr double glideTimeConstantSeconds = 0.1;
    // Okuma noktasinin ornek basina en fazla kaymasi. 0.5: yanki en fazla
    // 1 oktav pes / ~7 yarim ses tiz duyulur; >1 olsa tersten calardi.
    constexpr double maxGlidePerSample = 0.5;
    constexpr double gainSmoothingSeconds = 0.05;
    constexpr float silenceThreshold = 1.0e-6f;   // ~-120 dB
    constexpr double idleAfterSeconds = 0.1;
}

void EchoDelay::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;

    buffer.prepare (2, (int) std::ceil (maxTimeMs * 0.001 * sampleRate) + 8);

    glideCoefficient = (1.0 - std::exp (-1.0 / (glideTimeConstantSeconds * sampleRate)));
    for (auto* smoother : { &feedback, &mix, &inputGain, &wetGain })
        smoother->reset (sampleRate, gainSmoothingSeconds);
    for (auto* smoother : { &lowCutHz, &highCutHz })
        smoother->reset (sampleRate, gainSmoothingSeconds);

    setSettings (settings);
    reset();
}

void EchoDelay::reset() noexcept
{
    buffer.clear();

    currentDelaySamples = targetDelaySamples;
    for (auto* smoother : { &feedback, &mix, &inputGain, &wetGain })
        smoother->setCurrentAndTargetValue (smoother->getTargetValue());
    for (auto* smoother : { &lowCutHz, &highCutHz })
        smoother->setCurrentAndTargetValue (smoother->getTargetValue());

    updateFilters();
    lowCut.reset();
    highCut.reset();

    idle = ! enabled;
    silentSamples = 0;
}

void EchoDelay::setSettings (const Settings& newSettings) noexcept
{
    settings = newSettings;

    const auto ms = juce::jlimit (1.0f, maxTimeMs, settings.timeMs);
    targetDelaySamples = ms * 0.001 * sampleRate;
    feedback.setTargetValue (juce::jlimit (0.0f, maxFeedback, settings.feedback));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, settings.mix));
    lowCutHz.setTargetValue (settings.lowCutHz);
    highCutHz.setTargetValue (settings.highCutHz);

    updateGainTargets();
}

void EchoDelay::setEnabled (bool shouldBeEnabled) noexcept
{
    enabled = shouldBeEnabled;
    updateGainTargets();
}

void EchoDelay::updateGainTargets() noexcept
{
    // Kapaliyken giris hep kesilir; yankilar trails aciksa calmaya devam eder.
    inputGain.setTargetValue (enabled ? 1.0f : 0.0f);
    wetGain.setTargetValue (enabled || settings.trails ? 1.0f : 0.0f);
}

float EchoDelay::nextDelaySamples() noexcept
{
    const auto difference = targetDelaySamples - currentDelaySamples;

    if (std::abs (difference) < 1.0e-3)
        currentDelaySamples = targetDelaySamples;
    else
        currentDelaySamples += juce::jlimit (-maxGlidePerSample, maxGlidePerSample, difference * glideCoefficient);

    return (float) currentDelaySamples;
}

void EchoDelay::updateFilters() noexcept
{
    lowCut.setCoefficients  (BiquadCoefficients::highPass (sampleRate, lowCutHz.getCurrentValue(),  0.707));
    highCut.setCoefficients (BiquadCoefficients::lowPass  (sampleRate, highCutHz.getCurrentValue(), 0.707));
}

//==============================================================================
void EchoDelay::process (const juce::dsp::AudioBlock<float>& block) noexcept
{
    if (idle)
    {
        if (! enabled)
            return; // kuyruk bitti, kapali: dry oldugu gibi gecer, CPU harcanmaz
        idle = false;
    }

    for (size_t offset = 0; offset < block.getNumSamples(); offset += (size_t) controlBlockSize)
    {
        const auto length = juce::jmin ((size_t) controlBlockSize, block.getNumSamples() - offset);
        processControlBlock (block.getSubBlock (offset, length));
    }
}

void EchoDelay::processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto numSamples = (int) block.getNumSamples();

    if (lowCutHz.isSmoothing() || highCutHz.isSmoothing())
    {
        lowCutHz.skip (numSamples);
        highCutHz.skip (numSamples);
        updateFilters();
    }

    const auto stereo = block.getNumChannels() > 1;
    auto* left  = block.getChannelPointer (0);
    auto* right = stereo ? block.getChannelPointer (1) : nullptr;
    const auto pingPong = settings.pingPong && stereo;

    float wetPeak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const auto d  = nextDelaySamples();
        const auto fb = feedback.getNextValue();
        const auto m  = mix.getNextValue();
        const auto in = inputGain.getNextValue();
        const auto wg = wetGain.getNextValue();

        // Yanki: gecikmis sinyal + ton filtresi
        const auto echoL = highCut.processSample (0, lowCut.processSample (0, buffer.read (0, d)));
        const auto echoR = stereo ? highCut.processSample (1, lowCut.processSample (1, buffer.read (1, d))) : 0.0f;

        const auto dryL = left[i];
        const auto dryR = stereo ? right[i] : 0.0f;

        if (pingPong)
        {
            // Giris sadece sola girer; sol hattin ciktisi saga, saginki sola beslenir.
            buffer.write (0, in * 0.5f * (dryL + dryR) + std::tanh (fb * echoR));
            buffer.write (1, std::tanh (fb * echoL));
        }
        else
        {
            buffer.write (0, in * dryL + std::tanh (fb * echoL));
            if (stereo)
                buffer.write (1, in * dryR + std::tanh (fb * echoR));
        }

        buffer.advance();

        left[i] = dryL + m * wg * echoL;
        if (stereo)
            right[i] = dryR + m * wg * echoR;

        wetPeak = juce::jmax (wetPeak, wg * std::abs (echoL), wg * std::abs (echoR));
    }

    // Kapali ve kuyruk sondu mu? Bir sure sessizse idle'a gec.
    if (! enabled && ! inputGain.isSmoothing() && wetPeak < silenceThreshold)
    {
        silentSamples += numSamples;

        if (silentSamples > (int) (idleAfterSeconds * sampleRate))
        {
            // Tamponda duyulmayacak kadar kucuk artiklar kalabilir; tekrar
            // acildiginda eski yankilar geri gelmesin diye temizle (tek seferlik).
            buffer.clear();
            lowCut.reset();
            highCut.reset();
            idle = true;
            silentSamples = 0;
        }
    }
    else
    {
        silentSamples = 0;
    }
}
