#include "reverb/FdnReverb.h"

namespace
{
    // Salon (size = 1) icin hat uzunluklari, ms. Oranlari ortak bolen icermesin
    // diye duzensiz secildi (ornek sayisina cevrilince de cakismazlar).
    constexpr std::array<double, FdnReverb::numLines> lineMs { 31.3, 37.9, 43.1, 49.7, 56.3, 63.1, 71.9, 79.3 };
    constexpr std::array<double, FdnReverb::numDiffusers> diffuserMs { 4.77, 3.59, 12.73, 9.30 };

    // Erken yansimalar (earlySpacing = 1 icin ms) ve kazanclari.
    constexpr std::array<double, FdnReverb::numEarlyTaps> earlyLeftMs  { 4.3, 9.7, 14.9, 21.1, 27.7, 35.3 };
    constexpr std::array<double, FdnReverb::numEarlyTaps> earlyRightMs { 5.9, 11.2, 17.3, 23.6, 30.4, 38.9 };
    constexpr std::array<float, FdnReverb::numEarlyTaps> earlyGains    { 0.70f, -0.55f, 0.45f, -0.36f, 0.28f, -0.20f };

    // Giris ve cikis isaret vektorleri: L ve R birbirine dik (ortogonal)
    // karisimlar -> iki kanal ayni kuyrugu farkli "aci"dan duyar (genis stereo).
    constexpr std::array<float, FdnReverb::numLines> inputSigns { 1, -1, 1, -1, 1, -1, 1, -1 };
    constexpr std::array<float, FdnReverb::numLines> leftSigns  { 1, 1, -1, -1, 1, 1, -1, -1 };
    constexpr std::array<float, FdnReverb::numLines> rightSigns { 1, -1, -1, 1, 1, -1, -1, 1 };

    float msToSamples (double ms, double sampleRate) { return (float) (ms * 0.001 * sampleRate); }
}

FdnReverb::FdnReverb (const Voicing& voicingToUse)
    : voicing (voicingToUse)
{
}

void FdnReverb::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    modulationSamples = msToSamples (voicing.modulationMs, sampleRate);

    for (int i = 0; i < numDiffusers; ++i)
    {
        diffuserSamples[(size_t) i] = msToSamples (diffuserMs[(size_t) i] * voicing.size, sampleRate);
        diffusers[(size_t) i].prepare ((int) diffuserSamples[(size_t) i] + 4);
    }

    for (int i = 0; i < numLines; ++i)
    {
        lineSamples[(size_t) i] = msToSamples (lineMs[(size_t) i] * voicing.size, sampleRate);
        lines[(size_t) i].prepare ((int) std::ceil (lineSamples[(size_t) i] + modulationSamples) + 4);

        // Her hat farkli hizda (0.11 .. 0.6 Hz) ve farkli fazda salinir.
        lfoIncrement[(size_t) i] = (0.11 + 0.07 * i) / sampleRate;
    }

    for (int k = 0; k < numEarlyTaps; ++k)
    {
        earlyLeftSamples[(size_t) k]  = msToSamples (earlyLeftMs[(size_t) k]  * voicing.earlySpacing, sampleRate);
        earlyRightSamples[(size_t) k] = msToSamples (earlyRightMs[(size_t) k] * voicing.earlySpacing, sampleRate);
    }
    earlyDelay.prepare ((int) std::ceil (earlyRightMs.back() * voicing.earlySpacing * 0.001 * sampleRate) + 4);

    // Cikis: N hattin toplami ~sqrt(N) buyur.
    outputGain = juce::Decibels::decibelsToGain (voicing.outputTrimDb) / std::sqrt ((float) numLines);

    setSettings (settings);
    reset();
}

void FdnReverb::reset() noexcept
{
    for (auto& diffuser : diffusers) diffuser.clear();
    for (auto& line : lines)         line.clear();
    for (auto& filter : damping)     filter.clear();
    earlyDelay.clear();
    earlyToneLeft.clear();
    earlyToneRight.clear();

    for (int i = 0; i < numLines; ++i)
        lfoPhase[(size_t) i] = i / (double) numLines;
}

void FdnReverb::setSettings (const ReverbSettings& newSettings) noexcept
{
    settings = newSettings;

    for (auto& filter : damping)
        filter.setCutoff (settings.toneHz, sampleRate);

    // Erken yansimalar dongude degil; tek bir LPF yeter (biraz daha parlak).
    earlyToneLeft.setCutoff (settings.toneHz * 1.5, sampleRate);
    earlyToneRight.setCutoff (settings.toneHz * 1.5, sampleRate);

    updateLineGains();
}

void FdnReverb::updateLineGains() noexcept
{
    const auto rt60 = juce::jmax (0.05, (double) settings.decaySeconds);

    for (int i = 0; i < numLines; ++i)
        lineGains[(size_t) i] = (float) std::pow (10.0, -3.0 * lineSamples[(size_t) i] / (sampleRate * rt60));
}

void FdnReverb::process (const float* input, float* wetLeft, float* wetRight, int numSamples) noexcept
{
    constexpr auto householder = 2.0f / (float) numLines;

    for (int n = 0; n < numSamples; ++n)
    {
        const auto dry = input[n];

        // Erken yansimalar (diffusion'siz: net, ayri yansimalar).
        float earlyL = 0.0f, earlyR = 0.0f;
        for (int k = 0; k < numEarlyTaps; ++k)
        {
            earlyL += earlyGains[(size_t) k] * earlyDelay.tap (earlyLeftSamples[(size_t) k]);
            earlyR += earlyGains[(size_t) k] * earlyDelay.tap (earlyRightSamples[(size_t) k]);
        }
        earlyDelay.buffer.write (0, dry);
        earlyDelay.buffer.advance();

        // Giris diffusion
        auto x = dry;
        for (int d = 0; d < numDiffusers; ++d)
            x = diffusers[(size_t) d].process (x, diffuserSamples[(size_t) d], voicing.diffusion);

        // Hatlari oku (modulasyonlu)
        std::array<float, numLines> outputs {}, damped {};
        float sum = 0.0f;

        for (int i = 0; i < numLines; ++i)
        {
            auto& phase = lfoPhase[(size_t) i];
            const auto modulation = modulationSamples * (float) std::sin (juce::MathConstants<double>::twoPi * phase);
            phase += lfoIncrement[(size_t) i];
            phase -= std::floor (phase);

            outputs[(size_t) i] = lines[(size_t) i].tap (lineSamples[(size_t) i] + modulation);
            damped[(size_t) i]  = damping[(size_t) i].process (outputs[(size_t) i]) * lineGains[(size_t) i];
            sum += damped[(size_t) i];
        }

        // Householder geri besleme + giris
        float tailL = 0.0f, tailR = 0.0f;
        for (int i = 0; i < numLines; ++i)
        {
            const auto feedback = damped[(size_t) i] - householder * sum;
            lines[(size_t) i].buffer.write (0, feedback + x * inputSigns[(size_t) i]);
            lines[(size_t) i].buffer.advance();

            tailL += leftSigns[(size_t) i]  * outputs[(size_t) i];
            tailR += rightSigns[(size_t) i] * outputs[(size_t) i];
        }

        wetLeft[n]  = outputGain * tailL + voicing.earlyLevel * earlyToneLeft.process (earlyL);
        wetRight[n] = outputGain * tailR + voicing.earlyLevel * earlyToneRight.process (earlyR);
    }
}
