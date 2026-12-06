// RotaryEffect ve ModulationBlock testleri.

#include <juce_core/juce_core.h>

#include <juce_audio_processors/juce_audio_processors.h>

#include <iostream>

#include "blocks/ModulationBlock.h"
#include "chain/EffectChain.h"
#include "mod/RotaryEffect.h"

namespace
{
    constexpr double rate = 48000.0;
    constexpr int blockSize = 64;

    template <typename Processor, typename Input>
    juce::AudioBuffer<float> runStereo (Processor&& process, int numSamples, Input&& input)
    {
        juce::AudioBuffer<float> out (2, numSamples);

        for (int start = 0; start < numSamples; start += blockSize)
        {
            const auto length = juce::jmin (blockSize, numSamples - start);
            for (int i = 0; i < length; ++i)
            {
                const auto x = input (start + i);
                out.setSample (0, start + i, x);
                out.setSample (1, start + i, x);
            }

            process (juce::dsp::AudioBlock<float> (out).getSubBlock ((size_t) start, (size_t) length));
        }

        return out;
    }

    juce::AudioBuffer<float> runRotary (RotaryEffect& rotary, double seconds, double frequency, float amplitude = 0.5f)
    {
        return runStereo ([&] (const juce::dsp::AudioBlock<float>& block) { rotary.process (block); },
                          (int) (seconds * rate),
                          [=] (int i) { return amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate); });
    }

    RotaryEffect makeRotary (bool fast, float depth)
    {
        RotaryEffect rotary;
        rotary.setControls ({ fast, depth });
        rotary.prepare (rate);
        return rotary;
    }

    float rms (const juce::AudioBuffer<float>& buffer, int channel, int from, int to)
    {
        double sum = 0.0;
        for (int i = from; i < to; ++i)
            sum += (double) buffer.getSample (channel, i) * buffer.getSample (channel, i);
        return (float) std::sqrt (sum / juce::jmax (1, to - from));
    }

    float gainDb (float ratio) { return juce::Decibels::gainToDecibels (ratio, -200.0f); }

    // Kisa pencerelerdeki RMS'in en buyugu / en kucugu (dB): seviye dalgalanmasi.
    float envelopeSwingDb (const juce::AudioBuffer<float>& buffer, int channel, int from, int to, int window)
    {
        float lowest = 1.0e9f, highest = 0.0f;
        for (int start = from; start + window <= to; start += window)
        {
            const auto level = rms (buffer, channel, start, start + window);
            lowest  = juce::jmin (lowest, level);
            highest = juce::jmax (highest, level);
        }
        return gainDb (highest / lowest);
    }

    // Yukselen sifir gecisleri arasindaki periyotlarin (en buyuk - en kucuk) / ortalama.
    // Doppler perdeyi kaydirdikca periyot degisir.
    float periodSpread (const juce::AudioBuffer<float>& buffer, int channel, int from, int to)
    {
        juce::Array<double> crossings;
        for (int i = from + 1; i < to; ++i)
        {
            const auto a = buffer.getSample (channel, i - 1);
            const auto b = buffer.getSample (channel, i);
            if (a < 0.0f && b >= 0.0f)
                crossings.add ((i - 1) + (double) a / (double) (a - b));
        }

        double shortest = 1.0e9, longest = 0.0, total = 0.0;
        for (int k = 1; k < crossings.size(); ++k)
        {
            const auto period = crossings[k] - crossings[k - 1];
            shortest = juce::jmin (shortest, period);
            longest  = juce::jmax (longest, period);
            total += period;
        }
        const auto mean = total / juce::jmax (1, crossings.size() - 1);
        return (float) ((longest - shortest) / mean);
    }
}

class RotaryEffectTests final : public juce::UnitTest
{
public:
    RotaryEffectTests() : juce::UnitTest ("RotaryEffect", "Modulation") {}

