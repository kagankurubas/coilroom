#pragma once

#include "reverb/ReverbAlgorithm.h"

#include <array>

// Room / Hall: 8 hatli Feedback Delay Network (FDN).
//
//   in -> diffusion (4 allpass) --+--> [8 gecikme hatti] --> damping --> * g_i --+
//      |                          ^                                             |
//      |                          +------- Householder matris <-----------------+
//      +-> erken yansimalar (tap'li gecikme) --------------------------------> + --> L / R
//
// - Hat uzunluklari birbirine "asal" secilir: yansimalar ust uste binip
//   metalik bir tinlama yapmaz. Size bunlari olcekler (oda <-> salon).
// - Householder matrisi (I - 2/N * 11^T) enerji kaybetmez; her hatta tum
//   hatlarin karisimini geri besler (yogun kuyruk). Sonumu g_i belirler:
//   g_i = 10^(-3 * D_i / (sr * RT60)) -> her hat RT60 surede 60 dB soner.
// - Damping: her hatta tek kutuplu LPF; tizler baslardan hizli soner (gercek
//   odalarda hava ve yuzeyler tizleri yutar).
// - Hatlar hafifce modulasyonlu (yavas, farkli hizlarda): sabit rezonanslar
//   dagilir, kuyruk "zil" gibi tinlamaz.
// - Erken yansimalar: duvarlardan gelen ilk birkac yansima. Oda hissini
//   (boyut, yakinlik) en cok bunlar verir.
class FdnReverb final : public ReverbAlgorithm
{
public:
    struct Voicing
    {
        float size;              // hat uzunluklarinin olcegi (1 = salon)
        float diffusion;         // giris allpass kazanci
        float modulationMs;      // hat modulasyon derinligi
        float earlyLevel;        // erken yansima seviyesi
        float earlySpacing;      // erken yansima zamanlarinin olcegi
        float outputTrimDb;      // tipler arasi seviye dengesi
    };

    explicit FdnReverb (const Voicing&);

    void prepare (double sampleRate) override;
    void reset() noexcept override;
    void setSettings (const ReverbSettings&) noexcept override;
    void process (const float* input, float* wetLeft, float* wetRight, int numSamples) noexcept override;

    static constexpr int numLines = 8;
    static constexpr int numDiffusers = 4;
    static constexpr int numEarlyTaps = 6;

private:
    void updateLineGains() noexcept;

    const Voicing voicing;
    double sampleRate = 44100.0;
    ReverbSettings settings;

    std::array<ReverbAllpass, numDiffusers> diffusers;
    std::array<float, numDiffusers> diffuserSamples {};

    std::array<ReverbDelay, numLines> lines;
    std::array<float, numLines> lineSamples {}, lineGains {};
    std::array<OnePoleLowPass, numLines> damping;
    std::array<double, numLines> lfoPhase {}, lfoIncrement {};
    float modulationSamples = 0.0f;

    ReverbDelay earlyDelay;
    std::array<float, numEarlyTaps> earlyLeftSamples {}, earlyRightSamples {};
    OnePoleLowPass earlyToneLeft, earlyToneRight;

    float outputGain = 1.0f;
};
