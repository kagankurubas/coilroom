#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/AiToneView.h"
#include "ui/BlockParameterPanel.h"
#include "ui/ChainView.h"
#include "ui/BlockExtras.h"
#include "ui/LevelMeter.h"
#include "ui/PresetBar.h"
#include "ui/TunerView.h"

// DragAndDropContainer: ChainView'daki blok kutucuklarinin suruklenebilmesi icin.
class MultiFxEditor final : public juce::AudioProcessorEditor,
                            public juce::DragAndDropContainer
{
public:
    explicit MultiFxEditor (MultiFxProcessor&);
    ~MultiFxEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    static void setUpKnob (juce::Slider&, juce::Label&, const juce::String& name);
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

    // Gitarin hangi giriste oldugu (sadece giris stereo iken gorunur).
    juce::Label inputChannelLabel;
    juce::ComboBox inputChannelBox;

    // Attachment'lar slider'lardan SONRA tanimli olmali: uyeler ters sirada
    // yok edilir, attachment slider'dan once yok edilmeli.
    SliderAttachment inputAttachment, outputAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> inputChannelAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultiFxEditor)
};
