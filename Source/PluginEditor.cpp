#include "PluginEditor.h"
#include "Utf8.h"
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
    setLookAndFeel (&*lookAndFeel);
    juce::LookAndFeel::setDefaultLookAndFeel (&*lookAndFeel); // dialoglar ve menuler
    ++openEditors;

    setUpKnob (inputKnob,  inputLabel,  "INPUT");
    setUpKnob (outputKnob, outputLabel, "OUTPUT");

    for (auto* c : std::initializer_list<juce::Component*> { &inputKnob, &inputLabel,
                                                              &outputKnob, &outputLabel,
                                                              &inputMeter, &outputMeter,
                                                              &chainView, &presetBar })
        addAndMakeVisible (c);

    chainView.onBlockSelected = [this] (int blockIndex) { showBlockPanel (blockIndex); };

    tunerButton.setClickingTogglesState (true);
    tunerButton.setTooltip (utf8 ("Akort (blok panelinin yerinde açılır)"));
    tunerButton.setWantsKeyboardFocus (false);
    tunerButton.getProperties().set ("icon", (int) Theme::Icon::tuner);
    tunerButton.onClick = [this] { setTunerVisible (tunerButton.getToggleState()); };
    addAndMakeVisible (tunerButton);

    aiToneButton.setTooltip (utf8 ("Sesi bir yapay zekâya tarif edin, preset'i o yazsın"));
    aiToneButton.getProperties().set ("accent", true);
    aiToneButton.getProperties().set ("icon", (int) Theme::Icon::aiTone);
    aiToneButton.setWantsKeyboardFocus (false);
    aiToneButton.onClick = [this] { showAiTone(); };
    addAndMakeVisible (aiToneButton);
    presetBar.onShowAiTone = [this] { showAiTone(); };

    if (p.getTotalNumInputChannels() > 1)
    {
        // Ogeler attachment'tan ONCE eklenmeli (ID'ler 1'den baslar).
        inputChannelBox.addItemList ({ utf8 ("Gitar girişi: Input 1"), utf8 ("Gitar girişi: Input 2") }, 1);
        inputChannelBox.setTooltip (utf8 ("Gitarın bağlı olduğu ses kartı girişi"));
        inputChannelAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            p.getValueTreeState(), Params::ID::inputChannel.getParamID(), inputChannelBox);

        addAndMakeVisible (inputChannelBox);
    }

    setSize (1040, 600);

    // Acilista Amp blogunu sec (yoksa ilk blogu).
    const auto ampIndex = p.getChain().getBlockIds().indexOf ("amp");
    chainView.setSelectedBlock (juce::jmax (0, ampIndex));
}

int MultiFxEditor::openEditors = 0; // sadece message thread

MultiFxEditor::~MultiFxEditor()
{
    setLookAndFeel (nullptr);
    // Son Coilroom penceresi kapaniyorsa varsayilan LookAndFeel geri alinir
    // (paylasilan nesne birazdan yok edilecek).
    if (--openEditors == 0)
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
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
    knob.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 100, 22);
    knob.getProperties().set ("valueFont", 14.5);
    knob.setWantsKeyboardFocus (false);
    CoilroomLookAndFeel::setUpRotary (knob);

    label.setText (name, juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (Theme::serif (15.5f).withExtraKerningFactor (0.08f));
    label.setColour (juce::Label::textColourId, Theme::Colours::text);
}

