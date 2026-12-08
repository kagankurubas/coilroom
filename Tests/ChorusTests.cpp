// ChorusEffect ve Mod blogundaki Chorus tipi.
//
// Gecikme olcumu: girise dusuk frekansli (50 Hz, periyot 20 ms) sinus verilir,
// Mix %100 iken cikis = girisin gecikmeli kopyasi. 20 ms'lik pencerelerde
// giris ile cikis arasindaki faz farkindan gecikme bulunur (4..10 ms periyottan
// kisa: belirsizlik yok). Boylece LFO'nun cizdigi gecikme egrisi olculur.

#include <juce_core/juce_core.h>

#include <algorithm>
#include <complex>
#include <functional>
#include <iostream>

#include "blocks/ModulationBlock.h"
#include "mod/ChorusEffect.h"

namespace
{
    constexpr int chorusBlockSize = 64;

    struct ChorusRun
    {
        juce::AudioBuffer<float> output;
        std::vector<float> input;
    };

    template <typename Input>
    ChorusRun runChorus (ChorusEffect& chorus, double rate, int numSamples, Input&& input,
                         std::function<void (int sample)> beforeBlock = {})
    {
        ChorusRun run { juce::AudioBuffer<float> (2, numSamples), std::vector<float> ((size_t) numSamples) };

        for (int start = 0; start < numSamples; start += chorusBlockSize)
        {
            if (beforeBlock)
                beforeBlock (start);

            const auto length = juce::jmin (chorusBlockSize, numSamples - start);
            for (int i = 0; i < length; ++i)
            {
                const auto x = input (start + i);
                run.input[(size_t) (start + i)] = x;
                run.output.setSample (0, start + i, x);
                run.output.setSample (1, start + i, x);
            }

            chorus.process (juce::dsp::AudioBlock<float> (run.output).getSubBlock ((size_t) start, (size_t) length));
        }

        juce::ignoreUnused (rate);
        return run;
    }

    ChorusEffect makeChorus (double rate, float depth, float rateHz, float mix)
    {
        ChorusEffect chorus;
        ModulationControls controls;
        controls.depth = depth;
        controls.rateHz = rateHz;
        controls.mix = mix;
        chorus.setControls (controls);
        chorus.prepare (rate);
        return chorus;
    }

    // [from, from + window) penceresinde, 'hz' frekansli sinyalin girise gore
    // gecikmesi (ms), 0..periyot araliginda.
    double delayMs (const std::vector<float>& input, const float* output, int from, int window, double hz, double rate)
    {
        std::complex<double> in, out;
        for (int i = from; i < from + window; ++i)
        {
            const auto reference = std::polar (1.0, -juce::MathConstants<double>::twoPi * hz * i / rate);
            in  += (double) input[(size_t) i] * reference;
            out += (double) output[i] * reference;
        }

        auto phase = std::arg (in) - std::arg (out); // gecikme -> faz geride
        while (phase < 0.0)
            phase += juce::MathConstants<double>::twoPi;
        return 1000.0 * phase / (juce::MathConstants<double>::twoPi * hz);
    }

    std::vector<double> delayTrack (const ChorusRun& run, int channel, double hz, double rate, int skip)
    {
        const auto window = (int) std::round (rate / hz); // tam bir periyot
        std::vector<double> track;
        for (int from = skip; from + window <= run.output.getNumSamples(); from += window)
            track.push_back (delayMs (run.input, run.output.getReadPointer (channel), from, window, hz, rate));
        return track;
    }

    double rmsOf (const float* data, int from, int to)
    {
        double sum = 0.0;
        for (int i = from; i < to; ++i)
            sum += (double) data[i] * data[i];
        return std::sqrt (sum / juce::jmax (1, to - from));
    }

    void chorusReport (const juce::String& line) { std::cout << "       " << line << "\n"; }
}

class ChorusEffectTests final : public juce::UnitTest
{
public:
    ChorusEffectTests() : juce::UnitTest ("ChorusEffect", "Modulation") {}

    void runTest() override
    {
        constexpr double sineHz = 50.0;
        auto sine = [] (double rate)
        {
            return [rate] (int i) { return 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * sineHz * i / rate); };
        };

