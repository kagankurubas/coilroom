// Biquad, amp modelleri ve AmpBlock testleri.

#include <juce_core/juce_core.h>

#include "amp/AmpModel.h"
#include "blocks/AmpBlock.h"
#include "blocks/CabBlock.h"
#include "TestHelpers.h"
#include "dsp/Biquad.h"

#include <iostream>

namespace
{
    constexpr double rate = 48000.0;
    constexpr int blockSize = 256;

    const juce::dsp::ProcessSpec stereoSpec { rate, (juce::uint32) blockSize, 2 };

    // Mono sinyal uretip verilen isleme fonksiyonundan blok blok gecirir.
    template <typename Process>
    std::vector<float> render (int numSamples, std::function<float (int)> input, Process&& process)
    {
        std::vector<float> output;
        output.reserve ((size_t) numSamples);
        juce::AudioBuffer<float> buffer (1, blockSize);

        for (int start = 0; start < numSamples; start += blockSize)
        {
            const auto length = juce::jmin (blockSize, numSamples - start);
            for (int i = 0; i < length; ++i)
                buffer.setSample (0, i, input (start + i));

            auto block = juce::dsp::AudioBlock<float> (buffer).getSubBlock (0, (size_t) length);
            process (juce::dsp::ProcessContextReplacing<float> (block));

            for (int i = 0; i < length; ++i)
                output.push_back (buffer.getSample (0, i));
        }
        return output;
    }

    std::function<float (int)> sine (double frequency, float amplitude)
    {
        return [=] (int n)
        {
            return amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * frequency * n / rate);
        };
    }

    float rmsOf (const std::vector<float>& x, size_t from)
    {
        double sum = 0.0;
        for (size_t i = from; i < x.size(); ++i)
            sum += (double) x[i] * x[i];
        return (float) std::sqrt (sum / (double) juce::jmax ((size_t) 1, x.size() - from));
    }

    float peakOf (const std::vector<float>& x, size_t from)
    {
        float peak = 0.0f;
        for (size_t i = from; i < x.size(); ++i)
            peak = juce::jmax (peak, std::abs (x[i]));
        return peak;
    }

    bool allFinite (const std::vector<float>& x)
    {
        return std::all_of (x.begin(), x.end(), [] (float v) { return std::isfinite (v); });
    }
}

//==============================================================================
class BiquadTests final : public juce::UnitTest
{
public:
    BiquadTests() : juce::UnitTest ("Biquad", "DSP") {}

    void runTest() override
    {
        beginTest ("Peak: merkez frekansta istenen kazanc");
        {
            const auto c = BiquadCoefficients::peak (rate, 1000.0, 0.8, 6.0);
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (c.magnitudeAt (rate, 1000.0)), 6.0, 0.05);
            expectWithinAbsoluteError (c.magnitudeAt (rate, 20.0), 1.0, 0.02); // uzakta etkisiz
        }

        beginTest ("Shelf'ler: ilgili uctaki kazanc");
        {
            const auto low  = BiquadCoefficients::lowShelf  (rate, 120.0, 0.707, 12.0);
            const auto high = BiquadCoefficients::highShelf (rate, 3200.0, 0.707, -12.0);
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (low.magnitudeAt (rate, 10.0)),     12.0, 0.2);
            expectWithinAbsoluteError (juce::Decibels::gainToDecibels (high.magnitudeAt (rate, 20000.0)), -12.0, 0.3);
        }

        beginTest ("LPF / HPF");
        {
            const auto lp = BiquadCoefficients::lowPass  (rate, 1000.0, 0.707);
            const auto hp = BiquadCoefficients::highPass (rate, 100.0, 0.707);
            expectWithinAbsoluteError (lp.magnitudeAt (rate, 1.0), 1.0, 1.0e-3);
            expectLessThan (lp.magnitudeAt (rate, 10000.0), 0.02);
            expectLessThan (hp.magnitudeAt (rate, 1.0), 1.0e-3);
            expectWithinAbsoluteError (hp.magnitudeAt (rate, 5000.0), 1.0, 1.0e-3);
        }

        beginTest ("Biquad isleme, hesaplanan genlik yanitiyla uyusur");
        {
            Biquad filter;
            const auto c = BiquadCoefficients::peak (rate, 1000.0, 0.8, 6.0);
            filter.setCoefficients (c);

            const auto out = render ((int) rate, sine (1000.0, 0.1f), [&] (const auto& ctx)
            {
                filter.process (ctx.getOutputBlock());
            });

            // Yarim saniye sonra (gecici rejim bitti) sinus genligi ~ 0.1 * 2
            expectWithinAbsoluteError (peakOf (out, out.size() / 2), 0.1f * (float) c.magnitudeAt (rate, 1000.0), 0.002f);
        }
    }
};

