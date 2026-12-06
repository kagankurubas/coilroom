// DrivePedal (Overdrive, Distortion, Boost) ve DriveBlock testleri.

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "blocks/DriveBlock.h"
#include "drive/DrivePedal.h"

#include <iostream>

namespace
{
    constexpr double rate = 48000.0;
    const juce::dsp::ProcessSpec spec { rate, 256, 2 };

    using TestHelpers::Aliasing::render;

    std::vector<float> renderPedal (DrivePedal& pedal, const std::function<float (int)>& input, int numSamples)
    {
        return render ([&] (juce::dsp::AudioBlock<float>& block) { pedal.process (block); }, input, numSamples);
    }

    std::function<float (int)> sine (double hz, float amplitude)
    {
        return [=] (int i) { return amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate); };
    }

    // Gitara benzer giris: 110 Hz, 1/n genlikli ilk 8 armonik, tepe ~0.25 (-12 dBFS).
    float guitarLike (int i)
    {
        double x = 0.0;
        for (int n = 1; n <= 8; ++n)
            x += std::sin (juce::MathConstants<double>::twoPi * 110.0 * n * i / rate) / n;
        return (float) (0.25 * x / 1.75);
    }

    double rmsDb (const std::vector<float>& signal, size_t from)
    {
        double sum = 0.0;
        for (size_t i = from; i < signal.size(); ++i)
            sum += (double) signal[i] * signal[i];
        return 10.0 * std::log10 (sum / (double) (signal.size() - from) + 1.0e-30);
    }

    // Toplam harmonik bozulma: temel frekans disindaki enerji / temel enerji.
    // Pencere tam periyot sayisi icermeli (hz * N / rate tam sayi).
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
        const auto fundamental = 2.0 * (a * a + b * b) / ((double) n * (double) n); // genlik^2 / 2 * 2 ... guc
        const auto totalPower = total / (double) n;
        return juce::jmax (0.0, totalPower - fundamental) / fundamental;
    }

    DrivePedal& prepared (DrivePedal& pedal, DriveControls controls)
    {
        pedal.setControls (controls);
        pedal.prepare (spec);
        return pedal;
    }
}

class DrivePedalTests final : public juce::UnitTest
{
public:
    DrivePedalTests() : juce::UnitTest ("DrivePedal", "Drive") {}

