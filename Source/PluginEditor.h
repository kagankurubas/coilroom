#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/ChainView.h"
#include "ui/LevelMeter.h"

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

    juce::Slider inputKnob, outputKnob;
    juce::Label  inputLabel, outputLabel;

    LevelMeter inputMeter, outputMeter;
    ChainView chainView;

    // Attachment'lar slider'lardan SONRA tanimli olmali: uyeler ters sirada
    // yok edilir, attachment slider'dan once yok edilmeli.
    SliderAttachment inputAttachment, outputAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultiFxEditor)
};
