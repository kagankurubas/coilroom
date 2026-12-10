#pragma once

#include "amp/AmpModel.h"
#include "chain/EffectBlock.h"
#include "chain/TransitionFader.h"

#include <atomic>

// Amp blogu: model secici + ortak kontroller (Gain, Bass, Mid, Treble, Master).
//
// Tum modeller prepare'de hazirlanir; sadece aktif olan islenir. Model degisince
// TransitionFader ile ~10 ms kisilir, sessizken model degistirilip reset edilir,
// sonra tekrar acilir. Iki model ayni anda calismaz (CPU sabit kalir).
class AmpBlock final : public EffectBlock
{
public:
    AmpBlock();

    void addParameters (juce::AudioProcessorParameterGroup&) override;
    juce::String getDescription() const override
    {
        return "Amp model. Clean, Blues (edge of breakup), Crunch (classic rock), Metal (high gain). Gain = amount of distortion; Bass/Mid/Treble = tone stack; Master = output level.";
    }
    void attachParameters (juce::AudioProcessorValueTreeState&) override;

    void prepare (const juce::dsp::ProcessSpec&) override;
    void reset() noexcept override;
    void process (const juce::dsp::ProcessContextReplacing<float>&) noexcept override;

    // Parametre kaynaklari. attachParameters bunlari APVTS'ten doldurur;
    // testler kendi atomic'lerini baglayabilir. nullptr = varsayilan deger.
    struct ParameterSources
    {
        const std::atomic<float>* model  = nullptr;
        const std::atomic<float>* gain   = nullptr;
        const std::atomic<float>* bass   = nullptr;
        const std::atomic<float>* mid    = nullptr;
        const std::atomic<float>* treble = nullptr;
        const std::atomic<float>* master = nullptr;
    };

    void bindParameters (const ParameterSources& sources) noexcept { parameterSources = sources; }

    int getNumModels() const noexcept { return (int) models.size(); }

    // Teshis/test icin. Audio thread'in degeri; baska thread'den okumak yaris icerir.
    int getActiveModelIndex() const noexcept { return activeModel; }

private:
    AmpControls readControls() const noexcept;
    int readRequestedModel() const noexcept;

    std::vector<AmpModelEntry> models;
    ParameterSources parameterSources;

    int activeModel = 0;
    TransitionFader modelFader;
};