    void runTest() override
    {
        const auto second = (int) rate;

        beginTest ("Seviye: Overdrive/Distortion knob'lar 5'te ~bypass; Boost Gain 0'da bypass, 5'te belirgin yukseltir");
        {
            auto pedals = createDrivePedals();
            const auto input = render ([] (juce::dsp::AudioBlock<float>&) {}, guitarLike, second);
            const auto inputDb = rmsDb (input, (size_t) second / 2);

            auto differenceDb = [&] (DrivePedal& pedal, DriveControls controls)
            {
                return rmsDb (renderPedal (prepared (pedal, controls), guitarLike, second), (size_t) second / 2) - inputDb;
            };

            for (auto& entry : pedals)
            {
                const auto atDefault = differenceDb (*entry.pedal, {});
                std::cout << "       " << entry.name.paddedRight (' ', 11) << " knob'lar 5, cikis - giris: "
                          << juce::String (atDefault, 1) << " dB\n";

                if (entry.name == "Boost")
                {
                    const auto atZero = differenceDb (*entry.pedal, { 0.0f, 5.0f, 5.0f });
                    std::cout << "       Boost       Gain 0, cikis - giris: " << juce::String (atZero, 1) << " dB\n";
                    expectWithinAbsoluteError (atZero, 0.0, 1.0, "Boost Gain 0");
                    expectGreaterThan (atDefault, 8.0, "Boost Gain 5");
                }
                else if (entry.name == "Overdrive")
                {
                    // Tepeye gore kalibre (bkz. DrivePedal.cpp voicing yorumu, tepe raporu).
                    expectWithinAbsoluteError (atDefault, -3.2, 1.0, entry.name);
                }
                else
                {
                    expectWithinAbsoluteError (atDefault, 0.0, 1.0, entry.name);
                }
            }
        }

        beginTest ("Tepe raporu: mizrapla calinan nota (tepe -6 dBFS), cikis tepesi - giris tepesi");
        {
            // Mizrap darbesi: baslangicta keskin, sonra sonen; armonikler hizli soner.
            auto pluck = [] (int i)
            {
                const auto t = i / rate;
                double x = 0.0;
                for (int n = 1; n <= 10; ++n)
                    x += std::exp (-t * (2.0 + 3.0 * n)) * std::sin (juce::MathConstants<double>::twoPi * 196.0 * n * t) / std::sqrt ((double) n);
                return (float) (0.5 * x / 3.0);
            };

            auto peakDb = [] (const std::vector<float>& signal)
            {
                float peak = 0.0f;
                for (auto x : signal) peak = juce::jmax (peak, std::abs (x));
                return juce::Decibels::gainToDecibels (peak);
            };

            const auto inputPeak = peakDb (render ([] (juce::dsp::AudioBlock<float>&) {}, pluck, second));
            std::cout << "       giris tepesi " << juce::String (inputPeak, 1) << " dBFS\n";

            auto pedals = createDrivePedals();
            for (auto& entry : pedals)
                for (auto levelKnob : { 5.0f, 7.0f })
                {
                    const auto out = renderPedal (prepared (*entry.pedal, { 5.0f, 5.0f, levelKnob }), pluck, second);
                    if (levelKnob == 5.0f && entry.name != "Boost")
                        expectLessThan (peakDb (out) - inputPeak, 1.0f, entry.name + ": Level 5'te tepe girisi gecmemeli");
                    std::cout << "       " << entry.name.paddedRight (' ', 11) << " Level " << juce::String (levelKnob, 0)
                              << ": tepe " << juce::String (peakDb (out), 1).paddedLeft (' ', 6) << " dBFS ("
                              << juce::String (peakDb (out) - inputPeak, 1) << " dB)\n";
                }
        }

        beginTest ("Frekans dengesi raporu: bant enerjileri (toplama gore dB), knob'lar 5");
        {
            // Akor benzeri giris: E2 + B2 + E3 (power chord), her biri 1/n armonikli.
            auto chord = [] (int i)
            {
                double x = 0.0;
                for (auto f0 : { 82.4, 123.5, 164.8 })
                    for (int n = 1; n <= 12; ++n)
                        x += std::sin (juce::MathConstants<double>::twoPi * f0 * n * i / rate) / n;
                return (float) (0.25 * x / 9.0);
            };

            auto bands = [] (const std::vector<float>& signal)
            {
                const auto power = TestHelpers::Aliasing::powerSpectrum (signal);
                auto sum = [&] (double from, double to)
                {
                    double total = 0.0;
                    for (auto k = (size_t) (from * TestHelpers::Aliasing::fftSize / rate);
                         k < (size_t) (to * TestHelpers::Aliasing::fftSize / rate); ++k)
                        total += power[k];
                    return total;
                };
                const double all = sum (20.0, 20000.0);
                juce::String line;
                for (auto [from, to] : { std::pair { 60.0, 250.0 }, { 250.0, 800.0 }, { 800.0, 2500.0 }, { 2500.0, 6000.0 } })
                    line << juce::String (10.0 * std::log10 (sum (from, to) / all + 1.0e-30), 1).paddedLeft (' ', 8);
                return line;
            };

            const auto length = TestHelpers::Aliasing::fftSize + second / 2;
            std::cout << "                       60-250   250-800  800-2.5k  2.5k-6k (dB)\n";
            std::cout << "       giris      " << bands (render ([] (juce::dsp::AudioBlock<float>&) {}, chord, length)) << "\n";

            auto pedals = createDrivePedals();
            for (auto& entry : pedals)
                std::cout << "       " << entry.name.paddedRight (' ', 11)
                          << bands (renderPedal (prepared (*entry.pedal, {}), chord, length)) << "\n";
        }

        beginTest ("Boost: Gain 10'da kirilir (distortion var), Gain 0'da temiz");
        {
            auto pedals = createDrivePedals();
            auto& boostPedal = *pedals[2].pedal;
            auto boostThd = [&] (float gain)
            {
                return thd (renderPedal (prepared (boostPedal, { gain, 5.0f, 5.0f }), sine (480.0, 0.25f), second), 480.0, (size_t) second / 2);
            };
            const auto low = boostThd (0.0f), high = boostThd (10.0f);
            std::cout << "       Boost THD: Gain 0 " << juce::String (low * 100.0, 2) << " %, Gain 10 " << juce::String (high * 100.0, 1) << " %\n";
            expectLessThan (low, 0.01);
            expectGreaterThan (high, 0.05);
        }

        beginTest ("Gain arttikca distortion (THD) artar");
        {
            auto pedals = createDrivePedals();
            for (auto& entry : pedals)
            {
                double previous = -1.0;
                for (auto gain : { 0.0f, 5.0f, 10.0f })
                {
                    const auto out = renderPedal (prepared (*entry.pedal, { gain, 5.0f, 5.0f }), sine (480.0, 0.25f), second);
                    const auto distortion = thd (out, 480.0, (size_t) second / 2);
                    expectGreaterThan (distortion, previous, entry.name + " gain " + juce::String (gain));
                    previous = distortion;
                }
            }
        }

        beginTest ("Overdrive basi Distortion'dan temiz tutar (clipping oncesi 720 Hz HPF)");
        {
            auto pedals = createDrivePedals();
            auto lowE = [&] (int index)
            {
                const auto out = renderPedal (prepared (*pedals[(size_t) index].pedal, { 10.0f, 5.0f, 5.0f }),
                                              sine (100.0, 0.25f), second);
                return thd (out, 100.0, (size_t) second / 2);
            };

            const auto overdrive = lowE (0), distortion = lowE (1);
            std::cout << "       100 Hz, Gain 10 THD: Overdrive " << juce::String (overdrive * 100.0, 1)
                      << " %, Distortion " << juce::String (distortion * 100.0, 1) << " %\n";
            expectLessThan (overdrive, distortion * 0.5);
        }

        beginTest ("Tone: 10'da tizler 0'dakinden belirgin fazla");
        {
            auto pedals = createDrivePedals();
            for (auto& entry : pedals)
            {
                auto highBandDb = [&] (float tone)
                {
                    const auto out = renderPedal (prepared (*entry.pedal, { 7.0f, tone, 5.0f }), sine (440.0, 0.25f),
                                                  TestHelpers::Aliasing::fftSize + second / 2);
                    const auto power = TestHelpers::Aliasing::powerSpectrum (out);
                    const auto firstBin = (size_t) (3000.0 * TestHelpers::Aliasing::fftSize / rate);
                    double sum = 0.0;
                    for (size_t k = firstBin; k < power.size(); ++k)
                        sum += power[k];
                    return 10.0 * std::log10 (sum + 1.0e-30);
                };

                // Boost neredeyse temiz: 3 kHz ustunde az enerji uretir (fark ~9 dB); digerlerinde cok daha fazla.
                expectGreaterThan (highBandDb (10.0f) - highBandDb (0.0f), 6.0, entry.name);
            }
        }

        beginTest ("Aliasing: Gain 10, E6 notasinda armonik olmayan enerji 60 dB altinda");
        {
            auto pedals = createDrivePedals();
            for (auto& entry : pedals)
            {
                auto& pedal = prepared (*entry.pedal, { 10.0f, 10.0f, 5.0f });
                const auto db = TestHelpers::Aliasing::harmonicToAliasDb ([&] (juce::dsp::AudioBlock<float>& block)
                {
                    pedal.process (block);
                }, rate, 1800, 0.3f);

                std::cout << "       " << entry.name.paddedRight (' ', 11) << " aliasing: " << juce::String (db, 1) << " dB\n";
                expectGreaterThan (db, 60.0, entry.name);
            }
        }

        beginTest ("Tiz gurultu hassasiyeti: bend + parmak surtunmesi (tiz, -60 dBFS)");
        {
            // Sonen, perdesi kayan nota (bend) ve uzerine 3 kHz ustu hafif gurultu.
            // Pedal cikisinda gurultulu ve gurultusuz render'in FARKI = pedalin
            // gurultuyu ne hale getirdigi. Clipping esiginde kuvvetlenen tiz gurultu
            // cıtırtı olarak duyulur.
            auto bend = [] (int i)
            {
                const auto t = i / rate;
                const auto hz = 330.0 + 40.0 * juce::jlimit (0.0, 1.0, (t - 0.2) / 0.4);
                static double phase = 0.0;
                if (i == 0) phase = 0.0;
                phase += juce::MathConstants<double>::twoPi * hz / rate;
                double x = 0.0;
                for (int n = 1; n <= 6; ++n)
                    x += std::sin (n * phase) / n;
                return (float) (0.25 * std::exp (-t * 1.5) * x / 2.45);
            };

            std::vector<float> hiss ((size_t) (2 * second));
            {
                juce::Random random (4);
                Biquad highPass;
                highPass.setCoefficients (BiquadCoefficients::highPass (rate, 3000.0, 0.707));
                for (auto& x : hiss)
                    x = 0.001f * 1.7f * highPass.processSample (0, random.nextFloat() * 2.0f - 1.0f);
            }

            auto pedals = createDrivePedals();
            for (auto& entry : pedals)
            {
                for (auto gain : { 3.0f, 7.0f, 10.0f })
                {
                    const auto clean = renderPedal (prepared (*entry.pedal, { gain, 5.0f, 5.0f }), bend, 2 * second);
                    const auto noisy = renderPedal (prepared (*entry.pedal, { gain, 5.0f, 5.0f }),
                                                    [&] (int i) { return bend (i) + hiss[(size_t) i]; }, 2 * second);

                    double noiseOut = 0.0;
                    for (size_t i = (size_t) second / 10; i < clean.size(); ++i)
                        noiseOut += (double) (noisy[i] - clean[i]) * (noisy[i] - clean[i]);
                    noiseOut /= (double) (clean.size() - (size_t) second / 10);

                    const auto noiseInDb = 20.0 * std::log10 (0.001);
                    const auto gainDb = 10.0 * std::log10 (noiseOut + 1.0e-30) - noiseInDb;

                    std::cout << "       " << entry.name.paddedRight (' ', 11) << " gain " << juce::String (gain, 0).paddedLeft (' ', 2)
                              << ": tiz gurultu " << juce::String (gainDb, 1).paddedLeft (' ', 6) << " dB kuvvetlenir\n";
                }
            }
        }

        beginTest ("Gurultu, Gain 10: cikis sonlu ve sinirli");
        {
            auto pedals = createDrivePedals();
            for (auto& entry : pedals)
            {
                juce::Random random (9);
                const auto out = renderPedal (prepared (*entry.pedal, { 10.0f, 10.0f, 10.0f }),
                                              [&] (int) { return random.nextFloat() * 2.0f - 1.0f; }, 2 * second);
                bool finite = true;
                float peak = 0.0f;
                for (auto x : out)
                {
                    finite = finite && std::isfinite (x);
                    peak = juce::jmax (peak, std::abs (x));
                }
                expect (finite, entry.name);
                expectLessThan (peak, 20.0f, entry.name);
            }
        }
    }
};

class DriveBlockTests final : public juce::UnitTest
{
public:
    DriveBlockTests() : juce::UnitTest ("DriveBlock", "Drive") {}

    void runTest() override
    {
        beginTest ("Tip degisimi: fade ile, NaN yok, yeni tip aktif olur");
        {
            std::atomic<float> type { 0.0f }, gain { 8.0f }, tone { 5.0f }, level { 5.0f };
            DriveBlock block;
            block.bindParameters ({ &type, &gain, &tone, &level });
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
    }
};

static DrivePedalTests drivePedalTests;
static DriveBlockTests driveBlockTests;
