#include "PluginEditor.h"
#include "Parameters.h"

MultiFxEditor::MultiFxEditor (MultiFxProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      inputMeter  (p.getInputMeter()),
      outputMeter (p.getOutputMeter()),
      chainView (p),
      inputAttachment  (p.getValueTreeState(), Params::ID::inputGain.getParamID(),  inputKnob),
      outputAttachment (p.getValueTreeState(), Params::ID::outputGain.getParamID(), outputKnob)
{
    setUpKnob (inputKnob,  inputLabel,  "INPUT");
    setUpKnob (outputKnob, outputLabel, "OUTPUT");

    for (auto* c : std::initializer_list<juce::Component*> { &inputKnob, &inputLabel,
                                                              &outputKnob, &outputLabel,
                                                              &inputMeter, &outputMeter,
                                                              &chainView })
        addAndMakeVisible (c);

    chainView.onBlockSelected = [this] (int blockIndex) { showBlockPanel (blockIndex); };

    if (p.getTotalNumInputChannels() > 1)
    {
        // Ogeler attachment'tan ONCE eklenmeli (ID'ler 1'den baslar).
        inputChannelBox.addItemList ({ "Input 1", "Input 2" }, 1);
        inputChannelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            p.getValueTreeState(), Params::ID::inputChannel.getParamID(), inputChannelBox);

        inputChannelLabel.setText ("Gitar girisi:", juce::dontSendNotification);
        inputChannelLabel.setJustificationType (juce::Justification::centredRight);

        addAndMakeVisible (inputChannelLabel);
        addAndMakeVisible (inputChannelBox);
    }

    setSize (1040, 470);

    // Acilista Amp blogunu sec (yoksa ilk blogu).
    const auto ampIndex = p.getChain().getBlockIds().indexOf ("amp");
    chainView.setSelectedBlock (juce::jmax (0, ampIndex));
}

void MultiFxEditor::showBlockPanel (int blockIndex)
{
    // Parametreyle ifade edilemeyen blok kontrolleri burada eklenir.
    std::unique_ptr<juce::Component> extra;
    juce::String extraLabel;
    int extraWidth = 0;

    if (auto* cab = dynamic_cast<CabBlock*> (&processorRef.getChain().getBlock (blockIndex)))
    {
        extra = std::make_unique<IrLoaderView> (*cab);
        extraLabel = "Impulse Response";
        extraWidth = 260;
    }

    blockPanel = std::make_unique<BlockParameterPanel> (processorRef, blockIndex,
                                                        std::move (extra), extraLabel, extraWidth);
    addAndMakeVisible (*blockPanel);
    blockPanel->setBounds (blockPanelArea);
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
    g.drawText ("Siralamak icin surukleyin, ayarlari icin tiklayin",
                chainView.getBounds().withY (chainView.getBottom() + 4).withHeight (18),
                juce::Justification::centred);
}

void MultiFxEditor::resized()
{
    auto area = getLocalBounds().reduced (16);

    // Baslik satiri; solunda giris secici.
    auto header = area.removeFromTop (32);
    auto inputSelector = header.removeFromLeft (220).withSizeKeepingCentre (220, 24);
    inputChannelLabel.setBounds (inputSelector.removeFromLeft (100));
    inputChannelBox.setBounds (inputSelector);

    constexpr int meterWidth  = 18;
    constexpr int knobColumn  = 110;

    inputMeter.setBounds  (area.removeFromLeft  (meterWidth));
    outputMeter.setBounds (area.removeFromRight (meterWidth));
    area.reduce (8, 0);

    // Alt kisim: secili blogun parametre paneli.
    blockPanelArea = area.removeFromBottom (190);
    area.removeFromBottom (12);

    if (blockPanel != nullptr)
        blockPanel->setBounds (blockPanelArea);

    // Ust kisim: input knob | zincir | output knob
    auto layoutKnob = [] (juce::Rectangle<int> column, juce::Label& label, juce::Slider& knob)
    {
        column = column.withSizeKeepingCentre (column.getWidth(), juce::jmin (column.getHeight(), 150));
        label.setBounds (column.removeFromTop (24));
        knob.setBounds (column.reduced (4));
    };

    layoutKnob (area.removeFromLeft  (knobColumn), inputLabel,  inputKnob);
    layoutKnob (area.removeFromRight (knobColumn), outputLabel, outputKnob);

    chainView.setBounds (area.reduced (16, 0).withSizeKeepingCentre (area.getWidth() - 32, 110)
                             .translated (0, -10));
}
