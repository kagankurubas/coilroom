#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

#include <vector>

// Offline render araci (CoilroomRender) ve testleri icin ortak kod.
//
// Bir DI kaydini her amp modelinden VARSAYILAN ayarlarla gecirir (plugin ile
// ayni AmpBlock/CabBlock kodu, ayni 64'luk block'larla), sonucu WAV olarak
// yazar ve her render icin kisa bir RMS/peak/spektrum raporu uretir.
namespace OfflineRender
{
    struct Band
    {
        double lowHz, highHz;
        double relativeDb; // bandin enerjisi / toplam enerji
    };

    struct Analysis
    {
        double seconds = 0.0;
        double rmsDb = -200.0, peakDb = -200.0, crestDb = 0.0;
        double centroidHz = 0.0; // spektral merkez: "parlaklik" gostergesi
        std::vector<Band> bands;

        bool clips() const noexcept { return peakDb > 0.0; }
    };

    // Kanal 0'in analizi. Spektrum: Welch (4096 nokta FFT, Hann, %50 bindirme).
    Analysis analyse (const juce::AudioBuffer<float>&, double sampleRate);

    juce::String formatReport (const juce::String& title, const Analysis&);

    struct Settings
    {
        bool useCab = true;
        juce::File impulseResponse; // bos: varsayilan kabin modeli (1x12 SM57)
        int blockSize = 64;         // plugin'deki gibi (ASIO buffer 64)
        double tailSeconds = 0.3;   // cab/oversampling kuyrugu icin eklenen sessizlik
    };

    // Mono DI -> mono cikis (amp [+ cab]); model index'i createAmpModels() sirasinda.
    // Hata olursa (or. IR dosyasi okunamadi) bos buffer doner ve 'error' doldurulur.
    juce::AudioBuffer<float> renderAmp (const juce::AudioBuffer<float>& di, double sampleRate,
                                        int ampModel, const Settings&, juce::String& error);

    struct Options
    {
        juce::File input;
        juce::File outputDirectory;
        Settings settings;
    };

    // Tum zincir: DI'yi oku, her modeli render et, WAV + rapor yaz.
    // 'summary' tum render'larin tek tablo halindeki ozeti (konsola yazilir).
    juce::Result run (const Options&, juce::String& summary);
}
