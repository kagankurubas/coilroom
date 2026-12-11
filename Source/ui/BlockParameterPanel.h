#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "PluginProcessor.h"

// Secili blogun paneli: deri kapli kasa, vidali baslik ve blogun renginde
// firca izli metal plaka (Amp'te pirinc). Parametreler otomatik olarak
// kontrole cevrilir:
//   AudioParameterChoice -> en fazla 4 secenekse LED'li secim kutusu
//                           ("MODEL" gibi), daha fazlaysa acilir liste
//   AudioParameterBool   -> LED anahtar (hepsi tek kutuda)
//   digerleri            -> knob (adi ustte, degeri altta)
// Kutular solda, knob'lar sagda. Blogun parametreleri "<blockId>_" onekiyle
// bulunur ("_enabled" haric; o pedalda). Yeni bloklar boylece ek UI kodu
// olmadan gorunur.
//
// Blok bir parametreyi secili tipte kullanmiyorsa (EffectBlock::isParameterRelevant,
// or. Mod=Rotary iken Rate/Mix) kontrol soluk ve devre disi gosterilir; 5 Hz
// timer tip degisimini izler.
class BlockParameterPanel final : public juce::Component,
                                  private juce::Timer
{
public:
    // extraComponent: parametreyle ifade edilemeyen bir kontrol (or. IR dosya
    // secici). Verilirse kutularin basina, extraWidth genisliginde yerlesir.
    BlockParameterPanel (MultiFxProcessor&, int blockIndex,
                         std::unique_ptr<juce::Component> extraComponent = nullptr,
                         const juce::String& extraLabel = {}, int extraWidth = 0);
    ~BlockParameterPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    // Plakadaki koyu, gomulu kutu: baslik + icerik.
    struct Box
    {
        juce::String title;
        std::unique_ptr<juce::Component> content;
        int width = 0;
        int contentHeight = 0; // 0: kutu plakanin yuksekligini doldurur
        juce::Rectangle<int> bounds;
    };

    struct Knob
    {
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> name;
    };

    // Gecerliligi izlenen kontrol (soluk/normal).
    struct Relevance
    {
        juce::Component* component = nullptr;
        juce::Component* label = nullptr;
        juce::String parameterId;
    };

    void timerCallback() override;
    juce::Rectangle<int> plateBounds() const;

    const EffectBlock& block;
    const juce::String title;
    std::vector<Box> boxes;
    std::vector<Knob> knobs;
    std::vector<Relevance> relevance;
    std::vector<int> separatorXs; // knob'lar arasi ayirici cizgiler

    // Attachment'lar kontrol'lerden SONRA: once onlar yok edilmeli.
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>>   sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>>   buttonAttachments;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BlockParameterPanel)
};
