// Tuner: nota/cent hesabi, YIN perde bulucunun dogrulugu, TunerInput halkasi
// ve uctan uca analiz.

#include <iostream>

#include <juce_core/juce_core.h>

#include "tuner/PitchDetector.h"
#include "tuner/TunerAnalyser.h"
#include "tuner/TunerInput.h"
#include "tuner/Tuning.h"

namespace
{
    // Gitar benzeri ton: 1/h genlikli 8 harmonik (temel 'fundamental' kati),
    // rastgele fazlar, tepe ~ -12 dBFS, -60 dB gurultu, istege bagli sonum.
    std::vector<float> guitarTone (double hz, double rate, double seconds, double fundamental = 1.0,
                                   double decayPerSecond = 0.0, int seed = 1)
    {
        juce::Random random (seed);
        std::array<double, 8> phases {};
        for (auto& p : phases)
            p = random.nextDouble() * juce::MathConstants<double>::twoPi;

        std::vector<float> signal ((size_t) (seconds * rate));
        for (size_t i = 0; i < signal.size(); ++i)
        {
            const auto t = (double) i / rate;
            double v = 0.0;
            for (int h = 1; h <= 8; ++h)
                if (hz * h < rate * 0.45)
                    v += (h == 1 ? fundamental : 1.0 / h) * std::sin (juce::MathConstants<double>::twoPi * hz * h * t + phases[(size_t) h - 1]);

            signal[i] = (float) (0.1 * v * std::exp (-decayPerSecond * t) + 0.001 * (random.nextDouble() * 2.0 - 1.0));
        }
        return signal;
    }

    double centsBetween (double measured, double expected) { return 1200.0 * std::log2 (measured / expected); }

    void report (const juce::String& line) { std::cout << "       " << line << "\n"; }
}

class TunerTests final : public juce::UnitTest
{
public:
    TunerTests() : juce::UnitTest ("Tuner", "Tuner") {}

