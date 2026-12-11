#include "RenderCore.h"

#include "amp/AmpModel.h"
#include "blocks/AmpBlock.h"
#include "blocks/CabBlock.h"

namespace OfflineRender
{
    namespace
    {
        constexpr int fftOrder = 12;
        constexpr int fftSize = 1 << fftOrder;

        const std::vector<std::pair<double, double>> bandEdges {
            { 20.0, 80.0 }, { 80.0, 250.0 }, { 250.0, 800.0 }, { 800.0, 2500.0 },
            { 2500.0, 6000.0 }, { 6000.0, 12000.0 }, { 12000.0, 20000.0 }
        };

        double toDb (double power) { return 10.0 * std::log10 (juce::jmax (power, 1.0e-20)); }

        juce::String formatHz (double hz)
        {
            return hz >= 1000.0 ? juce::String (hz / 1000.0, hz >= 10000.0 ? 0 : 1) + "k" : juce::String ((int) hz);
        }

        juce::String fileSafe (const juce::String& text)
        {
            return juce::File::createLegalFileName (text).replaceCharacter (' ', '_');
        }

        juce::Result writeWav (const juce::File& file, const juce::AudioBuffer<float>& audio, double sampleRate)
        {
            file.deleteFile();
            std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
            if (stream == nullptr)
                return juce::Result::fail ("Yazilamadi: " + file.getFullPathName());

            // 32-bit float: 0 dBFS ustundeki tepeler kirpilmadan saklanir (rapor bunu gosterir).
            auto writer = juce::WavAudioFormat().createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                                              .withSampleRate (sampleRate)
                                                                              .withNumChannels (audio.getNumChannels())
                                                                              .withBitsPerSample (32)
                                                                              .withSampleFormat (juce::AudioFormatWriterOptions::SampleFormat::floatingPoint));
            if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples()))
                return juce::Result::fail ("WAV yazilamadi: " + file.getFullPathName());

            return juce::Result::ok();
        }
    }

    //==============================================================================
    Analysis analyse (const juce::AudioBuffer<float>& audio, double sampleRate)
    {
        Analysis result;
        const auto numSamples = audio.getNumSamples();
        if (numSamples == 0 || audio.getNumChannels() == 0)
            return result;

        const auto* data = audio.getReadPointer (0);
        result.seconds = numSamples / sampleRate;

        double sumSquares = 0.0;
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            sumSquares += (double) data[i] * data[i];
            peak = juce::jmax (peak, std::abs (data[i]));
        }

        result.rmsDb = toDb (sumSquares / numSamples);
        result.peakDb = 20.0 * std::log10 (juce::jmax ((double) peak, 1.0e-10));
        result.crestDb = result.peakDb - result.rmsDb;

        // Welch: pencereli parcalarin guc spektrumlarinin ortalamasi.
        juce::dsp::FFT fft (fftOrder);
        std::vector<float> window ((size_t) fftSize), frame ((size_t) fftSize * 2);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * (float) std::cos (juce::MathConstants<double>::twoPi * i / (fftSize - 1));

        std::vector<double> power ((size_t) fftSize / 2 + 1, 0.0);
        int frames = 0;
        for (int start = 0; start + fftSize <= juce::jmax (numSamples, fftSize); start += fftSize / 2)
        {
            std::fill (frame.begin(), frame.end(), 0.0f);
            for (int i = 0; i < fftSize && start + i < numSamples; ++i)
                frame[(size_t) i] = data[start + i] * window[(size_t) i];

            fft.performFrequencyOnlyForwardTransform (frame.data());
            for (size_t k = 0; k < power.size(); ++k)
                power[k] += (double) frame[k] * frame[k];
            ++frames;
        }

        const auto binHz = sampleRate / fftSize;
        double total = 0.0, weighted = 0.0;
        for (size_t k = 1; k < power.size(); ++k) // DC haric
        {
            total += power[k];
            weighted += power[k] * (double) k * binHz;
        }
        result.centroidHz = total > 0.0 ? weighted / total : 0.0;

        for (const auto& [low, high] : bandEdges)
        {
            double energy = 0.0;
            for (size_t k = 1; k < power.size(); ++k)
            {
                const auto hz = (double) k * binHz;
                if (hz >= low && hz < high)
                    energy += power[k];
            }
            result.bands.push_back ({ low, high, toDb (energy / juce::jmax (total, 1.0e-30)) });
        }

        juce::ignoreUnused (frames);
        return result;
    }

    juce::String formatReport (const juce::String& title, const Analysis& a)
    {
        juce::String text;
        text << title << "\n"
             << "Sure: " << juce::String (a.seconds, 2) << " s\n"
             << "RMS: " << juce::String (a.rmsDb, 1) << " dBFS   Peak: " << juce::String (a.peakDb, 1)
             << " dBFS   Crest: " << juce::String (a.crestDb, 1) << " dB"
             << (a.clips() ? "   ** 0 dBFS USTU (plugin'de output limiter devreye girer) **" : "") << "\n"
             << "Spektral merkez: " << juce::String (juce::roundToInt (a.centroidHz)) << " Hz\n"
             << "Bant enerjisi (toplama gore):\n";

        for (const auto& band : a.bands)
        {
            const auto bar = juce::String::repeatedString ("#", juce::jlimit (0, 40, juce::roundToInt ((band.relativeDb + 40.0))));
            text << "  " << (formatHz (band.lowHz) + "-" + formatHz (band.highHz) + " Hz").paddedRight (' ', 14)
                 << juce::String (band.relativeDb, 1).paddedLeft (' ', 7) << " dB  " << bar << "\n";
        }
        return text;
    }

    //==============================================================================
    juce::AudioBuffer<float> renderAmp (const juce::AudioBuffer<float>& di, double sampleRate,
                                        int ampModel, const Settings& settings, juce::String& error)
    {
        // Varsayilan ayarlar: model disindaki parametreler bagli degil -> bloklarin
        // kendi varsayilanlari (knob'lar 5, cab cut'lari varsayilan).
        std::atomic<float> model { (float) ampModel };
        AmpBlock amp;
        amp.bindParameters ({ &model, nullptr, nullptr, nullptr, nullptr, nullptr });

        CabBlock cab;
        if (settings.useCab && settings.impulseResponse != juce::File())
        {
            error = cab.loadImpulseResponseFile (settings.impulseResponse);
            if (error.isNotEmpty())
                return {};
        }

        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) settings.blockSize, 2 };
        amp.prepare (spec);
        if (settings.useCab)
            cab.prepare (spec); // bekleyen IR (kabin modeli ya da dosya) burada senkron yuklenir

        const auto tail = (int) (settings.tailSeconds * sampleRate);
        juce::AudioBuffer<float> output (1, di.getNumSamples() + tail);
        output.clear();
        output.copyFrom (0, 0, di, 0, 0, di.getNumSamples());

        for (int start = 0; start < output.getNumSamples(); start += settings.blockSize)
        {
            const auto length = juce::jmin (settings.blockSize, output.getNumSamples() - start);
            auto block = juce::dsp::AudioBlock<float> (output).getSubBlock ((size_t) start, (size_t) length);
            juce::dsp::ProcessContextReplacing<float> context (block);

            amp.process (context);
            if (settings.useCab)
                cab.process (context);
        }

        return output;
    }

    //==============================================================================
    juce::Result run (const Options& options, juce::String& summary)
    {
        if (! options.input.existsAsFile())
            return juce::Result::fail ("DI dosyasi bulunamadi: " + options.input.getFullPathName());

        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (options.input));
        if (reader == nullptr)
            return juce::Result::fail ("Ses dosyasi okunamadi: " + options.input.getFullPathName());

        const auto sampleRate = reader->sampleRate;
        juce::AudioBuffer<float> di ((int) reader->numChannels, (int) reader->lengthInSamples);
        reader->read (&di, 0, di.getNumSamples(), 0, true, true);

        juce::String notes;
        if (di.getNumChannels() > 1)
        {
            notes << "Not: giris " << di.getNumChannels() << " kanalli; sadece kanal 1 kullanildi.\n";
            di.setSize (1, di.getNumSamples(), true);
        }

        if (const auto created = options.outputDirectory.createDirectory(); created.failed())
            return created;

        const auto stem = fileSafe (options.input.getFileNameWithoutExtension());
        const auto chainText = ! options.settings.useCab ? juce::String ("sadece amp (cab yok)")
                             : options.settings.impulseResponse == juce::File() ? juce::String ("amp + cab (1x12 SM57)")
                                                                               : "amp + cab (" + options.settings.impulseResponse.getFileName() + ")";

        struct Row { juce::String name; Analysis analysis; };
        std::vector<Row> rows { { "DI", analyse (di, sampleRate) } };

        const auto models = createAmpModels();
        for (int index = 0; index < (int) models.size(); ++index)
        {
            const auto& name = models[(size_t) index].name;
            juce::String error;
            const auto rendered = renderAmp (di, sampleRate, index, options.settings, error);
            if (error.isNotEmpty())
                return juce::Result::fail (error);

            const auto analysis = analyse (rendered, sampleRate);
            const auto base = options.outputDirectory.getChildFile (stem + "_" + fileSafe (name));

            if (const auto written = writeWav (base.withFileExtension ("wav"), rendered, sampleRate); written.failed())
                return written;

            const auto report = formatReport ("Model: " + name + "   (" + chainText + ", varsayilan ayarlar)\n"
                                                  "DI: " + options.input.getFileName() + " @ " + juce::String ((int) sampleRate) + " Hz",
                                              analysis);
            if (! base.withFileExtension ("txt").replaceWithText (report))
                return juce::Result::fail ("Rapor yazilamadi: " + base.withFileExtension ("txt").getFullPathName());

            rows.push_back ({ name, analysis });
        }

        // Ozet tablosu
        summary.clear();
        summary << "DI: " << options.input.getFileName() << " (" << juce::String (rows.front().analysis.seconds, 1) << " s, "
                << (int) sampleRate << " Hz), zincir: " << chainText << "\n" << notes << "\n"
                << "model       RMS    Peak   Crest  Merkez";
        for (const auto& band : rows.front().analysis.bands)
            summary << (formatHz (band.lowHz) + "-" + formatHz (band.highHz)).paddedLeft (' ', 10);
        summary << "\n";

        for (const auto& row : rows)
        {
            const auto& a = row.analysis;
            summary << row.name.paddedRight (' ', 8)
                    << juce::String (a.rmsDb, 1).paddedLeft (' ', 7) << juce::String (a.peakDb, 1).paddedLeft (' ', 8)
                    << juce::String (a.crestDb, 1).paddedLeft (' ', 7) << juce::String (juce::roundToInt (a.centroidHz)).paddedLeft (' ', 7)
                    << (a.clips() ? "!" : " ");
            for (const auto& band : a.bands)
                summary << juce::String (band.relativeDb, 1).paddedLeft (' ', 10);
            summary << "\n";
        }
        summary << "\n(RMS/Peak dBFS, Crest dB, Merkez Hz, bantlar toplama gore dB; ! = 0 dBFS ustu)\n"
                << "Cikti: " << options.outputDirectory.getFullPathName() << "\n";

        options.outputDirectory.getChildFile (stem + "_ozet.txt").replaceWithText (summary);
        return juce::Result::ok();
    }
}
