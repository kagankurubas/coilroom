// Sample rate ve buffer boyutu dayanikliligi.
//
// Diger testler cogunlukla 48 kHz / 64 ile calisir. DAW'lar 44.1-192 kHz ve
// 32-2048 arasi buffer kullanabilir, ayrica her cagrida farkli boyutta buffer
// gonderebilir. Bu testler tum zinciri bu kosullarda calistirir ve:
//   - cikisin sonlu/sinirli oldugunu,
//   - buffer boyutunun sonucu degistirmedigini,
//   - sample rate degisince tonun, delay suresinin ve reverb sonumunun
//     ayni kaldigini,
//   - calisirken yeniden prepare (rate degisimi) sonrasi eski state kalmadigini
// dogrular.

#include <iostream>

#include "RenderCore.h"
#include "TestHelpers.h"
#include "amp/AmpModel.h"

namespace
{
    void report (const juce::String& line) { std::cout << "       " << line << "\n"; }

    // Zincir + parametreler; sadece istenen bloklar acik.
    struct Rig
    {
        explicit Rig (const juce::StringArray& enabledBlocks = {}, bool enableAll = enabledBlocksDefault)
            : chain (TestHelpers::makeDefaultBlocks()), host (chain)
        {
            if (! enableAll)
                for (const auto& id : chain.getBlockIds())
                    host.set (id + "_enabled", enabledBlocks.contains (id) ? 1.0f : 0.0f);
        }

        static constexpr bool enabledBlocksDefault = false;

        // Mono giris -> stereo cikis, her cagri 'sizes' sirasiyla (dongusel) boyutta.
        juce::AudioBuffer<float> render (const std::vector<float>& input, double rate, int maxBlock,
                                         const std::vector<int>& sizes = {})
        {
            chain.prepare (rate, maxBlock);
            return renderPrepared (input, maxBlock, sizes);
        }

        juce::AudioBuffer<float> renderPrepared (const std::vector<float>& input, int maxBlock,
                                                 const std::vector<int>& sizes = {})
        {
            juce::AudioBuffer<float> output (2, (int) input.size());
            juce::AudioBuffer<float> buffer (2, maxBlock);
            size_t call = 0;

            for (int start = 0; start < (int) input.size();)
            {
                const auto wanted = sizes.empty() ? maxBlock : sizes[call++ % sizes.size()];
                const auto length = juce::jmin (wanted, (int) input.size() - start);

                buffer.setSize (2, length, false, false, true); // kapasite maxBlock: allocation yok
                buffer.clear();
                for (int i = 0; i < length; ++i)
                    buffer.setSample (0, i, input[(size_t) (start + i)]);

                chain.process (buffer);

                for (int ch = 0; ch < 2; ++ch)
                    output.copyFrom (ch, start, buffer, ch, 0, length);
                start += length;
            }
            return output;
        }

        EffectChain chain;
        TestHelpers::ParameterHost host;
    };

    // Mizrapla calinan A2 notasi (6 armonik, sonumlenen), tepe ~ -12 dBFS.
    std::vector<float> pluck (double rate, double seconds, double startSeconds = 0.0)
    {
        std::vector<float> signal ((size_t) (seconds * rate), 0.0f);
        for (size_t i = (size_t) (startSeconds * rate); i < signal.size(); ++i)
        {
            const auto t = (double) i / rate - startSeconds;
            double v = 0.0;
            for (int h = 1; h <= 6; ++h)
                v += std::sin (juce::MathConstants<double>::twoPi * 110.0 * h * t) / h;
            signal[i] = (float) (0.13 * v * std::exp (-2.5 * t));
        }
        return signal;
    }

    std::vector<float> impulse (double rate, double seconds)
    {
        std::vector<float> signal ((size_t) (seconds * rate), 0.0f);
        signal[(size_t) (0.01 * rate)] = 0.5f;
        return signal;
    }

    juce::AudioBuffer<float> channel0 (const juce::AudioBuffer<float>& stereo)
    {
        juce::AudioBuffer<float> mono (1, stereo.getNumSamples());
        mono.copyFrom (0, 0, stereo, 0, 0, stereo.getNumSamples());
        return mono;
    }

    float maxDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
    {
        float result = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < a.getNumSamples(); ++i)
                result = juce::jmax (result, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
        return result;
    }

