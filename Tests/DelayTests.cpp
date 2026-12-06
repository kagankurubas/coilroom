// DelayBuffer, EchoDelay (DelayBlock uzerinden) ve zincirle trails testleri.

#include <juce_core/juce_core.h>

#include "blocks/DelayBlock.h"
#include "chain/EffectChain.h"
#include "dsp/Biquad.h"
#include "dsp/DelayBuffer.h"

namespace
{
    constexpr double rate = 48000.0;
    constexpr int blockSize = 64;

    // Testte parametre degerlerini tutan atomic'ler (APVTS yerine).
    struct DelayParams
    {
        std::atomic<float> timeMs { 100.0f }, feedback { 0.0f }, mix { 100.0f };
        std::atomic<float> lowCut { 20.0f }, highCut { 20000.0f }, pingPong { 0.0f }, trails { 1.0f };

        DelayBlock::ParameterSources sources()
        {
            return { &timeMs, &feedback, &mix, &lowCut, &highCut, &pingPong, &trails };
        }
    };

    void prepareBlock (DelayBlock& block, DelayParams& params, bool enabled = true)
    {
        block.bindParameters (params.sources());
        block.setEnabled (enabled);
        block.prepare ({ rate, (juce::uint32) blockSize, 2 });
        block.reset();
    }

    // Sinyali blok blok isler; input(i) kanal 0 ve 1'e (stereo) yazilir.
    template <typename Input>
    juce::AudioBuffer<float> run (DelayBlock& block, int numSamples, Input&& input)
    {
        juce::AudioBuffer<float> out (2, numSamples);
        juce::AudioBuffer<float> scratch (2, blockSize);

        for (int start = 0; start < numSamples; start += blockSize)
        {
            const auto length = juce::jmin (blockSize, numSamples - start);
            for (int i = 0; i < length; ++i)
            {
                const auto x = input (start + i);
                scratch.setSample (0, i, x);
                scratch.setSample (1, i, x);
            }

            auto audio = juce::dsp::AudioBlock<float> (scratch).getSubBlock (0, (size_t) length);
            block.process (juce::dsp::ProcessContextReplacing<float> (audio));

            for (int channel = 0; channel < 2; ++channel)
                out.copyFrom (channel, start, scratch, channel, 0, length);
        }

        return out;
    }

    // Kucuk darbe: feedback yolundaki tanh lineer bolgede kalir.
    auto impulse (float amplitude = 0.2f) { return [amplitude] (int i) { return i == 0 ? amplitude : 0.0f; }; }
    auto silence() { return [] (int) { return 0.0f; }; }

    // [from, to) araligindaki en buyuk mutlak deger ve yeri.
    std::pair<int, float> peakIn (const juce::AudioBuffer<float>& buffer, int channel, int from, int to)
    {
        int index = from;
        float peak = 0.0f;
        for (int i = from; i < juce::jmin (to, buffer.getNumSamples()); ++i)
            if (std::abs (buffer.getSample (channel, i)) > peak)
            {
                peak = std::abs (buffer.getSample (channel, i));
                index = i;
            }
        return { index, peak };
    }

    // Delay'in ton filtreleri (low cut 20 Hz + high cut 20 kHz) tek darbeyi
    // birkac ornege yayar; 48 kHz'de 20 kHz LPF Nyquist'e cok yakin oldugundan
    // tepe ~0.69'a iner. Seviye beklentisi icin ayni filtrelerin darbe tepesi.
    float filteredImpulsePeak()
    {
        Biquad lowCut, highCut;
        lowCut.setCoefficients  (BiquadCoefficients::highPass (rate, 20.0, 0.707));
        highCut.setCoefficients (BiquadCoefficients::lowPass  (rate, 20000.0, 0.707));

        float peak = 0.0f;
        for (int i = 0; i < 64; ++i)
            peak = juce::jmax (peak, std::abs (highCut.processSample (0, lowCut.processSample (0, i == 0 ? 1.0f : 0.0f))));
        return peak;
    }

    float maxAbs (const juce::AudioBuffer<float>& buffer, int channel, int from, int to)
    {
        return peakIn (buffer, channel, from, to).second;
    }
}

class DelayBufferTests final : public juce::UnitTest
{
public:
    DelayBufferTests() : juce::UnitTest ("DelayBuffer", "Delay") {}

    void runTest() override
    {
        beginTest ("Tam sayi gecikme: ornek tam d ornek sonra okunur");
        {
            DelayBuffer buffer;
            buffer.prepare (1, 100);

            for (int n = 0; n < 50; ++n)
            {
                const auto y = buffer.read (0, 10.0f);
                buffer.write (0, (float) n);
                buffer.advance();

                if (n >= 10)
                    expectWithinAbsoluteError (y, (float) (n - 10), 1.0e-5f);
            }
        }

        beginTest ("Kesirli gecikme: dogrusal sinyalde tam ara deger");
        {
            DelayBuffer buffer;
            buffer.prepare (1, 100);

            for (int n = 0; n < 50; ++n)
            {
                const auto y = buffer.read (0, 10.25f);
                buffer.write (0, (float) n);
                buffer.advance();

                if (n >= 12)
                    expectWithinAbsoluteError (y, (float) n - 10.25f, 1.0e-4f);
            }
        }
    }
};

