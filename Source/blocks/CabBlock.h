#pragma once

#include "chain/EffectBlock.h"
#include "dsp/Biquad.h"

#include <array>
#include <atomic>
#include <mutex>
#include <optional>

// Kabin simulasyonu: impulse response (IR) ile convolution.
//
// Convolution, sinyali IR'in her ornegiyle "yankilayip" toplar; sonuc, sinyalin
// IR'i kaydedilen kabin + mikrofondan gecmis hali olur. Hoparlorun tizleri
// kesmesi, distortion'in cizirtisini muzikal bir sese ceviren asil seydir.
//
// IR yukleme akisi (realtime-safe):
//   1. Message thread dosyayi okur, dogrular ve bir AudioBuffer'a koyar.
//   2. Buffer, SpinLock ile korunan "pending" yuvaya birakilir.
//   3. Audio thread her block basinda yuvayi TRY-lock ile kontrol eder (asla
//      beklemez), buffer'i juce::dsp::Convolution'a tasir (move: allocation yok).
//   4. Convolution yeni IR'i kendi arka plan thread'inde hazirlar ve eskisiyle
//      crossfade yaparak gecer (tik yok).
class CabBlock final : public EffectBlock
{
public:
    CabBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    juce::String getDescription() const override
    {
        return "Speaker cabinet (impulse response). Low/High Cut trim the speaker's range; Level in dB.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    void saveState (juce::ValueTree&) const override;
    void loadState (const juce::ValueTree&) override;

    //==============================================================================
    // Message thread (ya da host'un state thread'i). Audio thread'den CAGIRMAYIN.

    // Basariliysa bos string, degilse kullaniciya gosterilecek hata mesaji.
    juce::String loadImpulseResponseFile (const juce::File&);
    void useBuiltInImpulseResponse();

    juce::String getImpulseResponseName() const;
    juce::File getImpulseResponseFile() const;

    // IR degistikce artar; UI bunu yoklayarak etiketi gunceller.
    int getImpulseResponseVersion() const noexcept { return irVersion.load(); }

    // Teshis/test: aktif IR'in uzunlugu (ornek). Yukleme arka planda bittiginde degisir.
    int getCurrentIrSize() const { return convolution.getCurrentIRSize(); }

    static constexpr double maxIrSeconds = 1.0;

    struct ParameterSources
    {
        const std::atomic<float>* lowCutHz  = nullptr;
        const std::atomic<float>* highCutHz = nullptr;
        const std::atomic<float>* levelDb   = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

private:
    struct PendingIr
    {
        juce::AudioBuffer<float> buffer;
        double sampleRate = 0.0;
    };

    void setPending (PendingIr&&, const juce::File& file, const juce::String& displayName);
    void applyPendingImpulseResponse() noexcept;
    void updateFilters() noexcept;
    void snapSmoothers() noexcept;
    float read (const std::atomic<float>*, float fallback) const noexcept;

    static constexpr int controlBlockSize = 32;

    juce::dsp::Convolution convolution; // varsayilan: sifir gecikme

    juce::SpinLock pendingLock;
    std::optional<PendingIr> pending;
    std::atomic<bool> hasPending { false };

    mutable std::mutex infoMutex; // irFile ve irName icin (audio thread kullanmaz)
    juce::File irFile;
    juce::String irName;
    std::atomic<int> irVersion { 0 };

    ParameterSources parameterSources;

    double sampleRate = 44100.0;
    Biquad lowCut, highCut;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> lowCutHz { 20.0f }, highCutHz { 20000.0f }, level { 1.0f };
    std::array<float, controlBlockSize> ramp {};
};
