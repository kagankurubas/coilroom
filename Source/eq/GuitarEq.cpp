#include "eq/GuitarEq.h"

namespace
{
    constexpr double smoothingSeconds = 0.03;
    constexpr double cutQ   = 0.7071; // Butterworth: gecis bandinda tepe yok
    constexpr double shelfQ = 0.7071;
}

void GuitarEq::prepare (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    reset();
}

void GuitarEq::reset() noexcept
{
    current = target;
    applyCoefficients();
    for (auto& filter : filters)
        filter.reset();
}

void GuitarEq::setSettings (const Settings& settings) noexcept
{
    target = settings;
}

std::array<BiquadCoefficients, GuitarEq::numBands> GuitarEq::makeCoefficients (const Settings& s, double rate)
{
    return { BiquadCoefficients::highPass  (rate, s.lowCutHz, cutQ),
             BiquadCoefficients::lowShelf  (rate, s.lowFreqHz, shelfQ, s.lowGainDb),
             BiquadCoefficients::peak      (rate, s.midFreqHz, juce::jmax (0.1f, s.midQ), s.midGainDb),
             BiquadCoefficients::highShelf (rate, s.highFreqHz, shelfQ, s.highGainDb),
             BiquadCoefficients::lowPass   (rate, s.highCutHz, cutQ) };
}

void GuitarEq::applyCoefficients() noexcept
{
    const auto coefficients = makeCoefficients (current, sampleRate);
    for (size_t band = 0; band < filters.size(); ++band)
        filters[band].setCoefficients (coefficients[band]);
}

double GuitarEq::responseDb (const Settings& settings, double rate, double frequency)
{
    double gain = juce::Decibels::decibelsToGain ((double) settings.levelDb);
    for (const auto& c : makeCoefficients (settings, rate))
        gain *= c.magnitudeAt (rate, frequency);
    return juce::Decibels::gainToDecibels (gain, -120.0);
}

// Her ayari hedefe dogru bir adim yaklastirir; bir sey degistiyse true.
bool GuitarEq::advanceSmoothing (int numSamples) noexcept
{
    if (current == target)
        return false;

    const auto amount = (float) (1.0 - std::exp (-numSamples / (smoothingSeconds * sampleRate)));

    auto linear = [&] (float& value, float goal, float snap)
    {
        value += amount * (goal - value);
        if (std::abs (goal - value) < snap)
            value = goal;
    };

    // Frekanslar oransal yaklasir: 100 -> 200 Hz ile 1 -> 2 kHz ayni surer.
    auto ratio = [&] (float& value, float goal)
    {
        value *= std::pow (goal / value, amount);
        if (std::abs (goal / value - 1.0f) < 1.0e-3f)
            value = goal;
    };

    ratio (current.lowCutHz, target.lowCutHz);
    ratio (current.lowFreqHz, target.lowFreqHz);
    ratio (current.midFreqHz, target.midFreqHz);
    ratio (current.highFreqHz, target.highFreqHz);
    ratio (current.highCutHz, target.highCutHz);
    ratio (current.midQ, target.midQ);
    linear (current.lowGainDb, target.lowGainDb, 0.01f);
    linear (current.midGainDb, target.midGainDb, 0.01f);
    linear (current.highGainDb, target.highGainDb, 0.01f);
    linear (current.levelDb, target.levelDb, 0.01f);
    return true;
}

void GuitarEq::process (const juce::dsp::AudioBlock<float>& block) noexcept
{
    for (size_t offset = 0; offset < block.getNumSamples(); offset += (size_t) controlBlockSize)
    {
        const auto length = juce::jmin ((size_t) controlBlockSize, block.getNumSamples() - offset);
        processControlBlock (block.getSubBlock (offset, length));
    }
}

void GuitarEq::processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto previousLevel = juce::Decibels::decibelsToGain (current.levelDb);

    if (advanceSmoothing ((int) block.getNumSamples()))
        applyCoefficients();

    for (auto& filter : filters)
        filter.process (block);

    // Level: blok icinde dogrusal rampa (adim yok).
    const auto level = juce::Decibels::decibelsToGain (current.levelDb);
    const auto numSamples = block.getNumSamples();
    for (size_t channel = 0; channel < block.getNumChannels(); ++channel)
    {
        auto* data = block.getChannelPointer (channel);
        for (size_t i = 0; i < numSamples; ++i)
            data[i] *= previousLevel + (level - previousLevel) * (float) (i + 1) / (float) numSamples;
    }
}
