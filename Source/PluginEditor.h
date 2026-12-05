#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/LevelMeter.h"

class MultiFxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MultiFxEditor (MultiFxProcessor&);
    ~MultiFxEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    static void setUpKnob (juce::Slider&, juce::Label&, const juce::String& name);

    MultiFxProcessor& processorRef;

    juce::Slider inputKnob, outputKnob;
    juce::Label  inputLabel, outputLabel;

    LevelMeter inputMeter, outputMeter;

    // Attachment'lar slider'lardan SONRA tanimli olmali: uyeler ters sirada
    // yok edilir, attachment slider'dan once yok edilmeli.
    SliderAttachment inputAttachment, outputAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultiFxEditor)
};
