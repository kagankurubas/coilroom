// Reverb algoritmalari (Room, Hall, Vintage) ve ReverbBlock testleri.

#include <juce_core/juce_core.h>

#include "blocks/ReverbBlock.h"
#include "reverb/ReverbAlgorithm.h"

#include <iostream>

namespace
{
    constexpr double rate = 48000.0;
    constexpr int chunk = 64;

    struct StereoSignal
    {
        std::vector<float> left, right;
    };

    // Algoritmayi (sadece wet) calistirir.
    StereoSignal renderAlgorithm (ReverbAlgorithm& algorithm, int numSamples, const std::function<float (int)>& input)
    {
        StereoSignal out { std::vector<float> ((size_t) numSamples), std::vector<float> ((size_t) numSamples) };
        std::array<float, chunk> in {};

        for (int start = 0; start < numSamples; start += chunk)
        {
            const auto length = juce::jmin (chunk, numSamples - start);
            for (int i = 0; i < length; ++i)
                in[(size_t) i] = input (start + i);
            algorithm.process (in.data(), out.left.data() + start, out.right.data() + start, length);
        }
        return out;
    }

    // Schroeder geri integrasyonu: enerji egrisinde -5 dB ile -25 dB arasi
    // egimden RT60 tahmini (T20 * 3).
    double measureRt60 (const StereoSignal& response)
    {
        const auto n = response.left.size();
        std::vector<double> energy (n + 1, 0.0);
        for (size_t i = n; i-- > 0;)
            energy[i] = energy[i + 1] + (double) response.left[i] * response.left[i] + (double) response.right[i] * response.right[i];

        auto timeAtDb = [&] (double db)
        {
            const auto threshold = energy[0] * std::pow (10.0, db / 10.0);
            for (size_t i = 0; i < n; ++i)
                if (energy[i] <= threshold)
                    return (double) i / rate;
            return (double) n / rate;
        };

        return 3.0 * (timeAtDb (-25.0) - timeAtDb (-5.0));
    }

    double correlation (const StereoSignal& s, size_t from, size_t to)
    {
        double lr = 0.0, ll = 0.0, rr = 0.0;
        for (size_t i = from; i < to; ++i)
        {
            lr += (double) s.left[i] * s.right[i];
            ll += (double) s.left[i] * s.left[i];
            rr += (double) s.right[i] * s.right[i];
        }
        return lr / std::sqrt (ll * rr + 1.0e-30);
    }

    double rmsDb (const std::vector<float>& signal, size_t from, size_t to)
    {
        double sum = 0.0;
        for (size_t i = from; i < to; ++i)
            sum += (double) signal[i] * signal[i];
        return 10.0 * std::log10 (sum / (double) (to - from) + 1.0e-30);
    }

    //==============================================================================
    struct ReverbParams
    {
        std::atomic<float> type { 1.0f }, decay { 2.0f }, preDelay { 0.0f }, tone { 16000.0f };
        std::atomic<float> lowCut { 20.0f }, mix { 100.0f }, trails { 1.0f };

        ReverbBlock::ParameterSources sources()
        {
            return { &type, &decay, &preDelay, &tone, &lowCut, &mix, &trails };
        }
    };

    void prepareBlock (ReverbBlock& block, ReverbParams& params, bool enabled = true)
    {
        block.bindParameters (params.sources());
        block.setEnabled (enabled);
        block.prepare ({ rate, (juce::uint32) chunk, 2 });
    }

    // Blogu calistirir; giris iki kanala ayni yazilir.
    StereoSignal runBlock (ReverbBlock& block, int numSamples, const std::function<float (int)>& input)
    {
        StereoSignal out { std::vector<float> ((size_t) numSamples), std::vector<float> ((size_t) numSamples) };
        juce::AudioBuffer<float> buffer (2, chunk);

        for (int start = 0; start < numSamples; start += chunk)
        {
            const auto length = juce::jmin (chunk, numSamples - start);
            for (int i = 0; i < length; ++i)
            {
                buffer.setSample (0, i, input (start + i));
                buffer.setSample (1, i, input (start + i));
            }

            auto audio = juce::dsp::AudioBlock<float> (buffer).getSubBlock (0, (size_t) length);
            block.process (juce::dsp::ProcessContextReplacing<float> (audio));

            for (int i = 0; i < length; ++i)
            {
                out.left[(size_t) (start + i)]  = buffer.getSample (0, i);
                out.right[(size_t) (start + i)] = buffer.getSample (1, i);
            }
        }
        return out;
    }

