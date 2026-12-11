// FuzzPedal (Face, Muff) ve FuzzBlock testleri.

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "blocks/FuzzBlock.h"
#include "fuzz/FuzzPedal.h"

#include <iostream>

namespace
{
    constexpr double rate = 48000.0;
    const juce::dsp::ProcessSpec spec { rate, 256, 2 };

    using TestHelpers::Aliasing::render;

    std::vector<float> renderFuzz (FuzzPedal& pedal, const std::function<float (int)>& input, int numSamples)
    {
        return render ([&] (juce::dsp::AudioBlock<float>& block) { pedal.process (block); }, input, numSamples);
    }

    std::function<float (int)> sine (double hz, float amplitude)
    {
        return [=] (int i) { return amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate); };
    }

    // Gitara benzer giris: 110 Hz, 1/n genlikli ilk 8 armonik, tepe ~0.25 (-12 dBFS).
    std::function<float (int)> guitarLike (float scale = 1.0f)
    {
        return [=] (int i)
        {
            double x = 0.0;
            for (int n = 1; n <= 8; ++n)
                x += std::sin (juce::MathConstants<double>::twoPi * 110.0 * n * i / rate) / n;
            return (float) (scale * 0.25 * x / 1.75);
        };
    }

    double rmsDb (const std::vector<float>& signal, size_t from)
    {
        double sum = 0.0;
        for (size_t i = from; i < signal.size(); ++i)
            sum += (double) signal[i] * signal[i];
        return 10.0 * std::log10 (sum / (double) (signal.size() - from) + 1.0e-30);
    }

    double thd (const std::vector<float>& signal, double hz, size_t from)
    {
        double a = 0.0, b = 0.0, total = 0.0;
        const auto n = signal.size() - from;
        for (size_t i = from; i < signal.size(); ++i)
        {
            const auto phase = juce::MathConstants<double>::twoPi * hz * (double) i / rate;
            a += signal[i] * std::sin (phase);
            b += signal[i] * std::cos (phase);
            total += (double) signal[i] * signal[i];
        }
        const auto fundamental = 2.0 * (a * a + b * b) / ((double) n * (double) n);
        return juce::jmax (0.0, total / (double) n - fundamental) / fundamental;
    }

    // Spektrumda [from, to) Hz bandinin enerjisi (dB).
    double bandDb (const std::vector<float>& signal, double from, double to)
    {
        const auto power = TestHelpers::Aliasing::powerSpectrum (signal);
        double sum = 0.0;
        for (auto k = (size_t) (from * TestHelpers::Aliasing::fftSize / rate);
             k < (size_t) (to * TestHelpers::Aliasing::fftSize / rate); ++k)
            sum += power[k];
        return 10.0 * std::log10 (sum + 1.0e-30);
    }

    FuzzPedal& prepared (FuzzPedal& pedal, FuzzControls controls)
    {
        pedal.setControls (controls);
        pedal.prepare (spec);
        return pedal;
    }
}

class FuzzPedalTests final : public juce::UnitTest
{
public:
    FuzzPedalTests() : juce::UnitTest ("FuzzPedal", "Fuzz") {}