    void runTest() override
    {
        beginTest ("Tuning: frekans -> nota adi, oktav, cent");
        {
            auto a4 = Tuning::fromFrequency (440.0);
            expectEquals (a4.getName() + juce::String (a4.getOctave()), juce::String ("A4"));
            expectWithinAbsoluteError (a4.cents, 0.0, 1.0e-9);

            auto lowE = Tuning::fromFrequency (82.4069);
            expectEquals (lowE.getName() + juce::String (lowE.getOctave()), juce::String ("E2"));
            expectWithinAbsoluteError (lowE.cents, 0.0, 0.01);

            expectWithinAbsoluteError (Tuning::fromFrequency (445.0).cents, 19.56, 0.01); // tiz
            expectWithinAbsoluteError (Tuning::fromFrequency (435.0).cents, -19.79, 0.01); // pes
            expectEquals (Tuning::fromFrequency (466.16).getName(), juce::String ("A#"));
            expectEquals (Tuning::fromFrequency (261.63).getName() + juce::String (Tuning::fromFrequency (261.63).getOctave()), juce::String ("C4"));

            // Iki notanin tam ortasinin biraz ustu: ustteki notaya, -50'ye yakin.
            const auto between = Tuning::fromFrequency (440.0 * std::pow (2.0, 0.51 / 12.0));
            expectEquals (between.getName(), juce::String ("A#"));
            expectWithinAbsoluteError (between.cents, -49.0, 0.01);

            expectWithinAbsoluteError (Tuning::fromFrequency (432.0, 432.0).cents, 0.0, 1.0e-9, "A4 referansi");
            expectWithinAbsoluteError (a4.getTargetHz(), 440.0, 1.0e-9);
        }

        beginTest ("YIN dogrulugu: bos teller + bas E1 + tiz notalar, +-7 cent kaydirilmis, 44.1 / 48 / 96 / 192 kHz");
        {
            const std::vector<std::pair<const char*, double>> notes {
                { "E1 (bas)", 41.2034 }, { "E2", 82.4069 }, { "A2", 110.0 }, { "D3", 146.832 }, { "G3", 195.998 },
                { "B3", 246.942 }, { "E4", 329.628 }, { "E5", 659.255 }, { "E6", 1318.51 }
            };

            report ("nota           en kotu hata (cent)   44.1     48     96    192 kHz");
            for (const auto& [noteName, hz] : notes)
            {
                juce::String line = juce::String (noteName).paddedRight (' ', 36);
                for (auto rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
                {
                    PitchDetector detector;
                    detector.prepare (rate);

                    double worst = 0.0;
                    for (auto detuneCents : { -7.0, 0.0, 7.0 })
                    {
                        const auto expected = hz * std::pow (2.0, detuneCents / 1200.0);
                        const auto signal = guitarTone (expected, rate, 0.4);
                        const auto result = detector.detect (signal.data(), (int) signal.size());
                        expect (result.has_value(), juce::String (noteName) + " @ " + juce::String (rate));
                        if (result.has_value())
                            worst = juce::jmax (worst, std::abs (centsBetween (result->frequencyHz, expected)));
                    }

                    line << juce::String (worst, 2).paddedLeft (' ', 7);
                    expectLessThan (worst, hz < 500.0 ? 1.0 : 2.0, juce::String (noteName) + " @ " + juce::String (rate));
                }
                report (line);
            }
        }

        beginTest ("Oktav hatasi yok: temel frekans 2. harmonikten zayif (temel 0.25)");
        {
            PitchDetector detector;
            detector.prepare (48000.0);
            for (auto hz : { 82.4069, 110.0, 146.832, 196.0 })
            {
                const auto signal = guitarTone (hz, 48000.0, 0.4, 0.25);
                const auto result = detector.detect (signal.data(), (int) signal.size());
                expect (result.has_value());
                if (result.has_value())
                    expectLessThan (std::abs (centsBetween (result->frequencyHz, hz)), 2.0, juce::String (hz) + " Hz");
            }
        }

        beginTest ("Sonumlenen nota: 1 sn sonra (~ -26 dB sonmus) hala dogru");
        {
            PitchDetector detector;
            detector.prepare (48000.0);
            const auto signal = guitarTone (110.0, 48000.0, 1.0, 1.0, 3.0); // -26 dB/sn; gurultu -60 dB
            const auto result = detector.detect (signal.data(), (int) signal.size());
            expect (result.has_value());
            if (result.has_value())
                expectLessThan (std::abs (centsBetween (result->frequencyHz, 110.0)), 1.0);
        }

        beginTest ("Sessizlik ve beyaz gurultu: perde yok");
        {
            PitchDetector detector;
            detector.prepare (48000.0);
            std::vector<float> silence ((size_t) detector.getRequiredSamples(), 0.0f);
            expect (! detector.detect (silence.data(), (int) silence.size()).has_value(), "sessizlik");

            int falseReadings = 0;
            for (int seed = 0; seed < 20; ++seed)
            {
                juce::Random random (seed);
                std::vector<float> noise ((size_t) detector.getRequiredSamples());
                for (auto& s : noise)
                    s = 0.1f * (random.nextFloat() * 2.0f - 1.0f);
                falseReadings += detector.detect (noise.data(), (int) noise.size()).has_value() ? 1 : 0;
            }
            expectEquals (falseReadings, 0, "gurultude yanlis okuma");

            expect (! detector.detect (silence.data(), (int) silence.size() - 1).has_value(), "eksik ornek");
        }

        beginTest ("TunerInput: en son N ornek sirasiyla okunur (halka basa sarsa da)");
        {
            auto input = std::make_unique<TunerInput>(); // 128 KB: yigina degil
            std::vector<float> destination (1000);
            expect (! input->readLatest (destination.data(), 1000), "henuz yeterli ornek yok");

            std::vector<float> chunk (64);
            float counter = 0.0f;
            for (int block = 0; block < 1100; ++block) // 70400 ornek: halka iki kez sarar
            {
                for (auto& s : chunk)
                    s = counter++;
                input->push (chunk.data(), (int) chunk.size());
            }

            expect (input->readLatest (destination.data(), 1000));
            bool inOrder = true;
            for (int i = 0; i < 1000; ++i)
                inOrder = inOrder && destination[(size_t) i] == counter - 1000.0f + (float) i;
            expect (inOrder);
            expectEquals ((int) input->getTotalWritten(), 70400);
            expect (! input->readLatest (destination.data(), TunerInput::capacity), "kapasitenin yarisindan fazlasi");
        }

        beginTest ("Uctan uca: 64'luk block'larla gelen A2 -> 'A2', +-1 cent; yeni ornek gelmezse okuma yok");
        {
            for (auto rate : { 44100.0, 48000.0, 96000.0 })
            {
                auto input = std::make_unique<TunerInput>();
                TunerAnalyser analyser;
                const auto signal = guitarTone (110.0 * std::pow (2.0, 12.0 / 1200.0), rate, 0.3); // +12 cent
                for (size_t i = 0; i + 64 <= signal.size(); i += 64)
                    input->push (signal.data() + i, 64);

                const auto reading = analyser.update (*input, rate);
                expect (reading.has_value(), juce::String (rate));
                if (reading.has_value())
                {
                    expectEquals (reading->note.getName() + juce::String (reading->note.getOctave()), juce::String ("A2"));
                    expectWithinAbsoluteError (reading->note.cents, 12.0, 1.0);
                }

                expect (! analyser.update (*input, rate).has_value(), "yeni ornek yok");
            }
        }

        beginTest ("Maliyet raporu: tek analiz (message thread'de, 20-25 Hz)");
        {
            for (auto rate : { 48000.0, 96000.0 })
            {
                PitchDetector detector;
                detector.prepare (rate);
                const auto signal = guitarTone (82.4069, rate, 0.4);

                constexpr int runs = 50;
                const auto start = juce::Time::getHighResolutionTicks();
                for (int i = 0; i < runs; ++i)
                    detector.detect (signal.data(), (int) signal.size());
                const auto ms = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - start) * 1000.0 / runs;

                report (juce::String (rate / 1000.0, 0) + " kHz: " + juce::String (ms, 3) + " ms / analiz, pencere "
                        + juce::String (1000.0 * detector.getRequiredSamples() / rate, 0) + " ms");
                expectLessThan (ms, 20.0);
            }
        }
    }
};

static TunerTests tunerTests;