class EchoDelayTests final : public juce::UnitTest
{
public:
    EchoDelayTests() : juce::UnitTest ("EchoDelay", "Delay") {}

    void runTest() override
    {
        const auto delaySamples = (int) (0.1 * rate); // 100 ms

        beginTest ("Yanki dogru zamanda ve mix seviyesinde gelir, dry degismez");
        {
            DelayParams params;
            params.mix = 50.0f;
            DelayBlock block;
            prepareBlock (block, params);

            const auto out = run (block, 3 * delaySamples, impulse());

            expectWithinAbsoluteError (out.getSample (0, 0), 0.2f, 1.0e-5f); // dry
            const auto [index, peak] = peakIn (out, 0, 10, 2 * delaySamples);
            expect (std::abs (index - delaySamples) <= 2, "yanki " + juce::String (index) + ". ornekte");
            expectWithinAbsoluteError (peak, 0.1f * filteredImpulsePeak(), 0.002f); // 0.2 * mix 0.5
            expectLessThan (maxAbs (out, 0, delaySamples + 50, 3 * delaySamples), 0.002f); // feedback 0: tek yanki
        }

        beginTest ("Feedback: her tekrar bir oncekinin feedback kati");
        {
            DelayParams params;
            params.feedback = 50.0f;
            DelayBlock block;
            prepareBlock (block, params);

            const auto out = run (block, 4 * delaySamples, impulse());
            const auto first  = peakIn (out, 0, delaySamples - 20, delaySamples + 20).second;
            const auto second = peakIn (out, 0, 2 * delaySamples - 20, 2 * delaySamples + 20).second;
            const auto third  = peakIn (out, 0, 3 * delaySamples - 20, 3 * delaySamples + 20).second;

            expectWithinAbsoluteError (second / first, 0.5f, 0.05f);
            expectWithinAbsoluteError (third / second, 0.5f, 0.05f);
        }

        beginTest ("Ping-pong: yankilar sol ve sag arasinda gider gelir");
        {
            DelayParams params;
            params.feedback = 50.0f;
            params.pingPong = 1.0f;
            DelayBlock block;
            prepareBlock (block, params);

            const auto out = run (block, 3 * delaySamples, impulse());
            auto around = [&] (int channel, int n) { return maxAbs (out, channel, n * delaySamples - 20, n * delaySamples + 20); };

            expectGreaterThan (around (0, 1), 0.12f);  // 1. yanki solda
            expectLessThan    (around (1, 1), 0.001f);
            expectLessThan    (around (0, 2), 0.001f); // 2. yanki sagda
            expectGreaterThan (around (1, 2), 0.05f);
        }

        beginTest ("Yuksek feedback + yuksek giris: cikis sonlu ve sinirli");
        {
            DelayParams params;
            params.feedback = 95.0f;
            params.timeMs = 20.0f;
            DelayBlock block;
            prepareBlock (block, params);

            juce::Random random (42);
            const auto out = run (block, (int) (5.0 * rate), [&] (int) { return random.nextFloat() * 2.0f - 1.0f; });

            auto finite = true;
            for (int i = 0; i < out.getNumSamples(); ++i)
                finite = finite && std::isfinite (out.getSample (0, i));
            expect (finite);
            expectLessThan (maxAbs (out, 0, 0, out.getNumSamples()), 30.0f);
        }

        beginTest ("Sure degisimi: tik yok, yeni sureye oturur");
        {
            DelayParams params;
            params.mix = 100.0f;
            DelayBlock block;
            prepareBlock (block, params);

            const auto sine = [] (int i) { return 0.5f * (float) std::sin (juce::MathConstants<double>::twoPi * 200.0 * i / rate); };
            run (block, delaySamples * 2, sine);

            params.timeMs = 600.0f; // buyuk sicrama
            const auto out = run (block, (int) (2.0 * rate), [&] (int i) { return sine (i + delaySamples * 2); });

            float maxStep = 0.0f;
            for (int i = 1; i < out.getNumSamples(); ++i)
                maxStep = juce::jmax (maxStep, std::abs (out.getSample (0, i) - out.getSample (0, i - 1)));

            // dry + yanki, yanki en fazla 1.5x hizda: adim < ~0.035; tik bundan cok buyuk olurdu.
            expectLessThan (maxStep, 0.06f);

            // Sonra: hattaki sinus yankisini bosalt, tek darbe 600 ms'de yankilanmali.
            run (block, (int) (0.7 * rate), silence());
            const auto later = run (block, (int) (0.7 * rate), impulse (1.0f));
            const auto [index, peak] = peakIn (later, 0, 1000, later.getNumSamples());
            expect (std::abs (index - (int) (0.6 * rate)) <= 3, "yanki " + juce::String (index) + ". ornekte");
            juce::ignoreUnused (peak);
        }
    }
};

