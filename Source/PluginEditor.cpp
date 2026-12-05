#include "PluginEditor.h"
#include "Parameters.h"

MultiFxEditor::MultiFxEditor (MultiFxProcessor& p)
    : AudioProcessorEditor (&p),
      inputMeter  (p.getInputMeter()),
      outputMeter (p.getOutputMeter()),
      chainView (p),
      inputAttachment  (p.getParameters(), Params::ID::inputGain.getParamID(),  inputKnob),
      outputAttachment (p.getParameters(), Params::ID::outputGain.getParamID(), outputKnob)
{
    setUpKnob (inputKnob,  inputLabel,  "INPUT");
    setUpKnob (outputKnob, outputLabel, "OUTPUT");

    for (auto* c : std::initializer_list<juce::Component*> { &inputKnob, &inputLabel,
                                                              &outputKnob, &outputLabel,
                                                              &inputMeter, &outputMeter,
                                                              &chainView })
        addAndMakeVisible (c);

    setSize (900, 300);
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

    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("Bloklari surukleyerek siralayin",
                chainView.getBounds().translated (0, chainView.getHeight() / 2 + 8),
                juce::Justification::centred);
}

void MultiFxEditor::resized()
{
    auto area = getLocalBounds().reduced (16);
    area.removeFromTop (32); // baslik

    constexpr int meterWidth  = 18;
    constexpr int knobColumn  = 110;

    inputMeter.setBounds  (area.removeFromLeft  (meterWidth));
    outputMeter.setBounds (area.removeFromRight (meterWidth));
    area.reduce (8, 0);

    auto layoutKnob = [] (juce::Rectangle<int> column, juce::Label& label, juce::Slider& knob)
    {
        column = column.withSizeKeepingCentre (column.getWidth(), juce::jmin (column.getHeight(), 150));
        label.setBounds (column.removeFromTop (24));
        knob.setBounds (column.reduced (4));
    };

    layoutKnob (area.removeFromLeft  (knobColumn), inputLabel,  inputKnob);
    layoutKnob (area.removeFromRight (knobColumn), outputLabel, outputKnob);

    chainView.setBounds (area.reduced (16, 0).withSizeKeepingCentre (area.getWidth() - 32, 120));
}
