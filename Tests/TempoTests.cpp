// Tap tempo, nota bolumleri ve Delay'in tempo senkronu (DAW tempo'su / BPM knob'u).

#include <juce_core/juce_core.h>

#include "blocks/DelayBlock.h"
#include "tempo/NoteDivision.h"
#include "tempo/TapTempo.h"

namespace
{
    constexpr double tempoRate = 48000.0;
    constexpr int tempoBlockSize = 64;

    struct SyncParams
    {
        std::atomic<float> timeMs { 100.0f }, feedback { 0.0f }, mix { 100.0f };
        std::atomic<float> lowCut { 20.0f }, highCut { 20000.0f }, pingPong { 0.0f }, trails { 1.0f };
        std::atomic<float> sync { 1.0f }, division { (float) NoteDivision::defaultIndex }, bpm { 120.0f };

        DelayBlock::ParameterSources sources()
        {
            return { &timeMs, &feedback, &mix, &lowCut, &highCut, &pingPong, &trails, &sync, &division, &bpm };
        }
    };

    template <typename Input>
    juce::AudioBuffer<float> runDelay (DelayBlock& block, int numSamples, Input&& input)
    {
        juce::AudioBuffer<float> out (2, numSamples);
        juce::AudioBuffer<float> scratch (2, tempoBlockSize);

        for (int start = 0; start < numSamples; start += tempoBlockSize)
        {
            const auto length = juce::jmin (tempoBlockSize, numSamples - start);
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

    // Darbe girince ilk yankinin geldigi an (ms). Dry darbe 0'da; 10 ms sonrasina bakilir.
    double echoTimeMs (DelayBlock& block)
    {
        const auto out = runDelay (block, (int) (2.2 * tempoRate), [] (int i) { return i == 0 ? 0.2f : 0.0f; });
        int index = 0;
        float peak = 0.0f;
        for (int i = (int) (0.01 * tempoRate); i < out.getNumSamples(); ++i)
            if (std::abs (out.getSample (0, i)) > peak)
            {
                peak = std::abs (out.getSample (0, i));
                index = i;
            }
        return 1000.0 * index / tempoRate;
    }

    void prepareSynced (DelayBlock& block, SyncParams& params)
    {
        block.bindParameters (params.sources());
        block.setEnabled (true);
        block.prepare ({ tempoRate, (juce::uint32) tempoBlockSize, 2 });
        block.reset();
    }

    // Sure degisince okuma noktasi kayarak gider; yeni sureye oturana kadar
    // sessizlik isle ve kuyrugu bosalt.
    void settle (DelayBlock& block)
    {
        runDelay (block, (int) (3.0 * tempoRate), [] (int) { return 0.0f; });
    }

    int divisionIndex (const char* name)
    {
        return NoteDivision::names().indexOf (name);
    }
}

class TapTempoTests final : public juce::UnitTest
{
public:
    TapTempoTests() : juce::UnitTest ("TapTempo", "Tempo") {}

    void runTest() override
    {
        beginTest ("Tek vurus sonuc vermez; ikinci vurustan itibaren BPM");
        {
            TapTempo tap;
            expect (! tap.tap (10.0).has_value());
            const auto bpm = tap.tap (10.5);
            expect (bpm.has_value());
            if (bpm.has_value())
                expectWithinAbsoluteError (*bpm, 120.0, 1.0e-9);
        }

        beginTest ("Titreyen vuruslarin son 4 araligi ortalanir");
        {
            TapTempo tap;
            // 100 BPM = 0.6 sn; +-20 ms titreme. Ilk aralik (0.7) ortalamadan duser.
            const double times[] = { 0.0, 0.70, 1.28, 1.90, 2.48, 3.10 };
            std::optional<double> bpm;
            for (auto t : times)
                bpm = tap.tap (t);
            expect (bpm.has_value());
            if (bpm.has_value())
                expectWithinAbsoluteError (*bpm, 60.0 / ((3.10 - 0.70) / 4.0), 1.0e-9);
        }

        beginTest ("2 sn'den uzun ara yeni seri baslatir");
        {
            TapTempo tap;
            tap.tap (0.0);
            tap.tap (0.5);                       // 120 BPM
            expect (! tap.tap (5.0).has_value()); // uzun ara: tek vurus
            const auto bpm = tap.tap (5.75);      // 80 BPM, eski 0.5'ler karismaz
            expect (bpm.has_value());
            if (bpm.has_value())
                expectWithinAbsoluteError (*bpm, 80.0, 1.0e-9);
        }

        beginTest ("Tempo aniden degisirse (>%35) eski araliklar atilir");
        {
            TapTempo tap;
            for (int i = 0; i < 5; ++i)
                tap.tap (i * 0.5);                  // 120 BPM: 0, 0.5 ... 2.0
            const auto bpm = tap.tap (2.0 + 1.0); // 1 sn: 60 BPM
            expect (bpm.has_value());
            if (bpm.has_value())
                expectWithinAbsoluteError (*bpm, 60.0, 1.0e-9);
        }
    }
};

class NoteDivisionTests final : public juce::UnitTest
{
public:
    NoteDivisionTests() : juce::UnitTest ("NoteDivision", "Tempo") {}

    void runTest() override
    {
        beginTest ("120 BPM'de bolum sureleri (ms)");
        {
            const std::pair<const char*, double> expected[] = {
                { "1/2", 1000.0 }, { "1/4.", 750.0 }, { "1/4", 500.0 }, { "1/4T", 333.333 }, { "1/8.", 375.0 },
                { "1/8", 250.0 }, { "1/8T", 166.667 }, { "1/16.", 187.5 }, { "1/16", 125.0 }
            };
            expectEquals ((int) NoteDivision::all.size(), (int) std::size (expected));
            for (const auto& [divisionName, ms] : expected)
            {
                const auto index = divisionIndex (divisionName);
                expect (index >= 0, divisionName);
                expectWithinAbsoluteError (NoteDivision::toMs (index, 120.0), ms, 0.001, divisionName);
            }
            expectEquals (NoteDivision::names()[NoteDivision::defaultIndex], juce::String ("1/4"));
        }

        beginTest ("computeTimeMs: Sync kapali ms; acik ise host tempo'su BPM knob'undan once; 20-2000 ms siniri");
        {
            const auto quarter = divisionIndex ("1/4");
            expectEquals (DelayBlock::computeTimeMs (false, 333.0f, quarter, 120.0, 140.0), 333.0f);
            expectWithinAbsoluteError (DelayBlock::computeTimeMs (true, 333.0f, quarter, 120.0, 0.0), 500.0f, 0.01f);
            expectWithinAbsoluteError (DelayBlock::computeTimeMs (true, 333.0f, quarter, 120.0, 150.0), 400.0f, 0.01f);
            expectEquals (DelayBlock::computeTimeMs (true, 333.0f, divisionIndex ("1/2"), 40.0, 0.0), EchoDelay::maxTimeMs);
            expectEquals (DelayBlock::computeTimeMs (true, 333.0f, divisionIndex ("1/16"), 240.0, 900.0), 20.0f);
        }
    }
};

class DelaySyncTests final : public juce::UnitTest
{
public:
    DelaySyncTests() : juce::UnitTest ("Delay tempo senkronu", "Tempo") {}

    void runTest() override
    {
        beginTest ("Sync + BPM knob'u (host tempo yok): 120 BPM 1/8. -> yanki 375 ms");
        {
            SyncParams params;
            params.division = (float) divisionIndex ("1/8.");
            DelayBlock block;
            prepareSynced (block, params);
            expectWithinAbsoluteError (echoTimeMs (block), 375.0, 0.1);
            expectWithinAbsoluteError (block.getEffectiveTimeMs(), 375.0f, 0.01f);
        }

        beginTest ("Host tempo'su BPM knob'unu gecersiz kilar; host tempo'su kalkinca knob'a doner");
        {
            SyncParams params; // 1/4, knob 120 BPM
            DelayBlock block;
            block.setHostTempo (150.0);
            prepareSynced (block, params);
            expectWithinAbsoluteError (echoTimeMs (block), 400.0, 0.1);

            block.setHostTempo (100.0); // DAW'da tempo degisti: 1/4 = 600 ms
            settle (block);
            expectWithinAbsoluteError (echoTimeMs (block), 600.0, 0.1);

            block.setHostTempo (0.0); // transport bilgisi yok -> knob (120 BPM)
            settle (block);
            expectWithinAbsoluteError (echoTimeMs (block), 500.0, 0.1);
        }

        beginTest ("Sync kapali: Time (ms) kullanilir, tempo onemsiz");
        {
            SyncParams params;
            params.sync = 0.0f;
            params.timeMs = 333.0f;
            DelayBlock block;
            block.setHostTempo (150.0);
            prepareSynced (block, params);
            expectWithinAbsoluteError (echoTimeMs (block), 333.0, 0.1);
        }

        beginTest ("Soluk knob'lar: Sync kapali -> Division/BPM; acik -> Time; host tempo'su varken BPM");
        {
            SyncParams params;
            DelayBlock block;
            block.bindParameters (params.sources());

            params.sync = 0.0f;
            expect (block.isParameterRelevant ("delay_time"));
            expect (! block.isParameterRelevant ("delay_division"));
            expect (! block.isParameterRelevant ("delay_bpm"));
            expect (block.isParameterRelevant ("delay_feedback"));

            params.sync = 1.0f;
            expect (! block.isParameterRelevant ("delay_time"));
            expect (block.isParameterRelevant ("delay_division"));
            expect (block.isParameterRelevant ("delay_bpm"));
            expect (block.isParameterRelevant ("delay_sync"));

            block.setHostTempo (128.0);
            expect (! block.isParameterRelevant ("delay_bpm"), "DAW tempo verirken BPM knob'u kullanilmaz");
            expect (block.isParameterRelevant ("delay_division"));
        }
    }
};

static TapTempoTests tapTempoTests;
static NoteDivisionTests noteDivisionTests;
static DelaySyncTests delaySyncTests;