    float maxAbs (const StereoSignal& s, int from, int to)
    {
        float peak = 0.0f;
        for (int i = from; i < to; ++i)
            peak = juce::jmax (peak, std::abs (s.left[(size_t) i]), std::abs (s.right[(size_t) i]));
        return peak;
    }

    std::function<float (int)> impulseAt (int position, float amplitude = 1.0f)
    {
        return [=] (int i) { return i == position ? amplitude : 0.0f; };
    }

    std::function<float (int)> silence() { return [] (int) { return 0.0f; }; }
}

class ReverbAlgorithmTests final : public juce::UnitTest
{
public:
    ReverbAlgorithmTests() : juce::UnitTest ("Reverb algoritmalari", "Reverb") {}

    void runTest() override
    {
        beginTest ("Decay (RT60) ayara uyar, stereo genis, seviye raporu");
        {
            auto algorithms = createReverbAlgorithms();
            std::cout << "       tip       RT60 ayar  olculen   L/R korelasyon   wet seviye (gurultu)\n";

            for (auto& entry : algorithms)
            {
                auto& algorithm = *entry.algorithm;
                algorithm.prepare (rate);

                for (auto decay : { 1.0f, 4.0f })
                {
                    algorithm.setSettings ({ decay, 16000.0f });
                    algorithm.reset();

                    const auto response = renderAlgorithm (algorithm, (int) (rate * decay * 2.0), impulseAt (0));
                    const auto rt60 = measureRt60 (response);
                    const auto corr = correlation (response, (size_t) (0.05 * rate), response.left.size());

                    // Ayni seviyede gurultu giris -> wet seviyesi (tipler arasi denge).
                    algorithm.setSettings ({ 2.5f, 16000.0f });
                    algorithm.reset();
                    juce::Random random (11);
                    const auto noise = renderAlgorithm (algorithm, (int) (4.0 * rate), [&] (int) { return 0.1f * (random.nextFloat() * 2.0f - 1.0f); });
                    const auto inputDb = 10.0 * std::log10 (0.01 / 3.0);
                    const auto wetDb = rmsDb (noise.left, (size_t) (2.0 * rate), noise.left.size()) - inputDb;

                    std::cout << "       " << entry.name.paddedRight (' ', 9)
                              << juce::String (decay, 1).paddedLeft (' ', 6) << " s"
                              << juce::String (rt60, 2).paddedLeft (' ', 9) << " s"
                              << juce::String (corr, 2).paddedLeft (' ', 14)
                              << juce::String (wetDb, 1).paddedLeft (' ', 16) << " dB\n";

                    expectWithinAbsoluteError (rt60 / decay, 1.0, 0.35, entry.name + " RT60 " + juce::String (decay));
                    expectLessThan (std::abs (corr), 0.5, entry.name + " L/R korelasyon");
                    expectWithinAbsoluteError (wetDb, 0.0, 1.0, entry.name + " wet seviye"); // tip degisince seviye ziplamasin
                }
            }
        }

        beginTest ("Kararlilik: en uzun decay + surekli gurultu, cikis sonlu ve sinirli");
        {
            auto algorithms = createReverbAlgorithms();
            for (auto& entry : algorithms)
            {
                auto& algorithm = *entry.algorithm;
                algorithm.prepare (rate);
                algorithm.setSettings ({ 20.0f, 16000.0f });
                algorithm.reset();

                juce::Random random (5);
                const auto out = renderAlgorithm (algorithm, (int) (10.0 * rate), [&] (int) { return random.nextFloat() * 2.0f - 1.0f; });

                bool finite = true;
                float peak = 0.0f;
                for (size_t i = 0; i < out.left.size(); ++i)
                {
                    finite = finite && std::isfinite (out.left[i]) && std::isfinite (out.right[i]);
                    peak = juce::jmax (peak, std::abs (out.left[i]), std::abs (out.right[i]));
                }
                expect (finite, entry.name);
                expectLessThan (peak, 20.0f, entry.name);
            }
        }
    }
};

class ReverbBlockTests final : public juce::UnitTest
{
public:
    ReverbBlockTests() : juce::UnitTest ("ReverbBlock", "Reverb") {}

