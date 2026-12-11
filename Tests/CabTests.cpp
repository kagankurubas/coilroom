// CabBlock testleri: hazir kabin modelleri (frekans karakteri, seviye, calisirken
// degisim), dosyadan IR yukleme, hatali dosyalarin reddedilmesi ve state kaydi.

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_core/juce_core.h>

#include "blocks/CabBlock.h"
#include "cab/CabModels.h"

#include <iostream>

namespace
{
    constexpr double rate = 48000.0;
    constexpr int blockSize = 64;

    const juce::dsp::ProcessSpec spec { rate, (juce::uint32) blockSize, 2 };

    // Verilen frekansta sinus gonderip, gecici rejimden sonraki RMS'i dondurur.
    float levelAt (CabBlock& cab, double frequency)
    {
        cab.reset();
        juce::AudioBuffer<float> buffer (1, blockSize);
        double sumSquares = 0.0;
        int counted = 0;
        const int total = (int) rate / 2;

        for (int start = 0; start < total; start += blockSize)
        {
            for (int i = 0; i < blockSize; ++i)
                buffer.setSample (0, i, 0.1f * (float) std::sin (juce::MathConstants<double>::twoPi
                                                                 * frequency * (start + i) / rate));

            juce::dsp::AudioBlock<float> block (buffer);
            cab.process (juce::dsp::ProcessContextReplacing<float> (block));

            if (start >= total / 2)
                for (int i = 0; i < blockSize; ++i, ++counted)
                    sumSquares += (double) buffer.getSample (0, i) * buffer.getSample (0, i);
        }

        return (float) std::sqrt (sumSquares / counted);
    }

    // IR yuklemesi Convolution'in arka plan thread'inde biter; sessizlik isleyerek
    // kosul saglanana kadar (en fazla ~3 sn) bekle.
    template <typename Condition>
    bool processUntil (CabBlock& cab, Condition&& condition)
    {
        juce::AudioBuffer<float> silence (1, blockSize);

        for (int attempt = 0; attempt < 300; ++attempt)
        {
            if (condition())
                return true;

            silence.clear();
            juce::dsp::AudioBlock<float> block (silence);
            cab.process (juce::dsp::ProcessContextReplacing<float> (block));
            juce::Thread::sleep (10);
        }
        return condition();
    }

    juce::File writeWav (const juce::String& name, const juce::AudioBuffer<float>& audio)
    {
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
        file.deleteFile();

        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                                          .withSampleRate (rate)
                                                                          .withNumChannels (1)
                                                                          .withBitsPerSample (24));
        jassert (writer != nullptr);
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
        return file;
    }

    float toDb (float gain) { return juce::Decibels::gainToDecibels (gain); }
}

class CabBlockTests final : public juce::UnitTest
{
public:
    CabBlockTests() : juce::UnitTest ("CabBlock", "Cab") {}