    void runTest() override
    {
        const auto second = (int) rate;

        beginTest ("Hiz: horn hizli, drum yavas ivmelenir; Slow'a donunce yavaslar");
        {
            auto rotary = makeRotary (false, 0.8f);
            expectWithinAbsoluteError (rotary.getHornSpeedHz(), (float) RotaryEffect::hornSpec.slowHz, 1.0e-4f);

            rotary.setControls ({ true, 0.8f });
            runRotary (rotary, 2.0, 440.0);
            expectGreaterThan (rotary.getHornSpeedHz(), 6.3f); // ~0.6 sn zaman sabiti
            expectLessThan    (rotary.getDrumSpeedHz(), 4.5f);  // ~2.5 sn: hala hizlaniyor

            runRotary (rotary, 10.0, 440.0);
            expectWithinAbsoluteError (rotary.getDrumSpeedHz(), (float) RotaryEffect::drumSpec.fastHz, 0.05f);

            rotary.setControls ({ false, 0.8f });
            runRotary (rotary, 5.0, 440.0);
            expectLessThan (rotary.getHornSpeedHz(), 1.0f);
        }

        beginTest ("Depth 0: crossover duz, iki kanal ayni, seviye dalgalanmasi yok");
        {
            for (auto frequency : { 200.0, 800.0, 3000.0 })
            {
                auto rotary = makeRotary (true, 0.0f);
                const auto out = runRotary (rotary, 1.0, frequency);

                const auto ratioDb = gainDb (rms (out, 0, second / 2, second) / (0.5f / std::sqrt (2.0f)));
                expectWithinAbsoluteError (ratioDb, 0.0f, 0.1f, juce::String (frequency) + " Hz seviye");

                float difference = 0.0f;
                for (int i = 0; i < out.getNumSamples(); ++i)
                    difference = juce::jmax (difference, std::abs (out.getSample (0, i) - out.getSample (1, i)));
                expectLessThan (difference, 1.0e-6f);
            }
        }

        beginTest ("Depth 1, Fast: tizlerde belirgin seviye dalgalanmasi, kanallar farkli, ortalama seviye korunur");
        {
            auto rotary = makeRotary (true, 1.0f);
            const auto out = runRotary (rotary, 3.0, 3000.0);
            const auto from = second, to = 3 * second;

            const auto swing = envelopeSwingDb (out, 0, from, to, (int) (0.002 * rate));
            logMessage ("    3 kHz sol kanal seviye dalgalanmasi: " + juce::String (swing, 1) + " dB");
            expectGreaterThan (swing, 4.0f);

            const auto inputRms = 0.5f / std::sqrt (2.0f);
            expectWithinAbsoluteError (gainDb (rms (out, 0, from, to) / inputRms), 0.0f, 1.0f);
            expectWithinAbsoluteError (gainDb (rms (out, 1, from, to) / inputRms), 0.0f, 1.0f);

            double correlation = 0.0;
            for (int i = from; i < to; ++i)
                correlation += std::abs (out.getSample (0, i) - out.getSample (1, i));
            expectGreaterThan ((float) (correlation / (to - from)), 0.05f); // L != R: stereo hareket
        }

        beginTest ("Doppler: Depth ile perde kayar, Depth 0'da kaymaz");
        {
            auto still = makeRotary (true, 0.0f);
            auto moving = makeRotary (true, 1.0f);
            const auto outStill  = runRotary (still,  2.0, 3000.0);
            const auto outMoving = runRotary (moving, 2.0, 3000.0);

            const auto spreadStill  = periodSpread (outStill,  0, second, 2 * second);
            const auto spreadMoving = periodSpread (outMoving, 0, second, 2 * second);
            logMessage ("    periyot yayilimi: depth 0 = " + juce::String (spreadStill * 100.0f, 3)
                        + " %, depth 1 = " + juce::String (spreadMoving * 100.0f, 2) + " %");

            expectLessThan (spreadStill, 0.002f);
            expectGreaterThan (spreadMoving, 0.015f); // horn: ~ +/-1.5 %
        }

        beginTest ("Gurultu girisi: cikis sonlu ve sinirli");
        {
            auto rotary = makeRotary (true, 1.0f);
            juce::Random random (3);
            const auto out = runStereo ([&] (const juce::dsp::AudioBlock<float>& block) { rotary.process (block); },
                                        5 * second, [&] (int) { return random.nextFloat() * 2.0f - 1.0f; });

            auto finite = true;
            float peak = 0.0f;
            for (int channel = 0; channel < 2; ++channel)
                for (int i = 0; i < out.getNumSamples(); ++i)
                {
                    finite = finite && std::isfinite (out.getSample (channel, i));
                    peak = juce::jmax (peak, std::abs (out.getSample (channel, i)));
                }
            expect (finite);
            expectLessThan (peak, 4.0f);
        }
    }
};

class ModulationBlockTests final : public juce::UnitTest
{
public:
    ModulationBlockTests() : juce::UnitTest ("ModulationBlock", "Modulation") {}

    void runTest() override
    {
        beginTest ("Speed parametresi calisirken uygulanir, blok stereo uretir");
        {
            std::atomic<float> type { 0.0f }, speed { 0.0f }, depthPercent { 100.0f };

            ModulationBlock block;
            block.bindParameters ({ &type, &speed, &depthPercent });
            block.prepare ({ rate, (juce::uint32) blockSize, 2 });
            expect (block.producesStereo());

            auto process = [&] (const juce::dsp::AudioBlock<float>& audio)
            {
                auto copy = audio;
                block.process (juce::dsp::ProcessContextReplacing<float> (copy));
            };
            auto sine = [] (int i) { return 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 3000.0 * i / rate); };

            auto& rotary = dynamic_cast<RotaryEffect&> (block.getActiveEffect());
            runStereo (process, (int) rate, sine);
            expectLessThan (rotary.getHornSpeedHz(), 1.0f);

            speed = 1.0f;
            runStereo (process, 3 * (int) rate, sine);
            expectGreaterThan (rotary.getHornSpeedHz(), 6.5f);
        }
    }
};