        beginTest ("Mix %0: cikis birebir giris (dry), iki kanal");
        {
            auto chorus = makeChorus (48000.0, 1.0f, 2.0f, 0.0f);
            const auto run = runChorus (chorus, 48000.0, 24000, sine (48000.0));
            float worst = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < run.output.getNumSamples(); ++i)
                    worst = juce::jmax (worst, std::abs (run.output.getSample (ch, i) - run.input[(size_t) i]));
            expectLessThan (worst, 1.0e-6f);
        }

        beginTest ("Depth %0, Mix %100: sabit 7 ms gecikme (44.1 / 48 / 96 kHz)");
        {
            for (auto rate : { 44100.0, 48000.0, 96000.0 })
            {
                auto chorus = makeChorus (rate, 0.0f, 1.0f, 1.0f);
                const auto run = runChorus (chorus, rate, (int) (0.5 * rate), sine (rate));
                for (int ch = 0; ch < 2; ++ch)
                    for (auto d : delayTrack (run, ch, sineHz, rate, (int) (0.05 * rate)))
                        expectWithinAbsoluteError (d, ChorusEffect::baseDelayMs, 0.02, juce::String (rate));
            }
        }

        beginTest ("Depth %100: gecikme 4..10 ms arasinda gezer, sag kanal 90 derece kayik (48 / 96 kHz)");
        {
            for (auto rate : { 48000.0, 96000.0 })
            {
                auto chorus = makeChorus (rate, 1.0f, 1.0f, 1.0f);
                const auto run = runChorus (chorus, rate, (int) (2.5 * rate), sine (rate));
                const auto skip = (int) (0.5 * rate);
                const auto left = delayTrack (run, 0, sineHz, rate, skip);
                const auto right = delayTrack (run, 1, sineHz, rate, skip);

                const auto [minLeft, maxLeft] = std::minmax_element (left.begin(), left.end());
                chorusReport (juce::String (rate / 1000.0, 0) + " kHz: sol gecikme " + juce::String (*minLeft, 2) + " .. "
                              + juce::String (*maxLeft, 2) + " ms");
                expectWithinAbsoluteError (*minLeft, ChorusEffect::baseDelayMs - ChorusEffect::maxSweepMs, 0.15);
                expectWithinAbsoluteError (*maxLeft, ChorusEffect::baseDelayMs + ChorusEffect::maxSweepMs, 0.15);

                const auto [minRight, maxRight] = std::minmax_element (right.begin(), right.end());
                expectWithinAbsoluteError (*minRight, ChorusEffect::baseDelayMs - ChorusEffect::maxSweepMs, 0.15);
                expectWithinAbsoluteError (*maxRight, ChorusEffect::baseDelayMs + ChorusEffect::maxSweepMs, 0.15);

                // Sol en uctayken sag ortada (90 derece): ~7 ms.
                const auto atLeftMax = (size_t) std::distance (left.begin(), maxLeft);
                expectWithinAbsoluteError (right[atLeftMax], ChorusEffect::baseDelayMs, 0.4, "sag, solun tepesinde");
            }
        }

        beginTest ("Rate: gecikme egrisi 1/Rate periyotlu (2 Hz -> 0.5 sn)");
        {
            constexpr double rate = 48000.0;
            auto chorus = makeChorus (rate, 1.0f, 2.0f, 1.0f);
            const auto run = runChorus (chorus, rate, (int) (2.0 * rate), sine (rate));
            const auto track = delayTrack (run, 0, sineHz, rate, (int) (0.5 * rate)); // pencere 20 ms
            const size_t period = 25, half = 12;                                       // 0.5 sn / 20 ms

            double worstRepeat = 0.0, worstMirror = 0.0;
            for (size_t i = 0; i + period < track.size(); ++i)
            {
                worstRepeat = juce::jmax (worstRepeat, std::abs (track[i + period] - track[i]));
                // Yarim periyotta 7 ms etrafinda ayna: d(t) + d(t + T/2) = 14 ms
                // (12 pencere = 0.24 sn, T/2 = 0.25 sn: 0.01 sn kayma payi).
                worstMirror = juce::jmax (worstMirror, std::abs (track[i] + track[i + half] - 2.0 * ChorusEffect::baseDelayMs));
            }
            expectLessThan (worstRepeat, 0.05, "periyot");
            expectLessThan (worstMirror, 0.5, "yarim periyot");
        }

        beginTest ("Seviye: gurultude Mix %0 / %50 / %100 cikisi dry'a gore +-1.5 dB (equal-power)");
        {
            constexpr double rate = 48000.0;
            for (auto mix : { 0.0f, 0.5f, 1.0f })
            {
                auto chorus = makeChorus (rate, 0.8f, 0.8f, mix);
                juce::Random random (7);
                const auto run = runChorus (chorus, rate, (int) rate, [&random] (int) { return 0.2f * (random.nextFloat() * 2.0f - 1.0f); });
                const auto from = (int) (0.1 * rate), to = run.output.getNumSamples();
                const auto dry = rmsOf (run.input.data(), from, to);
                for (int ch = 0; ch < 2; ++ch)
                {
                    const auto db = juce::Decibels::gainToDecibels (rmsOf (run.output.getReadPointer (ch), from, to) / dry);
                    expectWithinAbsoluteError (db, 0.0, 1.5, "mix " + juce::String (mix) + " ch " + juce::String (ch));
                }
            }
        }

        beginTest ("Mix ve Depth calisirken degisince sicrama (tik) yok");
        {
            constexpr double rate = 48000.0;
            auto chorus = makeChorus (rate, 0.0f, 1.0f, 0.0f);
            auto tone = [] (int i) { return 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 200.0 * i / rate); };
            const auto run = runChorus (chorus, rate, (int) rate, tone, [&chorus] (int start)
            {
                if (start == 24000)
                {
                    ModulationControls controls;
                    controls.depth = 1.0f;
                    controls.rateHz = 3.0f;
                    controls.mix = 1.0f;
                    chorus.setControls (controls);
                }
            });

            // 200 Hz, 0.5 genlik: ornekler arasi en fazla ~0.013 degisim.
            float worstStep = 0.0f;
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 1; i < run.output.getNumSamples(); ++i)
                    worstStep = juce::jmax (worstStep, std::abs (run.output.getSample (ch, i) - run.output.getSample (ch, i - 1)));
            expectLessThan (worstStep, 0.03f);
        }

        beginTest ("reset(): tampon temizlenir, sessizlik girince sessizlik cikar");
        {
            constexpr double rate = 48000.0;
            auto chorus = makeChorus (rate, 1.0f, 1.0f, 0.5f);
            runChorus (chorus, rate, 4800, sine (rate));
            chorus.reset();
            const auto run = runChorus (chorus, rate, 4800, [] (int) { return 0.0f; });
            expectEquals (run.output.getMagnitude (0, run.output.getNumSamples()), 0.0f);
        }
    }
};

