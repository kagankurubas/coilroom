#include "PluginEditor.h"
#include "Parameters.h"

MultiFxEditor::MultiFxEditor (MultiFxProcessor& p)
    : AudioProcessorEditor (&p),
      processorRef (p),
      inputMeter  (p.getInputMeter()),
      outputMeter (p.getOutputMeter()),
      chainView (p),
      presetBar (p.getPresetManager()),
      inputAttachment  (p.getValueTreeState(), Params::ID::inputGain.getParamID(),  inputKnob),
      outputAttachment (p.getValueTreeState(), Params::ID::outputGain.getParamID(), outputKnob)
{
    setUpKnob (inputKnob,  inputLabel,  "INPUT");
    setUpKnob (outputKnob, outputLabel, "OUTPUT");

    for (auto* c : std::initializer_list<juce::Component*> { &inputKnob, &inputLabel,
                                                              &outputKnob, &outputLabel,
                                                              &inputMeter, &outputMeter,
                                                              &chainView, &presetBar })
        addAndMakeVisible (c);

    chainView.onBlockSelected = [this] (int blockIndex) { showBlockPanel (blockIndex); };

    tunerButton.setClickingTogglesState (true);
    tunerButton.setTooltip ("Akort (blok panelinin yerinde acilir)");
    tunerButton.setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff4caf50));
    tunerButton.onClick = [this] { setTunerVisible (tunerButton.getToggleState()); };
    addAndMakeVisible (tunerButton);

    aiToneButton.setTooltip ("Sesi bir yapay zekaya tarif edin, preset'i o yazsin");
    aiToneButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4fa3d1).darker (0.45f));
    aiToneButton.setWantsKeyboardFocus (false);
    aiToneButton.onClick = [this] { showAiTone(); };
    addAndMakeVisible (aiToneButton);
    presetBar.onShowAiTone = [this] { showAiTone(); };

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

void MultiFxEditor::showAiTone()
{
    if (aiToneView != nullptr)
        return;

    AiToneView::Actions actions;
    actions.promptText = [] { return PresetBar::aiPromptText(); };
    actions.importFromClipboard = [this] { presetBar.importFromClipboard(); };
    // Kart kendi dugmesinin onClick'i icinden kapatilir: silme bir sonraki
    // mesaj dongusune birakilir (kendi callback'i icinde silinmesin).
    actions.close = [safe = juce::Component::SafePointer<MultiFxEditor> (this)]
    {
        juce::MessageManager::callAsync ([safe]
        {
            if (safe != nullptr)
                safe->aiToneView.reset();
        });
    };

    aiToneView = std::make_unique<AiToneView> (std::move (actions));
    addAndMakeVisible (*aiToneView);
    aiToneView->setBounds (getLocalBounds());
    aiToneView->grabKeyboardFocus(); // Esc karti kapatsin (bkz. AiToneView.h)
}

void MultiFxEditor::setTunerVisible (bool shouldShow)
{
    tunerButton.setToggleState (shouldShow, juce::dontSendNotification);

    if (shouldShow && tunerView == nullptr)
    {
        tunerView = std::make_unique<TunerView> (processorRef);
        addAndMakeVisible (*tunerView);
        tunerView->setBounds (blockPanelArea);
    }
    else if (! shouldShow)
    {
        tunerView.reset(); // tuner girisi (ve Mute) kapanir
    }

    if (blockPanel != nullptr)
        blockPanel->setVisible (! shouldShow);

    chainView.setSelectionVisible (! shouldShow);
}

void MultiFxEditor::showBlockPanel (int blockIndex)
{
    setTunerVisible (false); // blok secmek tuner'i kapatir

    // Parametreyle ifade edilemeyen bloga ozel kontroller (bkz. BlockExtras.cpp).
    auto extra = createBlockExtra (processorRef.getChain().getBlock (blockIndex), processorRef.getValueTreeState());

    blockPanel = std::make_unique<BlockParameterPanel> (processorRef, blockIndex,
                                                        std::move (extra.component), extra.label, extra.width);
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
    // AI dugmesi ile preset bar arasindaki bosluga ortalanir (preset bar genis).
    const auto titleArea = juce::Rectangle<int>::leftTopRightBottom (aiToneButton.getRight(), tunerButton.getY(),
                                                                     presetBar.getX(), tunerButton.getBottom());
    g.drawText ("MultiFX", titleArea, juce::Justification::centred);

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

    // Sagda preset secici.
    presetBar.setBounds (header.removeFromRight (476).withSizeKeepingCentre (476, 26));

    header.removeFromLeft (12);
    tunerButton.setBounds (header.removeFromLeft (70).withSizeKeepingCentre (70, 26));
    header.removeFromLeft (8);
    aiToneButton.setBounds (header.removeFromLeft (90).withSizeKeepingCentre (90, 26));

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
    if (tunerView != nullptr)
        tunerView->setBounds (blockPanelArea);
    if (aiToneView != nullptr)
        aiToneView->setBounds (getLocalBounds());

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
