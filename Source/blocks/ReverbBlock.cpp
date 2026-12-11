#include "blocks/ReverbBlock.h"

namespace
{
    constexpr double gainSmoothingSeconds = 0.05;
    constexpr double typeFadeSeconds = 0.03;
    constexpr double preDelaySmoothingSeconds = 0.2;
    constexpr float silenceThreshold = 1.0e-6f; // ~-120 dB
    constexpr double idleAfterSeconds = 0.2;

    float readOr (const std::atomic<float>* source, float fallback) noexcept
    {
        return source != nullptr ? source->load (std::memory_order_relaxed) : fallback;
    }

    juce::AudioParameterFloatAttributes withUnit (const juce::String& unit, int decimals)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel (unit)
            .withStringFromValueFunction ([unit, decimals] (float value, int)
            {
                return juce::String (value, decimals) + " " + unit;
            });
    }

    juce::NormalisableRange<float> skewed (float start, float end, float interval, float centre)
    {
        juce::NormalisableRange<float> range (start, end, interval);
        range.setSkewForCentre (centre);
        return range;
    }

    namespace Defaults
    {
        constexpr int type = 1; // Hall
        constexpr float decay = 2.5f, preDelayMs = 20.0f, toneHz = 6000.0f, lowCutHz = 150.0f, mixPercent = 25.0f;
        constexpr bool trails = true;
    }
}

ReverbBlock::ReverbBlock()
    : EffectBlock ("reverb", "Reverb"),
      algorithms (createReverbAlgorithms())
{
    jassert (! algorithms.empty());
}

//==============================================================================
void ReverbBlock::addParameters (juce::AudioProcessorParameterGroup& group)
{
    juce::StringArray typeNames;
    for (const auto& entry : algorithms)
        typeNames.add (entry.name);

    group.addChild (std::make_unique<juce::AudioParameterChoice> (makeParameterId ("type"), "Reverb Type",
                                                                  typeNames, Defaults::type));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("decay"), "Reverb Decay", skewed (0.2f, 20.0f, 0.01f, 2.5f), Defaults::decay, withUnit ("s", 2)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("predelay"), "Reverb Pre-Delay", skewed (0.0f, maxPreDelayMs, 0.5f, 40.0f),
        Defaults::preDelayMs, withUnit ("ms", 0)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("tone"), "Reverb Tone", skewed (1000.0f, 16000.0f, 10.0f, 5000.0f), Defaults::toneHz, withUnit ("Hz", 0)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("lowcut"), "Reverb Low Cut", skewed (20.0f, 600.0f, 1.0f, 150.0f), Defaults::lowCutHz, withUnit ("Hz", 0)));
    group.addChild (std::make_unique<juce::AudioParameterFloat> (
        makeParameterId ("mix"), "Reverb Mix", juce::NormalisableRange<float> (0.0f, 100.0f, 0.5f),
        Defaults::mixPercent, withUnit ("%", 0)));
    group.addChild (std::make_unique<juce::AudioParameterBool> (makeParameterId ("trails"), "Reverb Trails", Defaults::trails));
}

void ReverbBlock::attachParameters (juce::AudioProcessorValueTreeState& state)
{
    auto get = [&] (const juce::String& suffix)
    {
        auto* value = state.getRawParameterValue (makeParameterId (suffix).getParamID());
        jassert (value != nullptr);
        return value;
    };

    bindParameters ({ get ("type"), get ("decay"), get ("predelay"), get ("tone"), get ("lowcut"), get ("mix"), get ("trails") });
}

ReverbBlock::Settings ReverbBlock::readSettings() const noexcept
{
    Settings s;
    s.type = juce::jlimit (0, getNumTypes() - 1, juce::roundToInt (readOr (parameterSources.type, (float) Defaults::type)));
    s.reverb.decaySeconds = readOr (parameterSources.decay, Defaults::decay);
    s.reverb.toneHz       = readOr (parameterSources.toneHz, Defaults::toneHz);
    s.preDelayMs = juce::jlimit (0.0f, maxPreDelayMs, readOr (parameterSources.preDelayMs, Defaults::preDelayMs));
    s.lowCutHz   = readOr (parameterSources.lowCutHz, Defaults::lowCutHz);
    s.mix        = juce::jlimit (0.0f, 1.0f, readOr (parameterSources.mixPercent, Defaults::mixPercent) * 0.01f);
    s.trails     = readOr (parameterSources.trails, Defaults::trails ? 1.0f : 0.0f) >= 0.5f;
    return s;
}

//==============================================================================
void ReverbBlock::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;

    for (auto& entry : algorithms)
        entry.algorithm->prepare (sampleRate);

    // Pre-delay: en fazla 250 ms (+ DelayBuffer'in minimum gecikmesi).
    preDelay.prepare ((int) std::ceil (maxPreDelayMs * 0.001 * sampleRate) + 8);

    for (auto* smoother : { &inputGain, &wetGain, &mix })
        smoother->reset (sampleRate, gainSmoothingSeconds);
    typeFade.reset (sampleRate, typeFadeSeconds);
    preDelaySamples.reset (sampleRate, preDelaySmoothingSeconds);

    // Low Cut katsayilari sample rate'e bagli: ayni frekans olsa da yeniden
    // hesaplansin (yoksa 96 -> 44.1 kHz gecisinde 150 Hz'lik kesim ~330 Hz'e kayar).
    currentLowCutHz = -1.0f;

    activeType = readSettings().type;
    reset();
}