class DelayBypassTests final : public juce::UnitTest
{
public:
    DelayBypassTests() : juce::UnitTest ("DelayBlock bypass", "Delay") {}

    void runTest() override
    {
        const auto delaySamples = (int) (0.1 * rate);

        beginTest ("Trails acik: kapatinca mevcut yankilar devam eder, yeni sinyal yankilanmaz");
        {
            DelayParams params;
            params.feedback = 50.0f;
            DelayBlock block;
            prepareBlock (block, params);

            run (block, delaySamples / 2, impulse()); // darbe girdi, yankisi yolda
            block.setEnabled (false);

            // 1 sn sonra da darbe ver: yankisi OLMAMALI.
            const auto out = run (block, 2 * (int) rate, [&] (int i) { return i == (int) rate ? 1.0f : 0.0f; });

            expectGreaterThan (maxAbs (out, 0, delaySamples / 2 - 20, delaySamples / 2 + 20), 0.12f); // 1. yanki
            expectGreaterThan (maxAbs (out, 0, delaySamples + delaySamples / 2 - 20, delaySamples + delaySamples / 2 + 20), 0.05f);

            expectWithinAbsoluteError (out.getSample (0, (int) rate), 1.0f, 1.0e-4f); // dry gecer
            expectLessThan (maxAbs (out, 0, (int) rate + 100, (int) rate + 2 * delaySamples), 0.001f);
        }

        beginTest ("Trails kapali: kapatinca yankilar ~50 ms icinde kesilir");
        {
            DelayParams params;
            params.feedback = 80.0f;
            params.trails = 0.0f;
            DelayBlock block;
            prepareBlock (block, params);

            run (block, delaySamples / 2, impulse());
            block.setEnabled (false);

            const auto out = run (block, (int) (0.5 * rate), silence());
            expectLessThan (maxAbs (out, 0, (int) (0.06 * rate), out.getNumSamples()), 1.0e-4f);
        }

        beginTest ("Kuyruk bitince idle: giris aynen gecer; tekrar acinca eski yanki yok");
        {
            DelayParams params;
            params.feedback = 30.0f;
            DelayBlock block;
            prepareBlock (block, params);

            run (block, blockSize, impulse());
            block.setEnabled (false);
            run (block, (int) (3.0 * rate), silence());
            expect (block.isIdle());

            juce::Random random (7);
            juce::AudioBuffer<float> input (2, blockSize);
            for (int i = 0; i < blockSize; ++i)
                input.setSample (0, i, random.nextFloat() - 0.5f);
            input.copyFrom (1, 0, input, 0, 0, blockSize);

            auto copy = input;
            juce::dsp::AudioBlock<float> audio (copy);
            block.process (juce::dsp::ProcessContextReplacing<float> (audio));

            float difference = 0.0f;
            for (int i = 0; i < blockSize; ++i)
                difference = juce::jmax (difference, std::abs (copy.getSample (0, i) - input.getSample (0, i)));
            expectEquals (difference, 0.0f);

            block.setEnabled (true);
            const auto out = run (block, 2 * delaySamples, silence());
            expectEquals (maxAbs (out, 0, 0, out.getNumSamples()), 0.0f);
        }

        beginTest ("Zincirde: kapali delay'in kuyrugu zincir bypass'inda kesilmez");
        {
            DelayParams params;
            params.feedback = 50.0f;

            EffectChain::BlockList blocks;
            auto delayBlock = std::make_unique<DelayBlock>();
            delayBlock->bindParameters (params.sources());
            blocks.push_back (std::move (delayBlock));

            EffectChain chain (std::move (blocks));
            std::atomic<float> enabled { 1.0f };
            chain.bindEnabledFlag (0, &enabled);
            chain.prepare (rate, blockSize);

            juce::AudioBuffer<float> buffer (2, blockSize);
            juce::Array<float> left;

            for (int start = 0; start < 3 * delaySamples; start += blockSize)
            {
                buffer.clear();
                if (start == 0)
                    buffer.setSample (0, 0, 0.2f);
                if (start >= delaySamples / 2)
                    enabled = 0.0f;

                chain.process (buffer);
                for (int i = 0; i < blockSize; ++i)
                    left.add (buffer.getSample (0, i));
            }

            float secondEcho = 0.0f;
            for (int i = 2 * delaySamples - 20; i < 2 * delaySamples + 20; ++i)
                secondEcho = juce::jmax (secondEcho, std::abs (left[i]));
            expectGreaterThan (secondEcho, 0.05f);
        }
    }
};

static DelayBufferTests delayBufferTests;
static EchoDelayTests echoDelayTests;
static DelayBypassTests delayBypassTests;
