#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/AiToneView.h"
#include "ui/BlockParameterPanel.h"
#include "ui/ChainView.h"
#include "ui/CoilroomLookAndFeel.h"
#include "ui/BlockExtras.h"
#include "ui/LevelMeter.h"
#include "ui/PresetBar.h"
#include "ui/TunerView.h"

// Coilroom'un penceresi (1040x600, tasarim "I2"): koyu ust menu (giris secici,
// Tuner, AI ile ton, logo, preset'ler), gosterge + knob | pedallar | knob +
// gosterge, altta secili blogun paneli.
//
// DragAndDropContainer: ChainView'daki pedallarin suruklenebilmesi icin.
class MultiFxEditor final : public juce::AudioProcessorEditor,
                            public juce::DragAndDropContainer
{
public:
    explicit MultiFxEditor (MultiFxProcessor&);
    ~MultiFxEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    static constexpr int headerHeight = 58;

    static void setUpKnob (juce::Slider&, juce::Label&, const juce::String& name);
    void layOutLevelColumn (juce::Rectangle<int> column, juce::Label&, juce::Slider&);
    void showBlockPanel (int blockIndex);
    void setTunerVisible (bool shouldShow); // tuner, blok panelinin yerinde
    void showAiTone();                      // "AI ile ton" karti, editorun ustunde

    // Ilk uye: tum alt bilesenler bunu kullanir, en son yok edilmeli. Editorler
    // arasinda paylasilir; varsayilan LookAndFeel de (dialoglar, menuler) budur.
    juce::SharedResourcePointer<CoilroomLookAndFeel> lookAndFeel;
    static int openEditors; // varsayilan LookAndFeel'i son pencere geri alir

    MultiFxProcessor& processorRef;

    juce::Slider inputKnob, outputKnob;
    juce::Label  inputLabel, outputLabel;

    LevelMeter inputMeter, outputMeter;
    ChainView chainView;
    PresetBar presetBar;
    std::unique_ptr<BlockParameterPanel> blockPanel; // secili blogun kontrolleri
    juce::TextButton tunerButton { "Tuner" };
    std::unique_ptr<TunerView> tunerView;            // varken tuner girisi acik
    juce::TextButton aiToneButton { "AI ile ton" };
    std::unique_ptr<AiToneView> aiToneView;          // acikken tum editoru kaplar
    juce::Rectangle<int> blockPanelArea;
    juce::Rectangle<int> chainRow;               // gostergeler + pedallar
    std::array<int, 2> chainSeparatorXs {};      // pedallarin iki yanindaki ince cizgiler
    juce::TooltipWindow tooltipWindow { this, 700 };

    // Gitarin hangi giriste oldugu (sadece giris stereo iken gorunur).
    juce::ComboBox inputChannelBox;

    // Attachment'lar slider'lardan SONRA tanimli olmali: uyeler ters sirada
    // yok edilir, attachment slider'dan once yok edilmeli.
    SliderAttachment inputAttachment, outputAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputChannelAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultiFxEditor)
};