void MultiFxEditor::paint (juce::Graphics& g)
{
    g.fillAll (Theme::Colours::background);

    // Pedal satiri: hafif greny doku ve pedallarin iki yanindaki ince cizgiler.
    Theme::fillTexture (g, chainRow.toFloat(), Theme::Texture::grain, 0.18f);
    for (auto x : chainSeparatorXs)
    {
        const auto top = (float) chainRow.getCentreY() - 75.0f;
        juce::ColourGradient line (juce::Colour (0xff3a3631).withAlpha (0.0f), 0.0f, top,
                                   juce::Colour (0xff3a3631).withAlpha (0.0f), 0.0f, top + 150.0f, false);
        line.addColour (0.5, juce::Colour (0xff3a3631));
        g.setGradientFill (line);
        g.fillRect ((float) x, top, 1.0f, 150.0f);
    }

    // Ust menu: koyu zemin, altta golge.
    const auto header = getLocalBounds().removeFromTop (headerHeight).toFloat();
    g.setGradientFill (juce::ColourGradient::vertical (Theme::Colours::headerTop, header.getY(),
                                                       Theme::Colours::background, header.getBottom()));
    g.fillRect (header);
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::black.withAlpha (0.6f), header.getBottom(),
                                                       juce::Colours::transparentBlack, header.getBottom() + 8.0f));
    g.fillRect (header.withY (header.getBottom()).withHeight (8.0f));
    g.setColour (Theme::Colours::divider);
    g.fillRect (header.withY (header.getBottom() - 1.0f).withHeight (1.0f));

    // Logo ve ad: AI dugmesi ile preset bar arasindaki bosluga ortali.
    const auto titleFont = Theme::serif (32.0f);
    const juce::String name ("Coilroom");
    const auto nameWidth = juce::GlyphArrangement::getStringWidth (titleFont, name);
    constexpr float logoSize = 34.0f, logoGap = 9.0f;

    const auto space = juce::Rectangle<float>::leftTopRightBottom ((float) aiToneButton.getRight(), header.getY(),
                                                                    (float) presetBar.getX(), header.getBottom());
    auto group = space.withSizeKeepingCentre (logoSize + logoGap + nameWidth + 4.0f, header.getHeight());

    Theme::drawLogo (g, group.removeFromLeft (logoSize).withSizeKeepingCentre (logoSize, logoSize));
    group.removeFromLeft (logoGap);

    g.setFont (titleFont);
    g.setColour (juce::Colours::black);
    g.drawText (name, group.translated (0.0f, 2.0f), juce::Justification::centredLeft, false);
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colour (0xfff6ead0), group.getCentreY() - 13.0f,
                                                       juce::Colour (0xffc98a52), group.getCentreY() + 11.0f));
    g.drawText (name, group, juce::Justification::centredLeft, false);
}

void MultiFxEditor::layOutLevelColumn (juce::Rectangle<int> column, juce::Label& label, juce::Slider& knob)
{
    // Ad, knob (88 px) ve altinda deger.
    column = column.withSizeKeepingCentre (column.getWidth(), 22 + 4 + 88 + 22);
    label.setBounds (column.removeFromTop (22));
    column.removeFromTop (4);
    knob.setBounds (column);
}

void MultiFxEditor::resized()
{
    auto area = getLocalBounds();

    // Ust menu: giris secici, Tuner, AI ile ton | logo | preset'ler.
    auto header = area.removeFromTop (headerHeight).reduced (14, 0);
    const auto row = [&header] (int width) { auto r = header.removeFromLeft (width).withSizeKeepingCentre (width, 34); header.removeFromLeft (8); return r; };

    if (inputChannelBox.isVisible())
        inputChannelBox.setBounds (row (178));
    tunerButton.setBounds (row (96));
    aiToneButton.setBounds (row (128));

    presetBar.setBounds (header.removeFromRight (PresetBar::preferredWidth).withSizeKeepingCentre (PresetBar::preferredWidth, 34));

    // Pedal satiri: gosterge | INPUT | pedallar | OUTPUT | gosterge.
    chainRow = area.removeFromTop (206);
    auto chain = chainRow.reduced (14, 0);
    constexpr int meterWidth = 40, meterHeight = 160, levelColumn = 100, gap = 8;

    inputMeter.setBounds  (chain.removeFromLeft  (meterWidth).withSizeKeepingCentre (meterWidth, meterHeight));
    chain.removeFromLeft (gap - 3);
    layOutLevelColumn (chain.removeFromLeft (levelColumn), inputLabel, inputKnob);

    outputMeter.setBounds (chain.removeFromRight (meterWidth).withSizeKeepingCentre (meterWidth, meterHeight));
    chain.removeFromRight (gap - 3);
    layOutLevelColumn (chain.removeFromRight (levelColumn), outputLabel, outputKnob);

    chain.removeFromLeft (gap);
    chain.removeFromRight (gap);
    chainSeparatorXs = { chain.getX(), chain.getRight() - 1 };
    chainView.setBounds (chain);

    // Alt kisim: secili blogun paneli (Tuner da burada acilir).
    blockPanelArea = area.withTrimmedLeft (10).withTrimmedRight (10).withTrimmedBottom (10);

    if (blockPanel != nullptr)
        blockPanel->setBounds (blockPanelArea);
    if (tunerView != nullptr)
        tunerView->setBounds (blockPanelArea);
    if (aiToneView != nullptr)
        aiToneView->setBounds (getLocalBounds());
}