    // 1 kHz bandinda (bandpass, Q 1.4 ~ 1 oktav) Schroeder geri entegrasyonu,
    // -5..-25 dB arasindan RT60. Genis bant olcum yaniltir: darbe 96 kHz'de
    // 24 kHz ustunde de enerji tasir ve damping onu hizla soner.
    double rt60 (const juce::AudioBuffer<float>& audio, double rate)
    {
        std::vector<double> band ((size_t) audio.getNumSamples(), 0.0);
        for (int ch = 0; ch < 2; ++ch)
        {
            juce::dsp::IIR::Filter<float> filter (juce::dsp::IIR::Coefficients<float>::makeBandPass (rate, 1000.0f, 1.4f));
            for (int i = 0; i < audio.getNumSamples(); ++i)
                band[(size_t) i] += juce::square ((double) filter.processSample (audio.getSample (ch, i)));
        }

        std::vector<double> energy ((size_t) audio.getNumSamples() + 1, 0.0);
        for (int i = audio.getNumSamples() - 1; i >= 0; --i)
            energy[(size_t) i] = energy[(size_t) i + 1] + band[(size_t) i];

        const auto total = energy.front();
        int at5 = -1, at25 = -1;
        for (int i = 0; i < audio.getNumSamples(); ++i)
        {
            const auto db = 10.0 * std::log10 (juce::jmax (energy[(size_t) i] / total, 1.0e-30));
            if (at5 < 0 && db <= -5.0)  at5 = i;
            if (at25 < 0 && db <= -25.0) { at25 = i; break; }
        }
        return at5 < 0 || at25 < 0 ? 0.0 : 3.0 * (at25 - at5) / rate;
    }

    const std::vector<double> rates { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 };
}

class RobustnessTests final : public juce::UnitTest
{
public:
    RobustnessTests() : juce::UnitTest ("Dayaniklilik", "Robustness") {}

    void runTest() override
    {
        beginTest ("Tum zincir (her blok acik): 44.1-192 kHz x 32-2048 buffer, cikis sonlu, sinirli, sessiz degil");
        {
            for (auto rate : rates)
            {
                // Nota + ardindan tam seviye gurultu patlamasi + sessizlik.
                auto input = pluck (rate, 1.2);
                juce::Random random (1);
                for (size_t i = (size_t) (0.5 * rate); i < (size_t) (0.6 * rate); ++i)
                    input[i] = random.nextFloat() * 2.0f - 1.0f;
                for (size_t i = (size_t) (0.6 * rate); i < input.size(); ++i)
                    input[i] = 0.0f;

                for (int block : { 32, 64, 128, 256, 512, 1024, 2048 })
                {
                    Rig rig ({}, true);
                    const auto out = rig.render (input, rate, block);
                    const auto label = juce::String (rate / 1000.0, 1) + " kHz / " + juce::String (block);

                    bool finite = true;
                    float peak = 0.0f;
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < out.getNumSamples(); ++i)
                        {
                            finite = finite && std::isfinite (out.getSample (ch, i));
                            peak = juce::jmax (peak, std::abs (out.getSample (ch, i)));
                        }

                    expect (finite, "sonlu: " + label);
                    expectLessThan (peak, 10.0f, "sinirli: " + label);
                    expectGreaterThan (out.getRMSLevel (0, 0, (int) (0.5 * rate)), 1.0e-4f, "sessiz degil: " + label);
                }
            }
        }

        beginTest ("Host her cagrida farkli boyutta buffer gonderirse sonuc ayni");
        {
            juce::Random random (7);
            for (auto rate : { 48000.0, 96000.0 })
            {
                std::vector<int> sizes;
                for (int i = 0; i < 997; ++i)
                    sizes.push_back (1 + random.nextInt (512));

                const auto input = pluck (rate, 0.8);
                Rig fixed ({}, true), varying ({}, true);
                const auto a = fixed.render (input, rate, 512);
                const auto b = varying.render (input, rate, 512, sizes);

                const auto difference = maxDifference (a, b);
                report ("" + juce::String (rate / 1000.0, 1) + " kHz: en buyuk fark "
                            + juce::String (juce::Decibels::gainToDecibels (difference, -200.0f), 1) + " dBFS");
                expectLessThan (difference, 1.0e-3f, juce::String (rate) + " Hz");
            }
        }