void ReverbBlock::reset() noexcept
{
    const auto settings = readSettings();
    activeType = settings.type;
    applySettings (settings);

    inputGain.setCurrentAndTargetValue (enabled ? 1.0f : 0.0f);
    wetGain.setCurrentAndTargetValue (enabled || settings.trails ? 1.0f : 0.0f);
    mix.setCurrentAndTargetValue (settings.mix);
    typeFade.setCurrentAndTargetValue (1.0f);
    preDelaySamples.setCurrentAndTargetValue (preDelaySamples.getTargetValue());

    clearTail();
    idle = ! enabled;
}

void ReverbBlock::clearTail() noexcept
{
    for (auto& entry : algorithms)
        entry.algorithm->reset();
    preDelay.clear();
    lowCut.reset();
    silentSamples = 0;
}

void ReverbBlock::setEnabled (bool shouldBeEnabled) noexcept
{
    enabled = shouldBeEnabled;
    inputGain.setTargetValue (enabled ? 1.0f : 0.0f);
}

void ReverbBlock::applySettings (const Settings& settings) noexcept
{
    algorithms[(size_t) activeType].algorithm->setSettings (settings.reverb);

    mix.setTargetValue (settings.mix);
    wetGain.setTargetValue (enabled || settings.trails ? 1.0f : 0.0f);
    preDelaySamples.setTargetValue ((float) (settings.preDelayMs * 0.001 * sampleRate));

    if (! juce::approximatelyEqual (settings.lowCutHz, currentLowCutHz))
    {
        currentLowCutHz = settings.lowCutHz;
        lowCut.setCoefficients (BiquadCoefficients::highPass (sampleRate, currentLowCutHz, 0.707));
    }
}

//==============================================================================
void ReverbBlock::process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept
{
    if (idle)
    {
        if (! enabled)
            return; // kuyruk bitti, kapali: dry oldugu gibi gecer
        idle = false;
    }

    const auto& block = context.getOutputBlock();
    for (size_t offset = 0; offset < block.getNumSamples(); offset += (size_t) controlBlockSize)
    {
        const auto length = juce::jmin ((size_t) controlBlockSize, block.getNumSamples() - offset);
        processControlBlock (block.getSubBlock (offset, length));
    }
}

void ReverbBlock::processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept
{
    const auto settings = readSettings();
    const auto numSamples = (int) block.getNumSamples();

    // Tip degisimi: wet'i kis, sessizken degistir, temiz baslat, ac.
    if (settings.type != activeType)
    {
        typeFade.setTargetValue (0.0f);

        if (! typeFade.isSmoothing() && typeFade.getCurrentValue() <= 0.0f)
        {
            activeType = settings.type;
            clearTail();
            typeFade.setTargetValue (1.0f);
        }
    }
    else
    {
        typeFade.setTargetValue (1.0f);
    }

    applySettings (settings);

    const auto stereo = block.getNumChannels() > 1;
    auto* left  = block.getChannelPointer (0);
    auto* right = stereo ? block.getChannelPointer (1) : nullptr;

    // Giris: mono, trails icin kapilanmis, pre-delay'li.
    for (int i = 0; i < numSamples; ++i)
    {
        const auto mono = stereo ? 0.5f * (left[i] + right[i]) : left[i];
        monoScratch[(size_t) i] = preDelay.process (mono * inputGain.getNextValue(), preDelaySamples.getNextValue());
    }

    algorithms[(size_t) activeType].algorithm->process (monoScratch.data(), wetLeftScratch.data(),
                                                        wetRightScratch.data(), numSamples);

    float wetPeak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const auto gain = mix.getNextValue() * wetGain.getNextValue() * typeFade.getNextValue();
        const auto wetL = gain * lowCut.processSample (0, wetLeftScratch[(size_t) i]);
        const auto wetR = gain * lowCut.processSample (1, wetRightScratch[(size_t) i]);

        left[i] += stereo ? wetL : 0.5f * (wetL + wetR);
        if (stereo)
            right[i] += wetR;

        wetPeak = juce::jmax (wetPeak, std::abs (wetLeftScratch[(size_t) i]) * gain,
                              std::abs (wetRightScratch[(size_t) i]) * gain);
    }

    // Kapali ve kuyruk sondu mu?
    if (! enabled && ! inputGain.isSmoothing() && wetPeak < silenceThreshold)
    {
        silentSamples += numSamples;
        if (silentSamples > (int) (idleAfterSeconds * sampleRate))
        {
            clearTail(); // tekrar acilinca eski kuyruk artiklari duyulmasin
            idle = true;
        }
    }
    else
    {
        silentSamples = 0;
    }
}
