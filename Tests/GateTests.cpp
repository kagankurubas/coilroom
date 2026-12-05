// NoiseGate ve GateBlock testleri.

#include <juce_core/juce_core.h>

#include "blocks/GateBlock.h"
#include "dsp/NoiseGate.h"

namespace
{
    constexpr double rate = 48000.0;
    constexpr int blockSize = 64;

    float dbToGain (float db) { return juce::Decibels::decibelsToGain (db); }

    // NoiseGate ham block, GateBlock ProcessContext alir.
    void processWith (NoiseGate& gate, juce::dsp::AudioBlock<float> block) { gate.process (block); }
    void processWith (GateBlock& gate, juce::dsp::AudioBlock<float> block)
    {
        gate.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    // Gate'e 'milliseconds' boyunca verilen genlikte 1 kHz sinus gonderir.
    // Her block sonunda callback'i (gecen sure ms) cagirir.
    template <typename Gate, typename Callback>
    void feed (Gate& gate, float amplitude, double milliseconds, Callback&& afterBlock, int channels = 1)
    {
        static double phase = 0.0;
        juce::AudioBuffer<float> buffer (channels, blockSize);
        const auto totalSamples = (int) (milliseconds * 0.001 * rate);

        for (int done = 0; done < totalSamples; done += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const auto sample = amplitude * (float) std::sin (phase);
                phase += juce::MathConstants<double>::twoPi * 1000.0 / rate;

                for (int channel = 0; channel < channels; ++channel)
                    buffer.setSample (channel, i, sample);
            }

            processWith (gate, juce::dsp::AudioBlock<float> (buffer));
            afterBlock ((done + blockSize) * 1000.0 / rate, buffer);
        }
    }

    template <typename Gate>
    void feed (Gate& gate, float amplitude, double milliseconds)
    {
        feed (gate, amplitude, milliseconds, [] (double, const juce::AudioBuffer<float>&) {});
    }

    NoiseGate makeGate (NoiseGate::Settings settings = {})
    {
        NoiseGate gate;
        gate.prepare (rate);
        gate.setSettings (settings);
        gate.reset();
        return gate;
    }
}

class NoiseGateTests final : public juce::UnitTest
{
public:
    NoiseGateTests() : juce::UnitTest ("NoiseGate", "Gate") {}

    void runTest() override
    {
        beginTest ("Esigin ustundeki sinyal gecer, altindaki range kadar kisilir");
        {
            auto gate = makeGate(); // esik -60 dB, range -80 dB

            feed (gate, dbToGain (-20.0f), 50.0);
            expect (gate.isOpen());
            expectWithinAbsoluteError (gate.getCurrentGain(), 1.0f, 1.0e-3f);

            feed (gate, dbToGain (-80.0f), 2000.0);
            expect (! gate.isOpen());
            expectWithinAbsoluteError (gate.getCurrentGain(), dbToGain (-80.0f), 1.0e-4f);
        }

        beginTest ("Hysteresis: acilma ve kapanma esikleri arasindaki sinyal durumu degistirmez");
        {
            // Esik -60, kapanma -64: -62 dB arada kalir.
            auto closed = makeGate();
            feed (closed, dbToGain (-62.0f), 1000.0);
            expect (! closed.isOpen(), "kapali gate -62 dB ile acilmamali");

            auto opened = makeGate();
            feed (opened, dbToGain (-20.0f), 50.0);
            feed (opened, dbToGain (-62.0f), 1000.0);
            expect (opened.isOpen(), "acik gate -62 dB ile kapanmamali");
        }

        beginTest ("Hold: sinyal kesildikten sonra hold suresi boyunca acik kalir");
        {
            NoiseGate::Settings settings;
            settings.holdMs = 200.0f;
            settings.releaseMs = 100.0f;
            auto gate = makeGate (settings);

            feed (gate, dbToGain (-20.0f), 50.0);

            // -20 dB'den kapanma esigine (-64) detektor ~100 ms'de iner; +200 ms hold.
            float gainAt250 = 0.0f, gainAt900 = 1.0f;
            feed (gate, 0.0f, 1000.0, [&] (double ms, const juce::AudioBuffer<float>&)
            {
                if (ms <= 250.0) gainAt250 = gate.getCurrentGain();
                if (ms <= 900.0) gainAt900 = gate.getCurrentGain();
            });

            expectGreaterThan (gainAt250, 0.99f);
            expectLessThan (gainAt900, 0.05f);
        }

        beginTest ("Attack: acilis ani degil (tik yok) ama hizli");
        {
            auto gate = makeGate();
            juce::Array<float> gains;

            juce::AudioBuffer<float> buffer (1, 1);
            for (int i = 0; i < (int) (0.005 * rate); ++i)
            {
                buffer.setSample (0, 0, 0.1f); // sabit, esigin cok ustunde
                gate.process (juce::dsp::AudioBlock<float> (buffer));
                gains.add (gate.getCurrentGain());
            }

            expectLessThan (gains.getFirst(), 0.2f);    // ilk ornekte tam acik degil
            expectGreaterThan (gains.getLast(), 0.99f); // 5 ms icinde tam acik
        }

        beginTest ("Stereo: iki kanal ayni gain'i kullanir (linked)");
        {
            auto gate = makeGate();
            juce::AudioBuffer<float> buffer (2, blockSize);

            for (int block = 0; block < 20; ++block)
            {
                for (int i = 0; i < blockSize; ++i)
                {
                    buffer.setSample (0, i, 0.1f);    // yuksek: gate'i acar
                    buffer.setSample (1, i, 0.0001f); // tek basina esigin altinda
                }
                gate.process (juce::dsp::AudioBlock<float> (buffer));
            }

            expectWithinAbsoluteError (buffer.getSample (1, blockSize - 1), 0.0001f, 1.0e-6f);
        }
    }
};

class GateBlockTests final : public juce::UnitTest
{
public:
    GateBlockTests() : juce::UnitTest ("GateBlock", "Gate") {}

    void runTest() override
    {
        beginTest ("Threshold parametresi calisirken uygulanir");
        {
            GateBlock block;
            std::atomic<float> threshold { -60.0f };
            GateBlock::ParameterSources sources;
            sources.thresholdDb = &threshold;
            block.bindParameters (sources);
            block.prepare ({ rate, (juce::uint32) blockSize, 2 });

            auto run = [&] (float amplitude, double ms)
            {
                feed (block, amplitude, ms, [] (double, const juce::AudioBuffer<float>&) {});
            };

            run (dbToGain (-40.0f), 100.0);
            expect (block.isOpenForDisplay(), "-40 dB sinyal, -60 esikte acik olmali");

            threshold = -30.0f;
            run (dbToGain (-40.0f), 1000.0);
            expect (! block.isOpenForDisplay(), "esik -30'a cekilince kapanmali");

            expectGreaterThan (block.getDetectorLevel().takePeak(), 0.0f); // gosterge veri aliyor
        }
    }
};

static NoiseGateTests noiseGateTests;
static GateBlockTests gateBlockTests;