//==============================================================================
class AmpModelTests final : public juce::UnitTest
{
public:
    AmpModelTests() : juce::UnitTest ("AmpModels", "Amp") {}

    void runTest() override
    {
        auto models = createAmpModels();

        beginTest ("Modeller: sonlu, sinirli ve sessiz olmayan cikis; seviye raporu");
        {
            for (auto& entry : models)
            {
                auto& model = *entry.model;
                model.prepare (stereoSpec);
                model.setControls ({});
                model.reset();

                // 110 Hz (A2), -12 dBFS: tipik bir gitar notasi seviyesi.
                const auto out = render ((int) rate, sine (110.0, 0.25f), [&] (const auto& ctx)
                {
                    model.setControls ({});
                    model.process (ctx);
                });

                const auto rms  = rmsOf (out, out.size() / 2);
                const auto peak = peakOf (out, out.size() / 2);

                expect (allFinite (out), entry.name + ": NaN/Inf");
                expectLessThan (peak, 4.0f, entry.name + ": cikis cok yuksek");
                expectGreaterThan (rms, 0.01f, entry.name + ": cikis cok dusuk");

                std::cout << "       " << entry.name.paddedRight (' ', 7)
                          << " RMS " << juce::String (juce::Decibels::gainToDecibels (rms), 1) << " dBFS"
                          << ", peak " << juce::String (juce::Decibels::gainToDecibels (peak), 1) << " dBFS\n";
            }
        }

        beginTest ("Sinyal kesilince cikis sessizlige iner (DC kalmaz)");
        {
            for (auto& entry : models)
            {
                auto& model = *entry.model;
                model.reset();

                const auto input = sine (110.0, 0.25f);
                const auto out = render ((int) rate, [&] (int n) { return n < (int) rate / 2 ? input (n) : 0.0f; },
                                         [&] (const auto& ctx) { model.process (ctx); });

                expectLessThan (peakOf (out, out.size() - 2000), 1.0e-3f, entry.name);
            }
        }

        beginTest ("Bass knob'u dusuk frekansi etkiler (Clean)");
        {
            auto& clean = *models.front().model;

            auto levelWithBass = [&] (float bass)
            {
                AmpControls controls;
                controls.bass = bass;
                clean.setControls (controls);
                clean.reset();

                const auto out = render ((int) rate / 2, sine (80.0, 0.05f), [&] (const auto& ctx) { clean.process (ctx); });
                return rmsOf (out, out.size() / 2);
            };

            expectGreaterThan (levelWithBass (10.0f), levelWithBass (0.0f) * 4.0f);
        }

        beginTest ("Ton knob'lari amp + kabinden sonra gitarin bandinda duyulur (0 -> 10 farki)");
        {
            // Gercek kullanim: power chord (E2 + B2 + E3), amp, sonra varsayilan kabin.
            // Kabin ~80 Hz altini zaten keser: Bass knob'u asil 100-300 Hz'i (gitarin
            // "govdesi"/camuru) degistirmeli, yoksa kullanici fark duymaz.
            auto chord = [] (int i)
            {
                double x = 0.0;
                for (auto f0 : { 82.4, 123.5, 164.8 })
                    for (int n = 1; n <= 12; ++n)
                        x += std::sin (juce::MathConstants<double>::twoPi * f0 * n * i / rate) / n;
                return (float) (0.25 * x / 9.0);
            };

            const auto length = TestHelpers::Aliasing::fftSize + (int) rate / 2;
            auto bandDb = [] (const std::vector<double>& power, double from, double to)
            {
                double sum = 0.0;
                for (auto k = (size_t) (from * TestHelpers::Aliasing::fftSize / rate);
                     k < (size_t) (to * TestHelpers::Aliasing::fftSize / rate); ++k)
                    sum += power[k];
                return 10.0 * std::log10 (sum + 1.0e-30);
            };

            struct Knob { const char* name; float AmpControls::* member; double from, to; double minimumDb; };
            const Knob knobs[] { { "Bass",   &AmpControls::bass,   100.0,  300.0, 15.0 },
                                 { "Mid",    &AmpControls::mid,    400.0, 1200.0, 15.0 },
                                 { "Treble", &AmpControls::treble, 2000.0, 5000.0, 10.0 } };

            for (auto& entry : models)
            {
                juce::String line;
                for (const auto& knob : knobs)
                {
                    auto band = [&] (float value)
                    {
                        AmpControls controls;
                        controls.*(knob.member) = value;
                        entry.model->setControls (controls);
                        entry.model->reset();
                        CabBlock cab;
                        cab.prepare (stereoSpec);
                        const auto out = render (length, chord, [&] (const auto& ctx)
                        {
                            entry.model->process (ctx);
                            cab.process (ctx);
                        });
                        return bandDb (TestHelpers::Aliasing::powerSpectrum (out), knob.from, knob.to);
                    };
                    const auto difference = band (10.0f) - band (0.0f);
                    line << "  " << knob.name << " " << juce::String (difference, 1) << " dB";
                    expectGreaterThan (difference, knob.minimumDb, entry.name + " " + knob.name);
                }
                std::cout << "       " << entry.name.paddedRight (' ', 7) << line << "\n";
            }
        }
    }
};