    void runTest() override
    {
        const auto second = (int) rate;

        beginTest ("Pre-delay: wet, pre-delay suresinden once gelmez");
        {
            for (int type = 0; type < 3; ++type)
            {
                ReverbParams params;
                params.type = (float) type;
                params.preDelay = 100.0f;
                ReverbBlock block;
                prepareBlock (block, params);

                const auto out = runBlock (block, second / 2, impulseAt (0));
                expectLessThan (maxAbs (out, 1, (int) (0.099 * rate)), 1.0e-6f, "tip " + juce::String (type));
                expectGreaterThan (maxAbs (out, (int) (0.1 * rate), second / 2), 1.0e-3f, "tip " + juce::String (type));
            }
        }

        beginTest ("Mix 0: giris aynen gecer");
        {
            ReverbParams params;
            params.mix = 0.0f;
            ReverbBlock block;
            prepareBlock (block, params);

            juce::Random random (2);
            std::vector<float> input ((size_t) second);
            for (auto& x : input)
                x = random.nextFloat() - 0.5f;

            const auto out = runBlock (block, second, [&] (int i) { return input[(size_t) i]; });
            float difference = 0.0f;
            for (int i = 0; i < second; ++i)
                difference = juce::jmax (difference, std::abs (out.left[(size_t) i] - input[(size_t) i]));
            expectEquals (difference, 0.0f);
        }

        beginTest ("Trails acik: kapatinca kuyruk devam eder, yeni sinyal reverb'e girmez");
        {
            ReverbParams params;
            ReverbBlock block;
            prepareBlock (block, params);

            runBlock (block, second / 10, impulseAt (0));
            block.setEnabled (false);

            // Kuyruk suruyor:
            const auto tail = runBlock (block, second / 2, silence());
            expectGreaterThan (maxAbs (tail, 0, second / 2), 1.0e-3f);

            // Kuyruk bitene kadar bekle, sonra darbe ver: sadece dry gecmeli.
            runBlock (block, 6 * second, silence());
            const auto later = runBlock (block, second, impulseAt (100));
            expectWithinAbsoluteError (later.left[100], 1.0f, 1.0e-6f);
            expectLessThan (maxAbs (later, 101, second), 1.0e-6f);
            expect (block.isIdle());
        }

        beginTest ("Trails kapali: kapatinca kuyruk ~50 ms icinde kesilir");
        {
            ReverbParams params;
            params.trails = 0.0f;
            params.decay = 10.0f;
            ReverbBlock block;
            prepareBlock (block, params);

            runBlock (block, second / 5, impulseAt (0));
            block.setEnabled (false);
            const auto out = runBlock (block, second / 2, silence());
            expectLessThan (maxAbs (out, (int) (0.06 * rate), second / 2), 1.0e-5f);
        }

        beginTest ("Bastan kapali blok: hic islem yapmaz (bosta)");
        {
            ReverbParams params;
            ReverbBlock block;
            prepareBlock (block, params, false);
            expect (block.isIdle());

            const auto out = runBlock (block, second / 10, impulseAt (10, 0.5f));
            expectEquals (out.left[10], 0.5f);
            expectLessThan (maxAbs (out, 11, second / 10), 1.0e-9f);
        }

        beginTest ("Calisirken tip degisimi: sonlu, yeni tip aktif, dry kesilmez");
        {
            ReverbParams params;
            params.type = 0.0f;
            ReverbBlock block;
            prepareBlock (block, params);

            const auto sine = [] (int i) { return 0.3f * (float) std::sin (juce::MathConstants<double>::twoPi * 220.0 * i / rate); };
            runBlock (block, second / 2, sine);

            params.type = 2.0f;
            params.mix = 0.0f; // sadece dry: degisim sirasinda dry kesintisiz mi?
            const auto out = runBlock (block, second / 2, [&] (int i) { return sine (i + second / 2); });

            expectEquals (block.getActiveType(), 2);
            float difference = 0.0f;
            for (int i = (int) (0.1 * rate); i < second / 2; ++i)
                difference = juce::jmax (difference, std::abs (out.left[(size_t) i] - sine (i + second / 2)));
            expectLessThan (difference, 1.0e-5f);
        }
    }
};

static ReverbAlgorithmTests reverbAlgorithmTests;
static ReverbBlockTests reverbBlockTests;