    void runTest() override
    {
        const auto second = (int) rate;

        beginTest ("Seviye: knob'lar 5'te ~bypass, Fuzz 0..10 arasi seviye fazla oynamaz");
        {
            auto pedals = createFuzzPedals();
            const auto inputDb = rmsDb (render ([] (juce::dsp::AudioBlock<float>&) {}, guitarLike(), second), (size_t) second / 2);

            for (auto& entry : pedals)
            {
                auto difference = [&] (float fuzz)
                {
                    return rmsDb (renderFuzz (prepared (*entry.pedal, { fuzz, 5.0f, 5.0f }), guitarLike(), second), (size_t) second / 2) - inputDb;
                };
                const auto low = difference (0.0f), mid = difference (5.0f), high = difference (10.0f);
                std::cout << "       " << entry.name.paddedRight (' ', 5) << " cikis - giris: Fuzz 0 " << juce::String (low, 1)
                          << " dB, Fuzz 5 " << juce::String (mid, 1) << " dB, Fuzz 10 " << juce::String (high, 1) << " dB\n";

                expectWithinAbsoluteError (mid, 0.0, 1.0, entry.name + " Fuzz 5");
                // Face Fuzz 0'da clipping'e az girer, sesi kisilir (gercek pedal gibi).
                expectWithinAbsoluteError (low, 0.0, 8.0, entry.name + " Fuzz 0");
                expectWithinAbsoluteError (high, 0.0, 4.0, entry.name + " Fuzz 10");
            }
        }

        beginTest ("Fuzz arttikca distortion (THD) artar");
        {
            auto pedals = createFuzzPedals();
            for (auto& entry : pedals)
            {
                double previous = -1.0;
                juce::String line;
                for (auto fuzz : { 0.0f, 5.0f, 10.0f })
                {
                    const auto distortion = thd (renderFuzz (prepared (*entry.pedal, { fuzz, 5.0f, 5.0f }), sine (220.0, 0.25f), second),
                                                 220.0, (size_t) second / 2);
                    line << " Fuzz " << juce::String (fuzz, 0) << ": " << juce::String (distortion * 100.0, 0) << " %";
                    expectGreaterThan (distortion, previous, entry.name + " fuzz " + juce::String (fuzz));
                    previous = distortion;
                }
                std::cout << "       " << entry.name.paddedRight (' ', 5) << " THD" << line << "\n";
            }
        }

        beginTest ("Muff: uzun sustain (giris 20 dB dusunce cikis cok az duser)");
        {
            auto pedals = createFuzzPedals();
            auto& muff = *pedals[1].pedal;
            auto outDb = [&] (float scale)
            {
                return rmsDb (renderFuzz (prepared (muff, { 5.0f, 5.0f, 5.0f }), guitarLike (scale), second), (size_t) second / 2);
            };
            const auto drop = outDb (1.0f) - outDb (0.1f);
            std::cout << "       Muff: giris -20 dB -> cikis -" << juce::String (drop, 1) << " dB\n";
            expectLessThan (drop, 6.0);
        }

        beginTest ("Face: gitar volume'u kisilinca temizlenir");
        {
            auto pedals = createFuzzPedals();
            auto& face = *pedals[0].pedal;
            auto faceThd = [&] (float amplitude)
            {
                return thd (renderFuzz (prepared (face, { 5.0f, 5.0f, 5.0f }), sine (220.0, amplitude), second), 220.0, (size_t) second / 2);
            };
            const auto full = faceThd (0.25f), rolledOff = faceThd (0.01f);
            std::cout << "       Face THD: tam volume " << juce::String (full * 100.0, 0) << " %, volume ~-28 dB "
                      << juce::String (rolledOff * 100.0, 1) << " %\n";
            expectLessThan (rolledOff, full * 0.25);
        }

        beginTest ("Face asimetrik (cift harmonik var), Muff orta frekanslari oyar");
        {
            auto pedals = createFuzzPedals();
            const auto length = TestHelpers::Aliasing::fftSize + second / 2;

            // 2. armonik (440 Hz) / 3. armonik (660 Hz)
            const auto face = renderFuzz (prepared (*pedals[0].pedal, { 5.0f, 5.0f, 5.0f }), sine (220.0, 0.25f), length);
            const auto evenVsOdd = bandDb (face, 430.0, 450.0) - bandDb (face, 650.0, 670.0);
            std::cout << "       Face 2. armonik - 3. armonik: " << juce::String (evenVsOdd, 1) << " dB\n";
            expectGreaterThan (evenVsOdd, -20.0);

            // Muff, Tone 5: 500 Hz - 1 kHz bandi, 100-250 Hz ve 2-4 kHz'e gore cukur (Face'e gore).
            auto scoop = [&] (FuzzPedal& pedal)
            {
                juce::Random random (3);
                const auto out = renderFuzz (prepared (pedal, { 5.0f, 5.0f, 5.0f }), guitarLike(), length);
                return bandDb (out, 500.0, 1000.0) - 0.5 * (bandDb (out, 100.0, 250.0) + bandDb (out, 2000.0, 4000.0));
            };
            const auto faceMid = scoop (*pedals[0].pedal), muffMid = scoop (*pedals[1].pedal);
            std::cout << "       orta bant - kenar bantlar: Face " << juce::String (faceMid, 1) << " dB, Muff " << juce::String (muffMid, 1) << " dB\n";
            expectLessThan (muffMid, faceMid - 3.0);
        }

        beginTest ("Tone: 10'da tizler 0'dakinden belirgin fazla");
        {
            auto pedals = createFuzzPedals();
            for (auto& entry : pedals)
            {
                auto high = [&] (float tone)
                {
                    return bandDb (renderFuzz (prepared (*entry.pedal, { 5.0f, tone, 5.0f }), sine (220.0, 0.25f),
                                              TestHelpers::Aliasing::fftSize + second / 2), 3000.0, 20000.0);
                };
                const auto difference = high (10.0f) - high (0.0f);
                std::cout << "       " << entry.name.paddedRight (' ', 5) << " Tone 10 - Tone 0, 3 kHz ustu: " << juce::String (difference, 1) << " dB\n";
                expectGreaterThan (difference, 10.0, entry.name);
            }
        }

        beginTest ("Aliasing: Fuzz 10, E6 notasinda armonik olmayan enerji 60 dB altinda");
        {
            auto pedals = createFuzzPedals();
            for (auto& entry : pedals)
            {
                auto& pedal = prepared (*entry.pedal, { 10.0f, 10.0f, 5.0f });
                const auto db = TestHelpers::Aliasing::harmonicToAliasDb ([&] (juce::dsp::AudioBlock<float>& block)
                {
                    pedal.process (block);
                }, rate, 1800, 0.3f);

                std::cout << "       " << entry.name.paddedRight (' ', 5) << " aliasing: " << juce::String (db, 1) << " dB\n";
                expectGreaterThan (db, 60.0, entry.name);
            }
        }

        beginTest ("Gurultu, Fuzz 10: cikis sonlu ve sinirli");
        {
            auto pedals = createFuzzPedals();
            for (auto& entry : pedals)
            {
                juce::Random random (9);
                const auto out = renderFuzz (prepared (*entry.pedal, { 10.0f, 10.0f, 10.0f }),
                                             [&] (int) { return random.nextFloat() * 2.0f - 1.0f; }, 2 * second);
                bool finite = true;
                float peak = 0.0f;
                for (auto x : out)
                {
                    finite = finite && std::isfinite (x);
                    peak = juce::jmax (peak, std::abs (x));
                }
                expect (finite, entry.name);
                expectLessThan (peak, 4.0f, entry.name);
            }
        }
    }
};