//==============================================================================
class AmpBlockTests final : public juce::UnitTest
{
public:
    AmpBlockTests() : juce::UnitTest ("AmpBlock", "Amp") {}

    void runTest() override
    {
        beginTest ("Model degisimi: fade ile, NaN yok, yeni model aktif olur");
        {
            AmpBlock amp;
            std::atomic<float> model { 0.0f };
            AmpBlock::ParameterSources sources;
            sources.model = &model;
            amp.bindParameters (sources);

            amp.prepare (stereoSpec);
            amp.reset();

            const auto input = sine (110.0, 0.25f);
            const int switchAt = (int) rate / 4;
            int samplesSeen = 0;

            const auto out = render ((int) rate / 2, input, [&] (const auto& ctx)
            {
                if (samplesSeen >= switchAt)
                    model = 3.0f; // Metal

                amp.process (ctx);
                samplesSeen += (int) ctx.getOutputBlock().getNumSamples();
            });

            // Degisim sessizken olmali: gecis bolgesinde art arda tam sifir ornekler.
            // (Calan bir sinuste dogal olarak bu kadar uzun sifir dizisi olusmaz.)
            int longestSilentRun = 0, currentRun = 0;
            for (size_t i = (size_t) switchAt; i < out.size(); ++i)
            {
                currentRun = std::abs (out[i]) < 1.0e-7f ? currentRun + 1 : 0;
                longestSilentRun = juce::jmax (longestSilentRun, currentRun);
            }

            expect (allFinite (out));
            expectEquals (amp.getActiveModelIndex(), 3);
            expectGreaterThan (longestSilentRun, 8);
            expectGreaterThan (rmsOf (out, out.size() - 4000), 0.01f); // sonra ses geri geldi
        }
    }
};

static BiquadTests biquadTests;
static AmpModelTests ampModelTests;
static AmpBlockTests ampBlockTests;
