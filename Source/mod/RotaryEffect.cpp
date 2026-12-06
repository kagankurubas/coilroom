#include "mod/RotaryEffect.h"

namespace
{
    constexpr double smoothingSeconds = 0.05;

    double timeConstantCoefficient (double seconds, double sampleRate)
    {
        return 1.0 - std::exp (-1.0 / (seconds * sampleRate));
    }
}

void RotaryEffect::Rotor::prepare (const RotorSpec& newSpec, double sampleRate, int bufferSamples)
{
    spec = newSpec;
    buffer.prepare (1, bufferSamples);
    accelerationCoefficient = timeConstantCoefficient (spec.accelerationSeconds, sampleRate);
    decelerationCoefficient = timeConstantCoefficient (spec.decelerationSeconds, sampleRate);
    dopplerSamples = (float) (spec.dopplerMs * 0.001 * sampleRate);
}

void RotaryEffect::Rotor::updateSpeed (double targetHz) noexcept
{
    const auto coefficient = targetHz > speedHz ? accelerationCoefficient : decelerationCoefficient;
    speedHz += (targetHz - speedHz) * coefficient;
}

//==============================================================================
void RotaryEffect::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;

    // Gecikme hep pozitif kalmali: base = en buyuk Doppler salinimi + Hermite payi.
    const auto maxDopplerSamples = (float) (juce::jmax (hornSpec.dopplerMs, drumSpec.dopplerMs) * 0.001 * sampleRate);
    baseDelaySamples = maxDopplerSamples + DelayBuffer::minDelaySamples + 1.0f;
    const auto bufferSamples = (int) std::ceil (baseDelaySamples + maxDopplerSamples) + 4;

    horn.prepare (hornSpec, sampleRate, bufferSamples);
    drum.prepare (drumSpec, sampleRate, bufferSamples);

    lowPass1.setCoefficients  (BiquadCoefficients::lowPass  (sampleRate, crossoverHz, 0.707));
    lowPass2.setCoefficients  (BiquadCoefficients::lowPass  (sampleRate, crossoverHz, 0.707));
    highPass1.setCoefficients (BiquadCoefficients::highPass (sampleRate, crossoverHz, 0.707));
    highPass2.setCoefficients (BiquadCoefficients::highPass (sampleRate, crossoverHz, 0.707));

    depth.reset (sampleRate, smoothingSeconds);

    setControls (controls);
    reset();
}

void RotaryEffect::reset() noexcept
{
    for (auto* filter : { &lowPass1, &lowPass2, &highPass1, &highPass2 })
        filter->reset();

    // Rotorlar mevcut hiz ayarinda baslar (acilista ivmelenme duyulmaz).
    for (auto* rotor : { &horn, &drum })
    {
        rotor->buffer.clear();
        rotor->speedHz = controls.fast ? rotor->spec.fastHz : rotor->spec.slowHz;
    }

    // Iki rotor farkli acida baslar; ayni acida baslasalar ilk turlar ust uste biner.
    horn.phase = 0.0;
    drum.phase = 0.37;

    depth.setCurrentAndTargetValue (depth.getTargetValue());
}

void RotaryEffect::setControls (const ModulationControls& newControls) noexcept
{
    controls = newControls;
    depth.setTargetValue (juce::jlimit (0.0f, 1.0f, controls.depth));
}

//==============================================================================
void RotaryEffect::process (const juce::dsp::AudioBlock<float>& block) noexcept
{
    for (size_t offset = 0; offset < block.getNumSamples(); offset += (size_t) controlBlockSize)
    {
        const auto length = juce::jmin ((size_t) controlBlockSize, block.getNumSamples() - offset);
        processControlBlock (block.getSubBlock (offset, length));
    }
}

void RotaryEffect::processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto stereo = block.getNumChannels() > 1;
    auto* left  = block.getChannelPointer (0);
    auto* right = stereo ? block.getChannelPointer (1) : nullptr;

    const auto hornTarget = controls.fast ? hornSpec.fastHz : hornSpec.slowHz;
    const auto drumTarget = controls.fast ? drumSpec.fastHz : drumSpec.slowHz;

    for (size_t i = 0; i < block.getNumSamples(); ++i)
    {
        const auto dryL = left[i];
        const auto dryR = stereo ? right[i] : dryL;
        const auto input = 0.5f * (dryL + dryR);

        const auto d = depth.getNextValue();

        float wetL = 0.0f, wetR = 0.0f;

        // Rotorun iki mikrofona katkisi. Sag mikrofon 180 derece karsida:
        // cos(theta + pi) = -cos(theta), iki kanal tek cos ile hesaplanir.
        auto addRotor = [&] (Rotor& rotor)
        {
            const auto c = (float) std::cos (juce::MathConstants<double>::twoPi * rotor.phase);
            const auto doppler = d * rotor.dopplerSamples;

            const auto am = d * (float) rotor.spec.amDepth;
            const auto normalise = 1.0f / (1.0f - 0.5f * am); // AM ortalamasi = 1

            const auto gainL = (1.0f - 0.5f * am * (1.0f - c)) * normalise;
            const auto gainR = (1.0f - 0.5f * am * (1.0f + c)) * normalise;

            wetL += gainL * rotor.buffer.read (0, baseDelaySamples - doppler * c);
            wetR += gainR * rotor.buffer.read (0, baseDelaySamples + doppler * c);
        };

        addRotor (horn);
        addRotor (drum);

        // Crossover: yeni ornek rotor hatlarina (okumadan SONRA yazilir).
        drum.buffer.write (0, lowPass2.processSample (0, lowPass1.processSample (0, input)));
        horn.buffer.write (0, highPass2.processSample (0, highPass1.processSample (0, input)));

        for (auto* rotor : { &horn, &drum })
        {
            rotor->buffer.advance();
            rotor->updateSpeed (rotor == &horn ? hornTarget : drumTarget);
            rotor->phase += rotor->speedHz / sampleRate;
            rotor->phase -= std::floor (rotor->phase);
        }

        left[i] = wetL;
        if (stereo)
            right[i] = wetR;
    }
}
