#include "ui/BlockParameterPanel.h"

BlockParameterPanel::BlockParameterPanel (MultiFxProcessor& processor, int blockIndex,
                                          std::unique_ptr<juce::Component> extraComponent,
                                          const juce::String& extraLabel, int extraWidth)
    : block (processor.getChain().getBlock (blockIndex))
{
    title = block.getName();

    if (extraComponent != nullptr)
    {
        Control control;
        control.component = std::move (extraComponent);
        control.label = std::make_unique<juce::Label> (juce::String(), extraLabel.toUpperCase());
        control.label->setJustificationType (juce::Justification::centredLeft);
        control.label->setFont (juce::FontOptions (12.0f, juce::Font::bold));
        control.width = extraWidth;

        addAndMakeVisible (*control.component);
        addAndMakeVisible (*control.label);
        controls.push_back (std::move (control));
    }

    const auto prefix    = block.getId() + "_";
    const auto enabledId = EffectChain::enabledParameterId (block).getParamID();

    for (auto* parameter : processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            if (ranged->getParameterID().startsWith (prefix) && ranged->getParameterID() != enabledId)
                addControlFor (*ranged, block.getName(), processor.getValueTreeState());

    timerCallback();
    startTimerHz (5);
}

void BlockParameterPanel::timerCallback()
{
    for (auto& control : controls)
    {
        if (control.parameterId.isEmpty())
            continue;

        const auto relevant = block.isParameterRelevant (control.parameterId);
        if (control.component->isEnabled() != relevant)
        {
            control.component->setEnabled (relevant);
            control.component->setAlpha (relevant ? 1.0f : 0.35f);
            control.label->setAlpha (relevant ? 1.0f : 0.35f);
        }
    }
}

void BlockParameterPanel::addControlFor (juce::RangedAudioParameter& parameter, const juce::String& blockName,
                                         juce::AudioProcessorValueTreeState& state)
{
    const auto id = parameter.getParameterID();
    Control control;
    control.parameterId = id;

    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (&parameter))
    {
        auto combo = std::make_unique<juce::ComboBox>();
        combo->addItemList (choice->choices, 1); // attachment item ID'lerinin 1'den baslamasini bekler
        comboAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *combo));
        control.component = std::move (combo);
        control.width = 140;
    }
    else if (dynamic_cast<juce::AudioParameterBool*> (&parameter) != nullptr)
    {
        auto button = std::make_unique<juce::ToggleButton>();
        buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, *button));
        control.component = std::move (button);
        control.width = 70;
    }
    else
    {
        auto slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag,
                                                       juce::Slider::TextBoxBelow);
        slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 18);
        sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *slider));
        control.component = std::move (slider);
        control.width = 86;
    }

    // Host'taki isim "Amp Gain"; panelde blok basligi zaten var -> "Gain".
    auto labelText = parameter.getName (64);
    if (labelText.startsWith (blockName + " "))
        labelText = labelText.substring (blockName.length() + 1);

    control.label = std::make_unique<juce::Label> (juce::String(), labelText.toUpperCase());
    control.label->setJustificationType (juce::Justification::centred);
    control.label->setFont (juce::FontOptions (12.0f, juce::Font::bold));

    addAndMakeVisible (*control.component);
    addAndMakeVisible (*control.label);
    controls.push_back (std::move (control));
}

void BlockParameterPanel::paint (juce::Graphics& g)
{
    g.setColour (juce::Colour (0xff1d2024));
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (16.0f, juce::Font::bold));
    g.drawText (title.toUpperCase(), getLocalBounds().reduced (14, 8).removeFromTop (22),
                juce::Justification::centredLeft);

    if (controls.empty())
    {
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.setFont (juce::FontOptions (13.0f));
        g.drawText ("Bu blok icin henuz parametre yok", getLocalBounds(), juce::Justification::centred);
    }
}

void BlockParameterPanel::resized()
{
    auto area = getLocalBounds().reduced (14, 8);
    area.removeFromTop (28); // baslik

    // Cok kontrollu bloklar (EQ) tek satira sigmazsa knob'lar daralir
    // (combo/toggle/ozel bilesen sabit kalir).
    constexpr int gap = 10, minKnobWidth = 62;
    int fixedWidth = 0, knobWidth = 0;
    for (const auto& control : controls)
        (dynamic_cast<juce::Slider*> (control.component.get()) != nullptr ? knobWidth : fixedWidth) += control.width + gap;

    const auto knobSpace = area.getWidth() - fixedWidth;
    const auto knobScale = knobWidth > knobSpace && knobWidth > 0 ? (float) knobSpace / (float) knobWidth : 1.0f;

    for (auto& control : controls)
    {
        const auto isKnob = dynamic_cast<juce::Slider*> (control.component.get()) != nullptr;
        const auto width = isKnob ? juce::jmax (minKnobWidth, (int) ((control.width + gap) * knobScale) - gap)
                                  : control.width;
        auto column = area.removeFromLeft (width);
        area.removeFromLeft (gap);

        control.label->setBounds (column.removeFromTop (20));

        // Combo/toggle tek satir yuksekliginde; knob ve ozel bilesen tum sutunu kullanir.
        const auto isSingleRow = dynamic_cast<juce::ComboBox*> (control.component.get()) != nullptr
                              || dynamic_cast<juce::ToggleButton*> (control.component.get()) != nullptr;
        control.component->setBounds (isSingleRow ? column.withSizeKeepingCentre (column.getWidth(), 26)
                                                  : column);
    }
}
