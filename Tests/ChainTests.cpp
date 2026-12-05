// EffectChain ve ChainOrder icin unit test'ler (JUCE UnitTest).
// Calistirma: ctest --preset debug  ya da  MultiFXTests.exe

#include <juce_core/juce_core.h>

#include "chain/ChainOrder.h"
#include "chain/EffectChain.h"

namespace
{
    constexpr double testSampleRate = 48000.0;

    // Sirayi test edebilmek icin degismeli olmayan iki islem:
    // [x2, +1] -> 1*2+1 = 3   ama   [+1, x2] -> (1+1)*2 = 4
    struct ScaleBlock final : EffectBlock
    {
        explicit ScaleBlock (float f) : EffectBlock ("scale", "Scale"), factor (f) {}
        void prepare (const juce::dsp::ProcessSpec&) override {}
        void reset() noexcept override { ++resetCalls; }
        void process (const juce::dsp::ProcessContextReplacing<float>& c) noexcept override
        {
            ++processCalls;
            c.getOutputBlock().multiplyBy (factor);
        }
        float factor;
        int processCalls = 0, resetCalls = 0;
    };

    struct OffsetBlock final : EffectBlock
    {
        explicit OffsetBlock (float o) : EffectBlock ("offset", "Offset"), offset (o) {}
        void prepare (const juce::dsp::ProcessSpec&) override {}
        void reset() noexcept override {}
        void process (const juce::dsp::ProcessContextReplacing<float>& c) noexcept override
        {
            c.getOutputBlock().add (offset);
        }
        float offset;
    };

    // Stereo'ya acan blok: sag kanali ters cevirir.
    struct StereoBlock final : EffectBlock
    {
        StereoBlock() : EffectBlock ("stereo", "Stereo") {}
        void prepare (const juce::dsp::ProcessSpec&) override {}
        void reset() noexcept override {}
        bool producesStereo() const noexcept override { return true; }
        void process (const juce::dsp::ProcessContextReplacing<float>& c) noexcept override
        {
            auto& block = c.getOutputBlock();
            if (block.getNumChannels() > 1)
                block.getSingleChannelBlock (1).multiplyBy (-1.0f);
        }
    };

    // Her block'ta kanal 0'i sabit 1.0 ile doldurup zinciri calistirir;
    // ardisik ciktilari (kanal 0) toplar.
    struct Runner
    {
        Runner (EffectChain& c, int blockSize) : chain (c), buffer (2, blockSize) {}

        void run (int numBlocks)
        {
            for (int b = 0; b < numBlocks; ++b)
            {
                buffer.clear();
                juce::FloatVectorOperations::fill (buffer.getWritePointer (0), 1.0f, buffer.getNumSamples());
                chain.process (buffer);

                for (int i = 0; i < buffer.getNumSamples(); ++i)
                    output.add (buffer.getSample (0, i));
            }
        }

        float last() const { return output.getLast(); }

        float maxStep() const
        {
            float result = 0.0f;
            for (int i = 1; i < output.size(); ++i)
                result = juce::jmax (result, std::abs (output[i] - output[i - 1]));
            return result;
        }

        float minimum() const
        {
            float result = std::numeric_limits<float>::max();
            for (auto v : output)
                result = juce::jmin (result, v);
            return result;
        }

        EffectChain& chain;
        juce::AudioBuffer<float> buffer;
        juce::Array<float> output;
    };

    EffectChain::BlockList makeBlocks (std::unique_ptr<EffectBlock> a, std::unique_ptr<EffectBlock> b)
    {
        EffectChain::BlockList blocks;
        blocks.push_back (std::move (a));
        blocks.push_back (std::move (b));
        return blocks;
    }
}

//==============================================================================
class ChainOrderTests final : public juce::UnitTest
{
public:
    ChainOrderTests() : juce::UnitTest ("ChainOrder", "Chain") {}

    void runTest() override
    {
        beginTest ("withMove");
        {
            const auto order = ChainOrder::identity (5);       // 0 1 2 3 4
            const auto right = order.withMove (1, 3);          // 0 2 3 1 4
            expectEquals (right[0], 0); expectEquals (right[1], 2); expectEquals (right[2], 3);
            expectEquals (right[3], 1); expectEquals (right[4], 4);

            const auto left = order.withMove (4, 0);           // 4 0 1 2 3
            expectEquals (left[0], 4); expectEquals (left[1], 0); expectEquals (left[4], 3);
            expect (left.isValid());
        }

        beginTest ("pack / unpack");
        {
            const auto order = ChainOrder::identity (16).withMove (15, 0).withMove (3, 9);
            expect (ChainOrder::unpack (order.pack(), 16) == order);
        }

        beginTest ("fromString: bilinmeyen ID atlanir, eksikler sona eklenir");
        {
            const juce::StringArray ids { "gate", "drive", "amp", "delay" };
            const auto order = ChainOrder::fromString ("amp, wah, gate, amp", ids);

            expect (order.isValid());
            expectEquals (order.size(), 4);
            expectEquals (order[0], 2); // amp
            expectEquals (order[1], 0); // gate
            expectEquals (order[2], 1); // drive (eksikti)
            expectEquals (order[3], 3); // delay (eksikti)

            expectEquals (order.toString (ids), juce::String ("amp,gate,drive,delay"));
        }
    }
};