        beginTest ("Sample rate degisince ton ayni (48 kHz'e gore RMS +-0.5 dB, 80 Hz-6 kHz bantlari +-1 dB)");
        {
            struct Case { juce::String name; juce::StringArray blocks; std::vector<std::pair<juce::String, float>> values; };
            std::vector<Case> cases;

            const auto models = createAmpModels();
            for (int m = 0; m < (int) models.size(); ++m)
                cases.push_back ({ "Amp " + models[(size_t) m].name + " + cab", { "amp", "cab" }, { { "amp_model", (float) m } } });
            for (auto [type, typeName] : { std::pair { 0, "Overdrive" }, { 1, "Distortion" }, { 2, "Boost" } })
                cases.push_back ({ juce::String ("Drive ") + typeName, { "drive" }, { { "drive_type", (float) type } } });
            cases.push_back ({ "EQ (+6/-6/+6)", { "eq" }, { { "eq_low_gain", 6.0f }, { "eq_mid_gain", -6.0f }, { "eq_high_gain", 6.0f } } });

            report ("durum                    rate     RMS fark  en buyuk bant farki");
            for (const auto& c : cases)
            {
                auto analyse = [&] (double rate)
                {
                    Rig rig (c.blocks);
                    for (const auto& [id, value] : c.values)
                        rig.host.set (id, value);
                    return OfflineRender::analyse (channel0 (rig.render (pluck (rate, 1.0), rate, 64)), rate);
                };

                const auto reference = analyse (48000.0);
                for (auto rate : { 44100.0, 88200.0, 96000.0 })
                {
                    const auto a = analyse (rate);
                    double worstBand = 0.0;
                    for (size_t b = 0; b < a.bands.size(); ++b)
                        if (a.bands[b].lowHz >= 80.0 && a.bands[b].highHz <= 6000.0 && reference.bands[b].relativeDb > -40.0)
                            worstBand = juce::jmax (worstBand, std::abs (a.bands[b].relativeDb - reference.bands[b].relativeDb));

                    const auto rmsDifference = a.rmsDb - reference.rmsDb;
                    report ("" + c.name.paddedRight (' ', 24) + juce::String (rate / 1000.0, 1).paddedLeft (' ', 6)
                                + juce::String (rmsDifference, 2).paddedLeft (' ', 10) + juce::String (worstBand, 2).paddedLeft (' ', 10));

                    expectLessThan (std::abs (rmsDifference), 0.5, c.name + " RMS @ " + juce::String (rate));
                    expectLessThan (worstBand, 1.0, c.name + " bantlar @ " + juce::String (rate));
                }
            }
        }

        beginTest ("Delay: yanki suresi ms cinsinden ayni (sample rate'ten bagimsiz)");
        {
            for (auto rate : rates)
            {
                Rig rig ({ "delay" });
                rig.host.set ("delay_time", 300.0f);
                rig.host.set ("delay_feedback", 0.0f);
                rig.host.set ("delay_mix", 50.0f);
                const auto out = rig.render (impulse (rate, 0.5), rate, 64);

                // Kuru darbeden 50 ms sonrasindan itibaren en buyuk tepe = yanki.
                int echoAt = 0;
                float best = 0.0f;
                for (int i = (int) (0.06 * rate); i < out.getNumSamples(); ++i)
                {
                    const auto v = std::abs (out.getSample (0, i)) + std::abs (out.getSample (1, i));
                    if (v > best) { best = v; echoAt = i; }
                }

                const auto echoMs = (echoAt - 0.01 * rate) * 1000.0 / rate;
                expectWithinAbsoluteError (echoMs, 300.0, 1.0, juce::String (rate) + " Hz");
            }
        }

        beginTest ("Reverb: 1 kHz bandinda sonum suresi (RT60) 48 kHz'e gore +-10% icinde");
        {
            for (int type = 0; type < 3; ++type)
            {
                auto measure = [&] (double rate)
                {
                    Rig rig ({ "reverb" });
                    rig.host.set ("reverb_type", (float) type);
                    rig.host.set ("reverb_decay", 1.0f);
                    rig.host.set ("reverb_predelay", 0.0f);
                    rig.host.set ("reverb_mix", 100.0f);
                    return rt60 (rig.render (impulse (rate, 1.6), rate, 256), rate);
                };

                const auto reference = measure (48000.0);
                expectGreaterThan (reference, 0.1, "tip " + juce::String (type));
                for (auto rate : { 44100.0, 96000.0 })
                {
                    const auto value = measure (rate);
                    report ("reverb tipi " + juce::String (type) + " @ " + juce::String (rate / 1000.0, 1) + " kHz: RT60 "
                                + juce::String (value, 2) + " s (48 kHz: " + juce::String (reference, 2) + " s)");
                    expectWithinAbsoluteError (value / reference, 1.0, 0.10, "tip " + juce::String (type) + " @ " + juce::String (rate));
                }
            }
        }

        beginTest ("Calisirken yeniden prepare (48 -> 96 -> 44.1 kHz): eski state kalmaz, taze zincirle ayni");
        {
            Rig used ({}, true);
            used.render (pluck (48000.0, 0.5), 48000.0, 64);  // reverb/delay kuyrugu dolu
            used.render (pluck (96000.0, 0.3), 96000.0, 512); // calisirken rate degisimi

            const auto input = pluck (44100.0, 0.6, 0.1);     // once 0.1 sn sessizlik
            const auto a = used.render (input, 44100.0, 128);
            Rig fresh ({}, true);
            const auto b = fresh.render (input, 44100.0, 128);

            float before = 0.0f; // nota baslamadan once: eski kuyruktan hicbir sey duyulmamali
            for (int ch = 0; ch < 2; ++ch)
                before = juce::jmax (before, a.getMagnitude (ch, 0, (int) (0.1 * 44100.0)));

            expectLessThan (before, 1.0e-6f, "eski kuyruk");
            expectLessThan (maxDifference (a, b), 1.0e-3f, "taze zincirle ayni");
        }
    }
};

static RobustnessTests robustnessTests;