class ChorusBlockTests final : public juce::UnitTest
{
public:
    ChorusBlockTests() : juce::UnitTest ("ModulationBlock: Chorus", "Modulation") {}

    void runTest() override
    {
        beginTest ("Tip listesi: Rotary (0), Chorus (1); kayitli state'ler icin sira sabit");
        {
            const auto effects = createModulationEffects();
            expectEquals ((int) effects.size(), 2);
            expectEquals (effects[0].name, juce::String ("Rotary"));
            expectEquals (effects[1].name, juce::String ("Chorus"));
        }

        beginTest ("Kullanilmayan knob'lar: Rotary'de Rate/Mix, Chorus'ta Speed");
        {
            std::atomic<float> type { 0.0f };
            ModulationBlock block;
            block.bindParameters ({ &type });

            expect (block.isParameterRelevant ("mod_type"));
            expect (block.isParameterRelevant ("mod_speed"));
            expect (block.isParameterRelevant ("mod_depth"));
            expect (! block.isParameterRelevant ("mod_rate"));
            expect (! block.isParameterRelevant ("mod_mix"));

            type = 1.0f;
            expect (block.isParameterRelevant ("mod_type"));
            expect (! block.isParameterRelevant ("mod_speed"));
            expect (block.isParameterRelevant ("mod_depth"));
            expect (block.isParameterRelevant ("mod_rate"));
            expect (block.isParameterRelevant ("mod_mix"));
            expect (block.isParameterRelevant ("amp_gain"), "baska blogun ID'si");
        }

        beginTest ("Type = Chorus: blok chorus'a gecer, Mix %0'da cikis dry");
        {
            constexpr double rate = 48000.0;
            std::atomic<float> type { 1.0f }, speed { 0.0f }, depth { 100.0f }, rateHz { 1.0f }, mix { 0.0f };
            ModulationBlock block;
            block.bindParameters ({ &type, &speed, &depth, &rateHz, &mix });
            block.prepare ({ rate, (juce::uint32) chorusBlockSize, 2 });
            expect (dynamic_cast<ChorusEffect*> (&block.getActiveEffect()) != nullptr);

            juce::AudioBuffer<float> buffer (2, chorusBlockSize);
            float worst = 0.0f;
            for (int start = 0; start < (int) rate; start += chorusBlockSize)
            {
                for (int i = 0; i < chorusBlockSize; ++i)
                {
                    const auto x = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * (start + i) / rate);
                    buffer.setSample (0, i, x);
                    buffer.setSample (1, i, x);
                }
                juce::dsp::AudioBlock<float> audio (buffer);
                block.process (juce::dsp::ProcessContextReplacing<float> (audio));

                for (int i = 0; i < chorusBlockSize && start > (int) (0.1 * rate); ++i)
                {
                    const auto x = 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 440.0 * (start + i) / rate);
                    worst = juce::jmax (worst, std::abs (buffer.getSample (0, i) - x));
                }
            }
            expectLessThan (worst, 1.0e-5f);
        }
    }
};

static ChorusEffectTests chorusEffectTests;
static ChorusBlockTests chorusBlockTests;