//==============================================================================
class EffectChainTests final : public juce::UnitTest
{
public:
    EffectChainTests() : juce::UnitTest ("EffectChain", "Chain") {}

    void runTest() override
    {
        beginTest ("Varsayilan sira uygulanir ve mono cikis iki kanala kopyalanir");
        {
            EffectChain chain (makeBlocks (std::make_unique<ScaleBlock> (2.0f), std::make_unique<OffsetBlock> (1.0f)));
            chain.prepare (testSampleRate, 256);

            Runner harness (chain, 256);
            harness.run (1);
            expectWithinAbsoluteError (harness.last(), 3.0f, 1.0e-6f);
            expectWithinAbsoluteError (harness.buffer.getSample (1, 100), 3.0f, 1.0e-6f);
        }

        beginTest ("Sira degisimi: fade ile, ziplamadan uygulanir");
        {
            EffectChain chain (makeBlocks (std::make_unique<ScaleBlock> (2.0f), std::make_unique<OffsetBlock> (1.0f)));
            chain.prepare (testSampleRate, 256);

            Runner harness (chain, 256);
            harness.run (2);
            chain.requestOrder (ChainOrder::identity (2).withMove (0, 1)); // [offset, scale]
            harness.run (20);

            expectWithinAbsoluteError (harness.last(), 4.0f, 1.0e-6f);
            expectWithinAbsoluteError (harness.minimum(), 0.0f, 1.0e-6f); // gecis sirasinda kisildi
            expectLessThan (harness.maxStep(), 0.05f);                     // ani ziplama yok
        }

        beginTest ("Hemen geri alinan sira istegi sessizlikte takili kalmaz");
        {
            EffectChain chain (makeBlocks (std::make_unique<ScaleBlock> (2.0f), std::make_unique<OffsetBlock> (1.0f)));
            chain.prepare (testSampleRate, 64);

            Runner harness (chain, 64);
            chain.requestOrder (ChainOrder::identity (2).withMove (0, 1));
            harness.run (1);
            chain.requestOrder (ChainOrder::identity (2));
            harness.run (40);

            expectWithinAbsoluteError (harness.last(), 3.0f, 1.0e-6f);
        }

        beginTest ("Bypass: crossfade, kapaliyken islem yok, acilista reset");
        {
            auto scaleOwner = std::make_unique<ScaleBlock> (2.0f);
            auto* scale = scaleOwner.get();
            EffectChain chain (makeBlocks (std::move (scaleOwner), std::make_unique<OffsetBlock> (0.0f)));

            std::atomic<float> enabled { 1.0f };
            chain.bindEnabledFlag (0, &enabled);
            chain.prepare (testSampleRate, 256);

            Runner harness (chain, 256);
            harness.run (2);
            expectWithinAbsoluteError (harness.last(), 2.0f, 1.0e-6f);

            enabled = 0.0f;
            harness.run (10);
            expectWithinAbsoluteError (harness.last(), 1.0f, 1.0e-6f);
            expectLessThan (harness.maxStep(), 0.05f);

            const auto callsWhenOff = scale->processCalls;
            harness.run (5);
            expectEquals (scale->processCalls, callsWhenOff); // kapaliyken CPU harcanmaz

            const auto resetsBefore = scale->resetCalls;
            enabled = 1.0f;
            harness.run (10);
            expectEquals (scale->resetCalls, resetsBefore + 1);
            expectWithinAbsoluteError (harness.last(), 2.0f, 1.0e-6f);
            expectLessThan (harness.maxStep(), 0.05f);
        }

        beginTest ("Host, prepare'de bildirdiginden buyuk block gonderirse parcalara boler");
        {
            EffectChain chain (makeBlocks (std::make_unique<ScaleBlock> (2.0f), std::make_unique<OffsetBlock> (1.0f)));
            chain.prepare (testSampleRate, 64);

            Runner harness (chain, 1000);
            harness.run (1);
            for (auto v : harness.output)
                expectWithinAbsoluteError (v, 3.0f, 1.0e-6f);
        }

        beginTest ("Stereo blok: sonrasindaki bloklar iki kanali isler");
        {
            EffectChain chain (makeBlocks (std::make_unique<StereoBlock>(), std::make_unique<ScaleBlock> (2.0f)));
            chain.prepare (testSampleRate, 128);

            Runner harness (chain, 128);
            harness.run (1);
            expectWithinAbsoluteError (harness.buffer.getSample (0, 50),  2.0f, 1.0e-6f);
            expectWithinAbsoluteError (harness.buffer.getSample (1, 50), -2.0f, 1.0e-6f);
        }
    }
};

static ChainOrderTests chainOrderTests;
static EffectChainTests effectChainTests;

//==============================================================================
int main()
{
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runAllTests();

    int failures = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        const auto* result = runner.getResult (i);
        failures += result->failures;

        std::cout << (result->failures == 0 ? "[ OK ] " : "[FAIL] ")
                  << result->unitTestName << " / " << result->subcategoryName
                  << "  (" << result->passes << " passed, " << result->failures << " failed)\n";

        for (const auto& message : result->messages)
            std::cout << "       " << message << "\n";
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED") << std::endl;
    return failures == 0 ? 0 : 1;
}