class FuzzBlockTests final : public juce::UnitTest
{
public:
    FuzzBlockTests() : juce::UnitTest ("FuzzBlock", "Fuzz") {}

    void runTest() override
    {
        beginTest ("Tip degisimi: fade ile, NaN yok, yeni tip aktif olur");
        {
            std::atomic<float> type { 0.0f }, fuzz { 8.0f }, tone { 5.0f }, level { 5.0f };
            FuzzBlock block;
            block.bindParameters ({ &type, &fuzz, &tone, &level });
            block.prepare (spec);

            auto process = [&] (juce::dsp::AudioBlock<float>& audio)
            {
                block.process (juce::dsp::ProcessContextReplacing<float> (audio));
            };

            render (process, sine (220.0, 0.25f), (int) rate / 4);
            type = 1.0f;
            const auto out = render (process, sine (220.0, 0.25f), (int) rate / 4);

            expectEquals (block.getActiveType(), 1);
            bool finite = true;
            for (auto x : out)
                finite = finite && std::isfinite (x);
            expect (finite);
        }

        beginTest ("Yeni projede Fuzz kapali, diger bloklar acik baslar");
        {
            EffectChain chain (TestHelpers::makeDefaultBlocks());
            TestHelpers::ParameterHost host (chain);
            expectEquals (host.get ("fuzz_enabled"), 0.0f);
            expectEquals (host.get ("drive_enabled"), 1.0f);
        }
    }
};

static FuzzPedalTests fuzzPedalTests;
static FuzzBlockTests fuzzBlockTests;