namespace
{
    // APVTS icin en kucuk AudioProcessor: parametreler plugin'deki ile ayni
    // yoldan (EffectChain::addParametersTo + attachParameters) olusur.
    struct ParameterHost final : juce::AudioProcessor
    {
        explicit ParameterHost (EffectChain& chain)
            : state (*this, nullptr, "STATE", makeLayout (chain))
        {
            chain.attachParameters (state);
        }

        static juce::AudioProcessorValueTreeState::ParameterLayout makeLayout (EffectChain& chain)
        {
            juce::AudioProcessorValueTreeState::ParameterLayout layout;
            chain.addParametersTo (layout);
            return layout;
        }

        void set (const juce::String& id, float value)
        {
            auto* parameter = state.getParameter (id);
            jassert (parameter != nullptr);
            parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        }

        const juce::String getName() const override { return "host"; }
        void prepareToPlay (double, int) override {}
        void releaseResources() override {}
        void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
        double getTailLengthSeconds() const override { return 0.0; }
        bool acceptsMidi() const override { return false; }
        bool producesMidi() const override { return false; }
        juce::AudioProcessorEditor* createEditor() override { return nullptr; }
        bool hasEditor() const override { return false; }
        int getNumPrograms() override { return 1; }
        int getCurrentProgram() override { return 0; }
        void setCurrentProgram (int) override {}
        const juce::String getProgramName (int) override { return {}; }
        void changeProgramName (int, const juce::String&) override {}
        void getStateInformation (juce::MemoryBlock&) override {}
        void setStateInformation (const void*, int) override {}

        juce::AudioProcessorValueTreeState state;
    };

    struct Measurement
    {
        float swingDb, pitchSpreadPercent, stereoDifference, differenceFromDry;
    };

    // Zinciri (sadece Mod blogu) 3 sn calistirir, son 2 sn'yi olcer.
    Measurement measureChain (EffectChain& chain, double frequency)
    {
        chain.prepare (rate, blockSize);

        const auto total = 3 * (int) rate;
        juce::AudioBuffer<float> out (2, total);
        juce::AudioBuffer<float> buffer (2, blockSize);
        auto dry = [=] (int i) { return 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * i / rate); };

        for (int start = 0; start < total; start += blockSize)
        {
            buffer.clear();
            for (int i = 0; i < blockSize; ++i)
                buffer.setSample (0, i, dry (start + i)); // zincir girisi mono
            chain.process (buffer);
            for (int channel = 0; channel < 2; ++channel)
                out.copyFrom (channel, start, buffer, channel, 0, blockSize);
        }

        const auto from = (int) rate, to = total;
        double stereo = 0.0, fromDry = 0.0;
        for (int i = from; i < to; ++i)
        {
            stereo  += std::abs (out.getSample (0, i) - out.getSample (1, i));
            fromDry += std::abs (out.getSample (0, i) - dry (i));
        }

        return { envelopeSwingDb (out, 0, from, to, (int) (0.002 * rate)),
                 periodSpread (out, 0, from, to) * 100.0f,
                 (float) (stereo / (to - from)),
                 (float) (fromDry / (to - from)) };
    }
}

class ModulationParameterTests final : public juce::UnitTest
{
public:
    ModulationParameterTests() : juce::UnitTest ("Mod parametreleri", "Modulation") {}

    void runTest() override
    {
        beginTest ("Depth knob'u (APVTS uzerinden) dalgalanmayi ve perde kaymasini artirir");
        {
            EffectChain::BlockList blocks;
            blocks.push_back (std::make_unique<ModulationBlock>());
            EffectChain chain (std::move (blocks));
            ParameterHost host (chain);

            auto row = [] (const juce::String& label, const Measurement& m)
            {
                std::cout << "       " << label.paddedRight (' ', 26)
                          << juce::String (m.swingDb, 1).paddedLeft (' ', 7) << " dB"
                          << juce::String (m.pitchSpreadPercent, 2).paddedLeft (' ', 9) << " %"
                          << juce::String (m.stereoDifference, 3).paddedLeft (' ', 10)
                          << juce::String (m.differenceFromDry, 3).paddedLeft (' ', 10) << "\n";
            };

            std::cout << "       3 kHz, Fast                 dalgalanma  perde     L-R fark  dry'dan fark\n";

            host.set ("mod_speed", 1.0f);
            juce::Array<Measurement> byDepth;
            for (auto depth : { 0.0f, 25.0f, 50.0f, 100.0f })
            {
                host.set ("mod_depth", depth);
                byDepth.add (measureChain (chain, 3000.0));
                row ("Depth " + juce::String ((int) depth) + " %", byDepth.getLast());
            }

            // Depth arttikca dalgalanma ve perde kaymasi artmali.
            for (int k = 1; k < byDepth.size(); ++k)
            {
                expectGreaterThan (byDepth[k].swingDb, byDepth[k - 1].swingDb);
                expectGreaterThan (byDepth[k].pitchSpreadPercent, byDepth[k - 1].pitchSpreadPercent);
            }

        }
    }
};

static ModulationParameterTests modulationParameterTests;
static RotaryEffectTests rotaryEffectTests;
static ModulationBlockTests modulationBlockTests;
