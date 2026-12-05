#include "PluginEditor.h"
#include "Parameters.h"

MultiFxEditor::MultiFxEditor (MultiFxProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      inputMeter  (p.getInputMeter()),
      outputMeter (p.getOutputMeter()),
      inputAttachment  (p.getParameters(), Params::ID::inputGain.getParamID(),  inputKnob),
      outputAttachment (p.getParameters(), Params::ID::outputGain.getParamID(), outputKnob)
{
    setUpKnob (inputKnob,  inputLabel,  "INPUT");
    setUpKnob (outputKnob, outputLabel, "OUTPUT");

    for (auto* c : std::initializer_list<juce::Component*> { &inputKnob, &inputLabel,
                                                              &outputKnob, &outputLabel,
                                                              &inputMeter, &outputMeter })
        addAndMakeVisible (c);

    setSize (440, 300);
}

void MultiFxEditor::setUpKnob (juce::Slider& knob, juce::Label& label, const juce::String& name)
{
    knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (14.0f, juce::Font::bold));
}

void MultiFxEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff24272b));

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("MultiFX", getLocalBounds().removeFromTop (40), juce::Justification::centred);
}

void MultiFxEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (32); // baslik

    constexpr int meterWidth = 18;
    inputMeter.setBounds  (area.removeFromLeft  (meterWidth));
    outputMeter.setBounds (area.removeFromRight (meterWidth));
    area.reduce (12, 0);

    auto layoutKnob = [] (juce::Rectangle<int> column, juce::Label& label, juce::Slider& knob)
    {
        label.setBounds (column.removeFromTop (24));
        knob.setBounds (column.reduced (4));
    };

    const auto columnWidth = area.getWidth() / 2;
    layoutKnob (area.removeFromLeft (columnWidth), inputLabel, inputKnob);
    layoutKnob (area, outputLabel, outputKnob);
}
