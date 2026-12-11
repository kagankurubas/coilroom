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

// Coilroom'un arayuzu (tasarim "I2"): koyu ust menu (giris secici, Tuner, AI ile
// ton, logo, preset'ler), gosterge + knob | pedallar | knob + gosterge, altta
// secili blogun paneli. Her zaman width x height (mantiksal piksel) boyutunda
// yerlesir; editor (PluginEditor) pencere boyutuna gore olcekler.
//
// DragAndDropContainer: ChainView'daki pedallarin suruklenebilmesi icin.
class MainView final : public juce::Component,
                       public juce::DragAndDropContainer
{
public:
    static constexpr int width = 1040, height = 600;

    explicit MainView (MultiFxProcessor&);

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

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainView)
};
