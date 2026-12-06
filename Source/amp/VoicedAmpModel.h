#pragma once

#include "amp/AmpModel.h"
#include "dsp/Biquad.h"

#include <array>

// Bir amp'in karakterini belirleyen sayilar. Ayni DSP yapisi, farkli voicing
// ile clean'den metal'e kadar farkli amp'ler gibi davranir.
struct AmpVoicing
{
    // Distortion ONCESI: dusukleri kesmek "tight" (sikiya) bir ses verir,
    // cunku bas frekanslar clipping'e girince camurlu intermodulation uretir.
    float inputHighPassHz;

    // Distortion oncesi mid vurgusu (Tube Screamer mantigi): clipping'e giren
    // frekanslari sekillendirir. 0 dB = etkisiz.
    float preEmphasisHz, preEmphasisDb;

    // Gain knob'u 0..10 -> bu dB araligi.
    float preGainMinDb, preGainMaxDb;

    // Ardisik clipping stage sayisi (1..maxStages). Her stage bir tup katini
    // temsil eder; stage arttikca distortion daha yogun ve kompres olur.
    int numStages;
    float interStageGainDb;     // 2. ve sonraki stage'lere giris kazanci
    float interStageHighPassHz; // stage'ler arasi bas kesimi + DC temizligi

    // Stage'ler arasi tiz kesimi (gercek tup katlarindaki Miller kapasitansi /
    // bypass kondansatorleri gibi). Bir sonraki clipping'e giren "fizz"i
    // azaltir: daha yumusak distortion, akorlarda daha az sert
    // intermodulation, daha az aliasing. 0 = yok. Tek stage'li modelde etkisiz.
    float interStageLowPassHz;

    // Asimetrik clipping: tup gibi cift harmonikler (daha "sicak" ses).
    float bias;

    // Ton stack: mid knob'unun merkez frekansi.
    float midHz;

    // Distortion sonrasi tiz yumusatma. (Cab IR eklenince daha az gerekecek.)
    float postLowPassHz;

    // Modeller arasi seviye dengesi.
    float outputTrimDb;
};

// Waveshaper tabanli amp modeli:
//
//   in -> HPF -> pre-emphasis -> pre-gain -> [ 4x oversample -> N x (clip -> HPF) -> downsample ]
//      -> bass/mid/treble -> post LPF -> master -> out
//
// Oversampling neden: clipping yeni (cok yuksek) harmonikler uretir. Nyquist'i
// asan harmonikler asagi "katlanir" (aliasing) ve muzikal olmayan, metalik bir
// kirlilik olarak duyulur. 4x orneklemede harmonikler icin yer acilir, sonra
// filtrelenerek geri inilir.
//
// Yuksek gain'de clipping neredeyse kare dalga uretir; 4x yetmez (192 kHz'te
// ~170 kHz ustu armonikler yine katlanir). Bu yuzden clipping ayrica ADAA
// (antiderivative anti-aliasing) ile hesaplanir: f(x) tek noktada degil, iki
// ornek arasindaki ortalamasi olarak: (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1]),
// F = f'nin integrali. Bu, katlanan yuksek armonikleri buyuk olcude bastirir.
class VoicedAmpModel final : public AmpModel
{
public:
    static constexpr int maxStages = 3;

    explicit VoicedAmpModel (const AmpVoicing& voicingToUse);

    void prepare (const juce::dsp::ProcessSpec& spec) override;
    void reset() noexcept override;
    void setControls (const AmpControls& controls) noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept override;

private:
    // Kontrol degisimleri (filtre katsayilari) bu kadar ornekte bir guncellenir.
    static constexpr int controlBlockSize = 32;

    void processControlBlock (const juce::dsp::AudioBlock<float>& block) noexcept;
    void updateToneFilters() noexcept;
    float shape (float x) const noexcept;
    double shapeIntegral (double x) const noexcept;
    float shapeAntialiased (float x, float& previous) const noexcept;

    using GainSmoother = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative>;
    using DbSmoother   = juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>;

    static void applySmoothedGain (GainSmoother&, const juce::dsp::AudioBlock<float>&,
                                   std::array<float, controlBlockSize>& ramp) noexcept;

    const AmpVoicing voicing;
    double sampleRate = 44100.0;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;

    Biquad inputHighPass, preEmphasis;
    std::array<Biquad, maxStages> interStageHighPass;
    std::array<Biquad, maxStages> interStageLowPass; // son stage'den sonra kullanilmaz
    Biquad bassShelf, midPeak, trebleShelf, postLowPass;

    GainSmoother preGain { 1.0f }, outputGain { 1.0f };
    DbSmoother bassDb, midDb, trebleDb;

    float interStageGain = 1.0f;
    float biasOffset = 0.0f; // shape(0) = 0 olsun diye cikarilan sabit

    // ADAA: her stage ve kanal icin bir onceki giris ornegi.
    std::array<std::array<float, Biquad::maxChannels>, maxStages> previousStageInput {};
    std::array<float, controlBlockSize> rampScratch {};
};
