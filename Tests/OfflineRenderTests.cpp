// Offline render araci (Tools/OfflineRender) testleri.

#include <juce_audio_formats/juce_audio_formats.h>

#include "RenderCore.h"
#include "amp/AmpModel.h"

namespace
{
    constexpr double rate = 48000.0;

    juce::AudioBuffer<float> sine (double hz, float amplitude, double seconds)
    {
        juce::AudioBuffer<float> buffer (1, (int) (seconds * rate));
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            buffer.setSample (0, i, amplitude * (float) std::sin (juce::MathConstants<double>::twoPi * hz * i / rate));
        return buffer;
    }

    // Mizrapla calinan nota benzeri: sonumlenen birkac armonik.
    juce::AudioBuffer<float> pluckedNote (double seconds)
    {
        juce::AudioBuffer<float> buffer (1, (int) (seconds * rate));
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const auto t = i / rate;
            double v = 0.0;
            for (int h = 1; h <= 6; ++h)
                v += std::sin (juce::MathConstants<double>::twoPi * 110.0 * h * t) / h;
            buffer.setSample (0, i, (float) (0.3 * v * std::exp (-2.0 * t)));
        }
        return buffer;
    }

    juce::File tempDirectory()
    {
        return juce::File::getSpecialLocation (juce::File::tempDirectory)
            .getChildFile ("CoilroomRenderTests_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
    }

    void writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio)
    {
        std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
        auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                                          .withSampleRate (rate)
                                                                          .withNumChannels (audio.getNumChannels())
                                                                          .withBitsPerSample (24));
        jassert (writer != nullptr);
        writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
    }
}

class OfflineRenderTests final : public juce::UnitTest
{
public:
    OfflineRenderTests() : juce::UnitTest ("Offline render", "Tools") {}

    void runTest() override
    {
        beginTest ("Analiz: sinusun RMS/peak/crest degerleri ve spektrumu dogru");
        {
            const auto a = OfflineRender::analyse (sine (1000.0, 0.5f, 2.0), rate);
            expectWithinAbsoluteError (a.peakDb, -6.02, 0.05);
            expectWithinAbsoluteError (a.rmsDb, -9.03, 0.05);
            expectWithinAbsoluteError (a.crestDb, 3.01, 0.05);
            expectWithinAbsoluteError (a.centroidHz, 1000.0, 20.0);

            // Enerjinin neredeyse tamami 800-2500 Hz bandinda.
            for (const auto& band : a.bands)
                if (band.lowHz == 800.0)
                    expectGreaterThan (band.relativeDb, -0.1);
                else
                    expectLessThan (band.relativeDb, -40.0);
        }

        beginTest ("Render: her model sonlu, sessiz degil, kuyruk eklenir; ayni giris ayni cikis");
        {
            const auto di = pluckedNote (1.0);
            OfflineRender::Settings settings;

            for (int model = 0; model < (int) createAmpModels().size(); ++model)
            {
                juce::String error;
                const auto out = OfflineRender::renderAmp (di, rate, model, settings, error);
                expect (error.isEmpty());
                expectEquals (out.getNumSamples(), di.getNumSamples() + (int) (settings.tailSeconds * rate));

                bool finite = true;
                for (int i = 0; i < out.getNumSamples(); ++i)
                    finite = finite && std::isfinite (out.getSample (0, i));
                expect (finite, "model " + juce::String (model));
                expectGreaterThan (OfflineRender::analyse (out, rate).rmsDb, -60.0, "model " + juce::String (model));

                const auto again = OfflineRender::renderAmp (di, rate, model, settings, error);
                float maxDifference = 0.0f;
                for (int i = 0; i < out.getNumSamples(); ++i)
                    maxDifference = juce::jmax (maxDifference, std::abs (out.getSample (0, i) - again.getSample (0, i)));
                expectLessThan (maxDifference, 1.0e-6f, "deterministik, model " + juce::String (model));
            }
        }

        beginTest ("Cab, tizleri keser (spektral merkez cab'li render'da daha dusuk)");
        {
            const auto di = pluckedNote (1.0);
            OfflineRender::Settings withCab, noCab;
            noCab.useCab = false;
            juce::String error;
            const auto metal = (int) createAmpModels().size() - 1;
            const auto a = OfflineRender::analyse (OfflineRender::renderAmp (di, rate, metal, withCab, error), rate);
            const auto b = OfflineRender::analyse (OfflineRender::renderAmp (di, rate, metal, noCab, error), rate);
            expectLessThan (a.centroidHz, b.centroidHz);
        }

        beginTest ("run: DI dosyasindan her model icin wav + rapor + ozet yazar");
        {
            const auto directory = tempDirectory();
            directory.createDirectory();
            const auto input = directory.getChildFile ("test di.wav");
            juce::AudioBuffer<float> stereo (2, 48000);
            stereo.copyFrom (0, 0, pluckedNote (1.0), 0, 0, 48000);
            stereo.copyFrom (1, 0, pluckedNote (1.0), 0, 0, 48000);
            writeWav (input, stereo);

            OfflineRender::Options options;
            options.input = input;
            options.outputDirectory = directory.getChildFile ("Renders");

            juce::String summary;
            const auto result = OfflineRender::run (options, summary);
            expect (result.wasOk(), result.getErrorMessage());
            expect (summary.contains ("sadece kanal 1"), "stereo giris notu");

            juce::AudioFormatManager formats;
            formats.registerBasicFormats();
            for (const auto& model : createAmpModels())
            {
                const auto base = options.outputDirectory.getChildFile ("test_di_" + juce::File::createLegalFileName (model.name).replaceCharacter (' ', '_'));
                std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (base.withFileExtension ("wav")));
                expect (reader != nullptr, model.name + " wav");
                if (reader != nullptr)
                {
                    expectEquals ((int) reader->sampleRate, (int) rate);
                    expectEquals ((int) reader->numChannels, 1);
                    expect (reader->lengthInSamples > 48000);
                }
                expect (base.withFileExtension ("txt").loadFileAsString().contains ("Spektral merkez"), model.name + " rapor");
                expect (summary.contains (model.name));
            }
            expect (options.outputDirectory.getChildFile ("test_di_ozet.txt").existsAsFile());
            directory.deleteRecursively();
        }

        beginTest ("run: olmayan / bozuk giris ve okunamayan IR hata verir");
        {
            const auto directory = tempDirectory();
            directory.createDirectory();
            juce::String summary;

            OfflineRender::Options options;
            options.outputDirectory = directory.getChildFile ("Renders");
            options.input = directory.getChildFile ("yok.wav");
            expect (OfflineRender::run (options, summary).failed());

            options.input = directory.getChildFile ("bozuk.wav");
            options.input.replaceWithText ("bu bir wav degil");
            expect (OfflineRender::run (options, summary).failed());

            options.input = directory.getChildFile ("di.wav");
            writeWav (options.input, pluckedNote (0.2));
            options.settings.impulseResponse = directory.getChildFile ("bozuk.wav");
            expect (OfflineRender::run (options, summary).failed(), "bozuk IR");

            directory.deleteRecursively();
        }
    }
};

static OfflineRenderTests offlineRenderTests;
