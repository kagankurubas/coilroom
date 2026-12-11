// Performans ve tik raporu: tum zincir (varsayilan bloklar) buffer 64'te.
//
// CPU: her blogun bir 64'luk blogu islemesi icin gecen sure / blogun ses
// suresi (64 / 48000 = 1.33 ms). %100'e yaklasan toplam = ses kartina
// yetisemeyip cıtırtı (buffer underrun).
//
// Tik: sentetik bir "bend" (perdesi kayan, sonen nota) zincirden gecirilir;
// cikisin ikinci farki (egrilik), cevresinin tipik degerinden cok buyukse
// ani bir sicrama (tik) vardir.

#include <juce_core/juce_core.h>

#include "blocks/AmpBlock.h"
#include "blocks/CabBlock.h"
#include "blocks/DelayBlock.h"
#include "blocks/DriveBlock.h"
#include "blocks/FuzzBlock.h"
#include "blocks/GateBlock.h"
#include "blocks/ModulationBlock.h"
#include "blocks/EqBlock.h"
#include "blocks/ReverbBlock.h"

#include <iostream>

namespace
{
    constexpr double rate = 48000.0;
    constexpr int processBufferSize = 64;

    std::vector<std::unique_ptr<EffectBlock>> makeDefaultBlocks()
    {
        std::vector<std::unique_ptr<EffectBlock>> blocks;
        blocks.push_back (std::make_unique<GateBlock>());
        blocks.push_back (std::make_unique<FuzzBlock>());
        blocks.push_back (std::make_unique<DriveBlock>());
        blocks.push_back (std::make_unique<AmpBlock>());
        blocks.push_back (std::make_unique<CabBlock>());
        blocks.push_back (std::make_unique<EqBlock>());
        blocks.push_back (std::make_unique<ModulationBlock>());
        blocks.push_back (std::make_unique<DelayBlock>());
        blocks.push_back (std::make_unique<ReverbBlock>());
        return blocks;
    }

    // Perdesi 330 Hz'den 370 Hz'e kayan (bend), yavasca sonen, gitara benzer nota.
    float bendSample (int i)
    {
        const auto t = i / rate;
        const auto bend = juce::jlimit (0.0, 1.0, (t - 0.3) / 0.4);
        static double phase = 0.0;
        if (i == 0) phase = 0.0;
        phase += juce::MathConstants<double>::twoPi * (330.0 + 40.0 * bend) / rate;

        double x = 0.0;
        for (int n = 1; n <= 6; ++n)
            x += std::sin (n * phase) / n;
        return (float) (0.3 * std::exp (-t * 0.8) * x / 2.45);
    }
}

class PerformanceTests final : public juce::UnitTest
{
public:
    PerformanceTests() : juce::UnitTest ("Performans", "Chain") {}

