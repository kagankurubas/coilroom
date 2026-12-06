// GuitarEq ve EqBlock testleri.

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "blocks/EqBlock.h"
#include "eq/GuitarEq.h"

namespace
{
    constexpr double rate = 48000.0;

    // Sinusu EQ'dan gecirip kararli durumdaki kazanci (dB) olcer.
    double measuredGainDb (GuitarEq& eq, double hz)
    {
        eq.reset();
        const auto numSamples = (int) rate;
        const auto out = TestHelpers::Aliasing::render ([&] (juce::dsp::AudioBlock<float>& block) { eq.process (block); },
                                                        [=] (int i) { return 0.25f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate); },
                                                        numSamples);
        double sum = 0.0;
        const auto from = (size_t) numSamples / 2;
        for (size_t i = from; i < out.size(); ++i)
            sum += (double) out[i] * out[i];
        const auto rms = std::sqrt (sum / (double) (out.size() - from));
        return juce::Decibels::gainToDecibels (rms / (0.25 / std::sqrt (2.0)));
    }
}

class GuitarEqTests final : public juce::UnitTest
{
public:
    GuitarEqTests() : juce::UnitTest ("GuitarEq", "EQ") {}

    void runTest() override
    {
        beginTest ("Varsayilan ayarlar duz: 40 Hz - 15 kHz arasi +-0.5 dB");
        {
            const GuitarEq::Settings flat;
            double worst = 0.0;
            for (double hz = 40.0; hz <= 15000.0; hz *= 1.05)
                worst = juce::jmax (worst, std::abs (GuitarEq::responseDb (flat, rate, hz)));
            expectLessThan (worst, 0.5);
        }

        beginTest ("Her bant kendi bolgesini etkiler");
        {
            auto response = [] (auto change, double hz)
            {
                GuitarEq::Settings s;
                change (s);
                return GuitarEq::responseDb (s, rate, hz);
            };

            expectWithinAbsoluteError (response ([] (auto& s) { s.midGainDb = 9.0f; s.midFreqHz = 1000.0f; }, 1000.0), 9.0, 0.1, "mid tepe");
            expectLessThan (std::abs (response ([] (auto& s) { s.midGainDb = 9.0f; s.midFreqHz = 1000.0f; }, 80.0)), 1.0, "mid basa dokunmaz");
            expectGreaterThan (response ([] (auto& s) { s.lowGainDb = 6.0f; }, 50.0), 5.0, "low shelf");
            expectLessThan (std::abs (response ([] (auto& s) { s.lowGainDb = 6.0f; }, 3000.0)), 0.3, "low shelf tize dokunmaz");
            expectGreaterThan (response ([] (auto& s) { s.highGainDb = 6.0f; }, 12000.0), 5.0, "high shelf");
            expectLessThan (response ([] (auto& s) { s.lowCutHz = 200.0f; }, 50.0), -20.0, "low cut");
            expectLessThan (response ([] (auto& s) { s.highCutHz = 3000.0f; }, 12000.0), -20.0, "high cut");
            expectWithinAbsoluteError (response ([] (auto& s) { s.levelDb = -6.0f; }, 1000.0), -6.0, 0.3, "level");
        }

        beginTest ("Islenen ses, cizilen egriyle ayni (DSP = GUI)");
        {
            GuitarEq eq;
            GuitarEq::Settings s;
            s.lowCutHz = 90.0f; s.lowGainDb = 4.0f; s.midFreqHz = 650.0f; s.midGainDb = -7.0f; s.midQ = 1.8f;
            s.highFreqHz = 3000.0f; s.highGainDb = 3.0f; s.highCutHz = 9000.0f; s.levelDb = 2.0f;
            eq.setSettings (s);
            eq.prepare (rate, 1);

            for (auto hz : { 70.0, 200.0, 650.0, 1500.0, 5000.0, 11000.0 })
                expectWithinAbsoluteError (measuredGainDb (eq, hz), GuitarEq::responseDb (s, rate, hz), 0.2,
                                           juce::String (hz) + " Hz");
        }

        beginTest ("Knob ani degisse de cikista sicrama yok, kisa surede yeni ayara oturur");
        {
            GuitarEq eq;
            eq.prepare (rate, 1);

            const auto hz = 1000.0;
            int index = 0;
            float maxStep = 0.0f, previous = 0.0f;
            std::vector<float> out;

            juce::AudioBuffer<float> buffer (1, 64);
            for (int b = 0; b < (int) rate / 64; ++b)
            {
                if (b == 200) // ~0.27 s: Mid +12 dB ve Level +6 ayni anda
                {
                    GuitarEq::Settings s;
                    s.midFreqHz = 1000.0f; s.midGainDb = 12.0f; s.levelDb = 6.0f;
                    eq.setSettings (s);
                }

                for (int i = 0; i < 64; ++i, ++index)
                    buffer.setSample (0, i, 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi * hz * index / rate));

                juce::dsp::AudioBlock<float> block (buffer);
                eq.process (block);

                for (int i = 0; i < 64; ++i)
                {
                    const auto y = buffer.getSample (0, i);
                    if (index > 64) maxStep = juce::jmax (maxStep, std::abs (y - previous));
                    previous = y;
                    out.push_back (y);
                }
            }

            // Sinusun ornekler arasi en buyuk degisimi: genlik * 2*pi*f/fs.
            // +18 dB son genlikte bu ~0.104; ani bir sicrama bunun cok ustunde olur.
            const auto finalAmplitude = 0.1f * juce::Decibels::decibelsToGain (18.0f);
            expectLessThan (maxStep, 1.1f * finalAmplitude * (float) (juce::MathConstants<double>::twoPi * hz / rate));

            float peak = 0.0f;
            for (size_t i = out.size() - 4800; i < out.size(); ++i)
                peak = juce::jmax (peak, std::abs (out[i]));
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (peak / 0.1f), 18.0f, 0.3f);
        }
    }
};

class EqBlockTests final : public juce::UnitTest
{
public:
    EqBlockTests() : juce::UnitTest ("EqBlock", "EQ") {}

    void runTest() override
    {
        beginTest ("Parametreler (APVTS) DSP'ye ulasir");
        {
            EffectChain::BlockList blocks;
            blocks.push_back (std::make_unique<EqBlock>());
            EffectChain chain (std::move (blocks));
            TestHelpers::ParameterHost host (chain);

            auto& eq = dynamic_cast<EqBlock&> (chain.getBlock (0));
            // Varsayilanlar: duz (0..1'e cevirip geri donerken float yuvarlamasi olabilir).
            double worst = 0.0;
            for (double hz = 40.0; hz <= 15000.0; hz *= 1.1)
                worst = juce::jmax (worst, std::abs (GuitarEq::responseDb (eq.readSettings(), rate, hz)
                                                     - GuitarEq::responseDb (GuitarEq::Settings(), rate, hz)));
            expectLessThan (worst, 0.01, "varsayilanlar");

            host.set ("eq_mid_freq", 2000.0f);
            host.set ("eq_mid_gain", -8.0f);
            host.set ("eq_highcut", 5000.0f);

            const auto s = eq.readSettings();
            expectWithinAbsoluteError (s.midFreqHz, 2000.0f, 1.0f);
            expectWithinAbsoluteError (s.midGainDb, -8.0f, 0.05f);
            expectWithinAbsoluteError (s.highCutHz, 5000.0f, 1.0f);
        }
    }
};

static GuitarEqTests guitarEqTests;
static EqBlockTests eqBlockTests;
