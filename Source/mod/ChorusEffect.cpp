#include "mod/ChorusEffect.h"

namespace
{
    constexpr double smoothingSeconds = 0.05;
}

void ChorusEffect::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    baseDelaySamples = (float) (baseDelayMs * 0.001 * sampleRate);
    maxSweepSamples  = (float) (maxSweepMs * 0.001 * sampleRate);
    jassert (baseDelaySamples - maxSweepSamples >= DelayBuffer::minDelaySamples);

    buffer.prepare (1, (int) std::ceil (baseDelaySamples + maxSweepSamples) + 4);

    depth.reset (sampleRate, smoothingSeconds);
    mix.reset (sampleRate, smoothingSeconds);
    reset();
}

void ChorusEffect::reset() noexcept
{
    buffer.clear();
    phase = 0.0;
    depth.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, controls.depth));
    mix.setCurrentAndTargetValue (juce::jlimit (0.0f, 1.0f, controls.mix));
}

void ChorusEffect::setControls (const ModulationControls& newControls) noexcept
{
    controls = newControls;
    depth.setTargetValue (juce::jlimit (0.0f, 1.0f, controls.depth));
    mix.setTargetValue (juce::jlimit (0.0f, 1.0f, controls.mix));
}

void ChorusEffect::process (const juce::dsp::AudioBlock<float>& stereoBlock) noexcept
{
    jassert (stereoBlock.getNumChannels() >= 2);
    auto* left  = stereoBlock.getChannelPointer (0);
    auto* right = stereoBlock.getChannelPointer (1);

    const auto increment = juce::jlimit (0.01, 20.0, (double) controls.rateHz) / sampleRate;
    constexpr auto twoPi = juce::MathConstants<double>::twoPi;

    for (size_t i = 0; i < stereoBlock.getNumSamples(); ++i)
    {
        const auto input = 0.5f * (left[i] + right[i]);
        const auto sweep = maxSweepSamples * depth.getNextValue();

        const auto delayLeft  = baseDelaySamples + sweep * (float) std::sin (twoPi * phase);
        const auto delayRight = baseDelaySamples + sweep * (float) std::sin (twoPi * (phase + stereoPhaseOffset));

        const auto wetLeft  = buffer.read (0, delayLeft);
        const auto wetRight = buffer.read (0, delayRight);
        buffer.write (0, input);
        buffer.advance();

        const auto angle = mix.getNextValue() * juce::MathConstants<float>::halfPi;
        const auto dryGain = std::cos (angle), wetGain = std::sin (angle);

        left[i]  = dryGain * left[i]  + wetGain * wetLeft;
        right[i] = dryGain * right[i] + wetGain * wetRight;

        phase += increment;
        if (phase >= 1.0)
            phase -= 1.0;
    }
}