    void runTest() override
    {
        beginTest ("Kabin modelleri: hepsi yuklenir, tizleri ve en dusuk basi keser, seviyeleri yakin");
        {
            std::atomic<float> model { 0.0f };
            float referenceDb = 0.0f;

            for (size_t index = 0; index < CabModels::all().size(); ++index)
            {
                CabBlock cab;
                cab.bindParameters ({ &model });
                model = (float) index;
                cab.prepare (spec); // bekleyen model IR'i burada senkron yuklenir
                expectGreaterThan (cab.getCurrentIrSize(), 0);
                expectEquals (cab.getImpulseResponseName(), juce::String (CabModels::all()[index].name));

                const auto low  = levelAt (cab, 40.0);
                const auto mid  = levelAt (cab, 1000.0);
                const auto high = levelAt (cab, 12000.0);

                // Gitar bandinin genel seviyesi: 100 Hz - 5 kHz arasi birkac frekansin ortalamasi.
                float bandSum = 0.0f;
                for (auto f : { 100.0, 250.0, 500.0, 1000.0, 2000.0, 3500.0, 5000.0 })
                    bandSum += levelAt (cab, f);
                const auto bandDb = toDb (bandSum / 7.0f);
                if (index == 0)
                    referenceDb = bandDb;

                std::cout << "       " << CabModels::all()[index].name << ": 40 Hz " << juce::String (toDb (low / mid), 1)
                          << " dB, 12 kHz " << juce::String (toDb (high / mid), 1) << " dB (1 kHz'e gore), bant seviyesi "
                          << juce::String (bandDb - referenceDb, 1) << " dB (SM57'ye gore)\n";

                // Gitar hoparloru: en dusuk bas ve en ust tizler 1 kHz'in belirgin altinda.
                expectLessThan (toDb (high / mid), -10.0f);
                expectLessThan (toDb (low / mid), -6.0f);
                // Seviyeleri esitlenmis: model degisince ses duzeyi ziplamaz.
                expectWithinAbsoluteError (bandDb, referenceDb, 4.0f);
            }
        }

        beginTest ("Model calisirken degisir (ses akarken, crossfade ile)");
        {
            std::atomic<float> model { 0.0f };
            CabBlock cab;
            cab.bindParameters ({ &model });
            cab.prepare (spec);
            const auto sizeBefore = cab.getCurrentIrSize();

            model = 3.0f; // 4x12 Grit: cok daha kisa bir IR
            expect (processUntil (cab, [&] { return cab.getCurrentIrSize() != sizeBefore; }), "Yeni model devreye girmedi");
            expectEquals (cab.getImpulseResponseName(), juce::String (CabModels::all()[3].name));
        }

        beginTest ("Dosyadan IR: calisirken yuklenir ve devreye girer");
        {
            std::atomic<float> model { 0.0f };
            CabBlock cab;
            cab.bindParameters ({ &model });
            cab.prepare (spec);
            const auto builtInSize = cab.getCurrentIrSize();

            // Tek ornekli darbe = "bos kabin": sinyali degistirmeyen IR.
            juce::AudioBuffer<float> impulse (1, 512);
            impulse.clear();
            impulse.setSample (0, 0, 0.5f);
            const auto file = writeWav ("coilroom_test_ir.wav", impulse);

            expectEquals (cab.loadImpulseResponseFile (file), juce::String());
            expectEquals (cab.getImpulseResponseName(), juce::String ("coilroom_test_ir"));

            expect (processUntil (cab, [&] { return cab.getCurrentIrSize() != builtInSize; }),
                    "Yeni IR devreye girmedi");

            // Duz IR: 10 kHz artik kesilmiyor.
            expectGreaterThan (toDb (levelAt (cab, 10000.0) / levelAt (cab, 1000.0)), -1.0f);

            juce::ValueTree saved ("BLOCK");
            cab.saveState (saved);
            expectEquals (saved.getProperty ("irFile").toString(), file.getFullPathName());

            // Dosya yukluyken Model parametresi kullanilmaz (UI soluk gosterir).
            expect (! cab.isParameterRelevant ("cab_model"));
            model = 3.0f;
            processUntil (cab, [] { return false; }); // ~3 sn ses isle: IR degismemeli
            expectEquals (cab.getImpulseResponseName(), juce::String ("coilroom_test_ir"));
            expectGreaterThan (toDb (levelAt (cab, 10000.0) / levelAt (cab, 1000.0)), -1.0f);

            // "Modele don": secili model (4x12 Grit) geri gelir, dosya unutulur.
            cab.useBuiltInImpulseResponse();
            expect (cab.isParameterRelevant ("cab_model"));
            expect (processUntil (cab, [&] { return toDb (levelAt (cab, 12000.0) / levelAt (cab, 1000.0)) < -10.0f; }),
                    "Modele donulmedi");
            expectEquals (cab.getImpulseResponseName(), juce::String (CabModels::all()[3].name));
            juce::ValueTree afterReturn ("BLOCK");
            cab.saveState (afterReturn);
            expectEquals (afterReturn.getProperty ("irFile").toString(), juce::String());

            file.deleteFile();
        }

        beginTest ("Hatali dosyalar reddedilir, mevcut IR korunur");
        {
            CabBlock cab;
            const auto nameBefore = cab.getImpulseResponseName();

            expect (cab.loadImpulseResponseFile (juce::File::getSpecialLocation (juce::File::tempDirectory)
                                                     .getChildFile ("yok_boyle_bir_dosya.wav")).isNotEmpty());

            juce::AudioBuffer<float> tooLong (1, (int) (rate * 2.0)); // 2 sn: reverb IR'i
            tooLong.clear();
            tooLong.setSample (0, 0, 1.0f);
            const auto longFile = writeWav ("coilroom_test_long_ir.wav", tooLong);
            expect (cab.loadImpulseResponseFile (longFile).isNotEmpty());
            longFile.deleteFile();

            const auto notAudio = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("coilroom_not_audio.wav");
            notAudio.replaceWithText ("bu bir ses dosyasi degil");
            expect (cab.loadImpulseResponseFile (notAudio).isNotEmpty());
            notAudio.deleteFile();

            expectEquals (cab.getImpulseResponseName(), nameBefore);
        }

        beginTest ("State: kayitli dosya yoksa kabin modeline duser ve bunu soyler");
        {
            CabBlock cab;
            juce::ValueTree state ("BLOCK");
            state.setProperty ("irFile", "C:/yok/kayip_ir.wav", nullptr);

            const auto versionBefore = cab.getImpulseResponseVersion();
            cab.loadState (state);

            expect (cab.getImpulseResponseName().contains ("bulunamad"));
            expect (cab.getImpulseResponseFile() == juce::File());
            expectGreaterThan (cab.getImpulseResponseVersion(), versionBefore);

            cab.loadState (juce::ValueTree()); // eski proje: kayit yok
            expect (! cab.getImpulseResponseName().contains ("bulunamad"));
        }
    }
};

static CabBlockTests cabBlockTests;