    void runTest() override
    {
        beginTest ("CPU raporu: blok basina, buffer 64 @ 48 kHz");
        {
            auto blocks = makeDefaultBlocks();
            const juce::dsp::ProcessSpec spec { rate, (juce::uint32) processBufferSize, 2 };

            // Gercekci ayarlar: blok parametreleri bagli degil -> varsayilanlar
            // (Amp: Clean, gain 5). Drive ve amp'in en agir durumu icin ayrica asagida.
            for (auto& block : blocks)
            {
                block->prepare (spec);
                block->reset();
            }

            const auto numBuffers = (int) (5.0 * rate / processBufferSize);
            const auto bufferSeconds = processBufferSize / rate;
            juce::AudioBuffer<float> buffer (2, processBufferSize);

            double total = 0.0;
            std::cout << "       blok        ort. CPU   en kotu buffer\n";

            for (auto& block : blocks)
            {
                double sum = 0.0, worst = 0.0;
                int sampleIndex = 0;

                for (int b = 0; b < numBuffers; ++b)
                {
                    for (int i = 0; i < processBufferSize; ++i, ++sampleIndex)
                    {
                        const auto x = bendSample (sampleIndex % (int) rate);
                        buffer.setSample (0, i, x);
                        buffer.setSample (1, i, x);
                    }

                    juce::dsp::AudioBlock<float> audio (buffer);
                    const auto start = juce::Time::getHighResolutionTicks();
                    block->process (juce::dsp::ProcessContextReplacing<float> (audio));
                    const auto seconds = juce::Time::highResolutionTicksToSeconds (juce::Time::getHighResolutionTicks() - start);

                    sum += seconds;
                    worst = juce::jmax (worst, seconds);
                }

                const auto average = sum / numBuffers / bufferSeconds * 100.0;
                total += average;
                std::cout << "       " << block->getName().paddedRight (' ', 10)
                          << juce::String (average, 1).paddedLeft (' ', 8) << " %"
                          << juce::String (worst / bufferSeconds * 100.0, 1).paddedLeft (' ', 12) << " %\n";
            }

            std::cout << "       TOPLAM    " << juce::String (total, 1).paddedLeft (' ', 8) << " %\n";
            expect (total < 100.0);
        }

        beginTest ("Tik raporu: bend, Overdrive -> Metal amp -> cab");
        {
            std::atomic<float> driveType { 0.0f }, driveGain { 5.0f }, driveTone { 5.0f }, driveLevel { 6.0f };
            std::atomic<float> ampModel { 3.0f }, ampGain { 7.0f }, five { 5.0f };

            DriveBlock drive;
            drive.bindParameters ({ &driveType, &driveGain, &driveTone, &driveLevel });
            AmpBlock amp;
            amp.bindParameters ({ &ampModel, &ampGain, &five, &five, &five, &five });
            CabBlock cab;

            const juce::dsp::ProcessSpec spec { rate, (juce::uint32) processBufferSize, 2 };
            for (EffectBlock* block : { (EffectBlock*) &drive, (EffectBlock*) &amp, (EffectBlock*) &cab })
            {
                block->prepare (spec);
                block->reset();
            }

            auto render = [&] (bool withDrive)
            {
                std::vector<float> out;
                juce::AudioBuffer<float> buffer (1, processBufferSize);
                drive.reset(); amp.reset(); cab.reset();

                for (int start = 0; start < (int) rate * 2; start += processBufferSize)
                {
                    for (int i = 0; i < processBufferSize; ++i)
                        buffer.setSample (0, i, bendSample (start + i));

                    juce::dsp::AudioBlock<float> audio (buffer);
                    juce::dsp::ProcessContextReplacing<float> context (audio);
                    if (withDrive)
                        drive.process (context);
                    amp.process (context);
                    cab.process (context);

                    for (int i = 0; i < processBufferSize; ++i)
                        out.push_back (buffer.getSample (0, i));
                }
                return out;
            };

            // Ikinci fark: duzgun sinyalde kucuk ve yavas degisir; tik ani bir tepe yapar.
            auto clickScore = [] (const std::vector<float>& signal)
            {
                std::vector<float> curvature (signal.size(), 0.0f);
                for (size_t i = 2; i < signal.size(); ++i)
                    curvature[i] = std::abs (signal[i] - 2.0f * signal[i - 1] + signal[i - 2]);

                float worst = 0.0f;
                const size_t window = 480; // 10 ms
                for (size_t start = (size_t) rate / 10; start + window < signal.size(); start += window)
                {
                    float peak = 0.0f; double sum = 0.0;
                    for (size_t i = start; i < start + window; ++i)
                    {
                        peak = juce::jmax (peak, curvature[i]);
                        sum += curvature[i];
                    }
                    const auto mean = (float) (sum / window);
                    if (mean > 1.0e-6f)
                        worst = juce::jmax (worst, peak / mean);
                }
                return worst;
            };

            const auto withoutDrive = clickScore (render (false));
            const auto withDrive = clickScore (render (true));
            std::cout << "       egrilik tepe/ortalama (10 ms pencerede en kotu): drive yok "
                      << juce::String (withoutDrive, 1) << ", drive var " << juce::String (withDrive, 1) << "\n";
            expect (std::isfinite (withDrive));
        }
    }
};

static PerformanceTests performanceTests;
