#include "ui/BlockParameterPanel.h"
#include "Utf8.h"

#include "ui/CoilroomLookAndFeel.h"
#include "ui/Theme.h"

namespace
{
    constexpr int ledRow = 18, ledGap = 9;

    // Az secenekli bir AudioParameterChoice icin LED'li secim dugmeleri (iki sutun).
    class LedChoiceGroup final : public juce::Component
    {
    public:
        explicit LedChoiceGroup (juce::AudioParameterChoice& parameter)
            : attachment (parameter, [this] (float value) { show ((int) value); })
        {
            for (int i = 0; i < parameter.choices.size(); ++i)
            {
                auto* button = buttons.add (std::make_unique<juce::ToggleButton> (parameter.choices[i]));
                button->setWantsKeyboardFocus (false);
                button->onClick = [this, i] { attachment.setValueAsCompleteGesture ((float) i); show (i); };
                addAndMakeVisible (button);
            }
            attachment.sendInitialUpdate();
        }

        static int columnsFor (int count) { return count <= 1 ? 1 : 2; }
        static int heightFor (int count)
        {
            const auto rows = (count + columnsFor (count) - 1) / columnsFor (count);
            return rows * ledRow + (rows - 1) * ledGap;
        }

        void resized() override
        {
            const auto columns = columnsFor (buttons.size());
            const auto columnWidth = getWidth() / columns;
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setBounds ((i % columns) * columnWidth, (i / columns) * (ledRow + ledGap), columnWidth, ledRow);
        }

    private:
        void show (int index)
        {
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setToggleState (i == index, juce::dontSendNotification);
        }

        juce::OwnedArray<juce::ToggleButton> buttons;
        juce::ParameterAttachment attachment;
    };

    // Alt alta LED anahtarlar (blogun Bool parametreleri).
    class ToggleColumn final : public juce::Component
    {
    public:
        juce::ToggleButton& add (const juce::String& text)
        {
            auto* button = buttons.add (std::make_unique<juce::ToggleButton> (text));
            button->setWantsKeyboardFocus (false);
            addAndMakeVisible (button);
            return *button;
        }

        int heightNeeded() const { return buttons.size() * ledRow + (buttons.size() - 1) * ledGap; }

        void resized() override
        {
            for (int i = 0; i < buttons.size(); ++i)
                buttons[i]->setBounds (0, i * (ledRow + ledGap), getWidth(), ledRow);
        }

    private:
        juce::OwnedArray<juce::ToggleButton> buttons;
    };

    // "Amp Gain" -> "Gain": panel basligi blogun adini zaten gosteriyor.
    juce::String shortName (const juce::RangedAudioParameter& parameter, const juce::String& blockName)
    {
        auto text = parameter.getName (64);
        return text.startsWith (blockName + " ") ? text.substring (blockName.length() + 1) : text;
    }

    constexpr int headerHeight = 42, boxPadding = 12, boxTitle = 12, boxTitleGap = 10;
}

BlockParameterPanel::BlockParameterPanel (MultiFxProcessor& processor, int blockIndex,
                                          std::unique_ptr<juce::Component> extraComponent,
                                          const juce::String& extraLabel, int extraWidth)
    : block (processor.getChain().getBlock (blockIndex)),
      title (block.getName().toUpperCase())
{
    auto& state = processor.getValueTreeState();
    const auto style = Theme::blockStyle (block.getId());

    if (extraComponent != nullptr)
        boxes.push_back ({ extraLabel,  // BlockExtras buyuk harfle verir (Turkce I/İ dogru kalsin)
                           std::move (extraComponent), extraWidth, 0, {} });

    const auto prefix    = block.getId() + "_";
    const auto enabledId = EffectChain::enabledParameterId (block).getParamID();
    std::unique_ptr<ToggleColumn> toggles;

    for (auto* parameter : processor.getParameters())
    {
        auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged == nullptr || ! ranged->getParameterID().startsWith (prefix) || ranged->getParameterID() == enabledId)
            continue;

        const auto id = ranged->getParameterID();
        const auto name = shortName (*ranged, block.getName());

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (ranged))
        {
            if (choice->choices.size() <= 4)
            {
                auto group = std::make_unique<LedChoiceGroup> (*choice);
                const auto count = choice->choices.size();
                relevance.push_back ({ group.get(), nullptr, id });
                boxes.push_back ({ name.toUpperCase(), std::move (group), LedChoiceGroup::columnsFor (count) == 1 ? 116 : 212,
                                   LedChoiceGroup::heightFor (count), {} });
            }
            else
            {
                auto combo = std::make_unique<juce::ComboBox>();
                combo->addItemList (choice->choices, 1); // attachment item ID'lerinin 1'den baslamasini bekler
                comboAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (state, id, *combo));
                relevance.push_back ({ combo.get(), nullptr, id });
                boxes.push_back ({ name.toUpperCase(), std::move (combo), 120, 30, {} });
            }
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (ranged) != nullptr)
        {
            if (toggles == nullptr)
                toggles = std::make_unique<ToggleColumn>();

            auto& button = toggles->add (name);
            buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (state, id, button));
            relevance.push_back ({ &button, nullptr, id });
        }
        else
        {
            Knob knob;
            knob.slider = std::make_unique<juce::Slider> (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow);
            CoilroomLookAndFeel::setUpRotary (*knob.slider);
            knob.slider->setColour (juce::Slider::rotarySliderOutlineColourId, style.plateInk.withAlpha (0.9f));
            knob.slider->setColour (juce::Slider::textBoxTextColourId, style.plateInk);
            knob.slider->setWantsKeyboardFocus (false);
            sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, id, *knob.slider));

            knob.name = std::make_unique<juce::Label> (juce::String(), name);
            knob.name->setJustificationType (juce::Justification::centred);
            knob.name->setColour (juce::Label::textColourId, style.plateInk);
            knob.name->setInterceptsMouseClicks (false, false);

            relevance.push_back ({ knob.slider.get(), knob.name.get(), id });
            knobs.push_back (std::move (knob));
        }
    }

    if (toggles != nullptr)
    {
        const auto height = toggles->heightNeeded();
        boxes.push_back ({ "ANAHTARLAR", std::move (toggles), 136, height, {} });
    }

    for (auto& box : boxes)
        addAndMakeVisible (*box.content);
    for (auto& knob : knobs)
    {
        addAndMakeVisible (*knob.slider);
        addAndMakeVisible (*knob.name);
    }

    timerCallback();
    startTimerHz (5);
}

BlockParameterPanel::~BlockParameterPanel()
{
    stopTimer();
}

void BlockParameterPanel::timerCallback()
{
    for (auto& item : relevance)
    {
        const auto relevant = block.isParameterRelevant (item.parameterId);
        if (item.component->isEnabled() != relevant)
        {
            item.component->setEnabled (relevant);
            item.component->setAlpha (relevant ? 1.0f : 0.35f);
            if (item.label != nullptr)
                item.label->setAlpha (relevant ? 1.0f : 0.35f);
        }
    }
}

juce::Rectangle<int> BlockParameterPanel::plateBounds() const
{
    auto area = getLocalBounds().reduced (14, 0);
    area.removeFromTop (8 + headerHeight + 6);
    area.removeFromBottom (14);
    return area;
}

//==============================================================================
void BlockParameterPanel::paint (juce::Graphics& g)
{
    const auto style = Theme::blockStyle (block.getId());
    const auto bounds = getLocalBounds().toFloat();

    // Deri kapli kasa.
    juce::Path casePath;
    casePath.addRoundedRectangle (bounds, 12.0f);
    g.setColour (Theme::Colours::panel);
    g.fillPath (casePath);
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (casePath);
        Theme::fillTexture (g, bounds, Theme::Texture::leather, 0.22f);
    }
    g.setColour (juce::Colour (0xff050505));
    g.drawRoundedRectangle (bounds.reduced (1.0f), 12.0f, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine (2, 14.0f, bounds.getRight() - 14.0f);

    // Baslik: vida, cizgi, blok adi, cizgi, vida.
    auto header = getLocalBounds().reduced (18, 0).withTrimmedTop (8).removeFromTop (headerHeight).toFloat();
    Theme::drawScrew (g, { header.getX() + 7.0f, header.getCentreY() }, 6.5f);
    Theme::drawScrew (g, { header.getRight() - 7.0f, header.getCentreY() }, 6.5f);

    const auto titleFont = Theme::serif (34.0f).withExtraKerningFactor (0.06f);
    const auto titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, title) + 8.0f;
    const auto titleArea = header.withSizeKeepingCentre (titleWidth, header.getHeight());

    const auto lineY = header.getCentreY();
    const auto leftLine  = juce::Rectangle<float> (header.getX() + 30.0f, lineY - 1.0f, titleArea.getX() - 16.0f - header.getX() - 30.0f, 2.0f);
    const auto rightLine = juce::Rectangle<float> (titleArea.getRight() + 16.0f, lineY - 1.0f, header.getRight() - 30.0f - titleArea.getRight() - 16.0f, 2.0f);
    const juce::Colour lineColour (0xff8f7a52);
    g.setColour (juce::Colours::black);
    g.fillRect (leftLine.translated (0.0f, 1.0f));
    g.fillRect (rightLine.translated (0.0f, 1.0f));
    g.setGradientFill (juce::ColourGradient (lineColour.withAlpha (0.0f), leftLine.getX(), 0.0f, lineColour, leftLine.getRight(), 0.0f, false));
    g.fillRect (leftLine);
    g.setGradientFill (juce::ColourGradient (lineColour, rightLine.getX(), 0.0f, lineColour.withAlpha (0.0f), rightLine.getRight(), 0.0f, false));
    g.fillRect (rightLine);

    g.setFont (titleFont);
    g.setColour (juce::Colours::black);
    g.drawText (title, titleArea.translated (0.0f, 2.0f), juce::Justification::centred, false);
    g.setColour (Theme::Colours::cream);
    g.drawText (title, titleArea, juce::Justification::centred, false);

    // Firca izli metal plaka (blogun renginde; Amp'te pirinc).
    const auto plate = plateBounds().toFloat();
    juce::Path platePath;
    platePath.addRoundedRectangle (plate, 6.0f);
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (platePath);

        const auto c = style.plate;
        juce::ColourGradient metal (c.darker (0.25f), plate.getX(), plate.getY(),
                                    c.darker (0.12f), plate.getRight(), plate.getBottom(), false);
        metal.addColour (0.30, c.brighter (0.18f));
        metal.addColour (0.55, c);
        metal.addColour (0.80, c.darker (0.3f));
        g.setGradientFill (metal);
        g.fillRect (plate);

        Theme::fillTexture (g, plate, Theme::Texture::brush, 0.22f);

        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, plate.getBottom() - 16.0f,
                                                 juce::Colours::black.withAlpha (0.35f), 0.0f, plate.getBottom(), false));
        g.fillRect (plate.withTop (plate.getBottom() - 16.0f));

        g.setColour (juce::Colours::white.withAlpha (0.25f));
        g.drawHorizontalLine ((int) plate.getY() + 1, plate.getX(), plate.getRight());

        // Knob'lar arasi ayiricilar: oyuk cizgi.
        for (auto x : separatorXs)
        {
            const auto top = plate.getCentreY() - 60.0f, bottom = plate.getCentreY() + 60.0f;
            g.setColour (juce::Colours::black.withAlpha (0.25f));
            g.drawVerticalLine (x, top, bottom);
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.drawVerticalLine (x + 1, top, bottom);
        }

        // Gomulu koyu kutular.
        for (const auto& box : boxes)
        {
            const auto area = box.bounds.toFloat();
            g.setColour (juce::Colours::white.withAlpha (0.25f));
            g.fillRoundedRectangle (area.translated (0.0f, 1.0f), 6.0f);
            g.setColour (Theme::Colours::insetBox);
            g.fillRoundedRectangle (area, 6.0f);

            g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.9f), 0.0f, area.getY(),
                                                     juce::Colours::transparentBlack, 0.0f, area.getY() + 7.0f, false));
            g.fillRoundedRectangle (area.withHeight (8.0f), 6.0f);

            g.setColour (Theme::Colours::amber);
            g.setFont (Theme::label (10.5f, 0.3f));
            g.drawText (box.title, area.reduced (14.0f, 0.0f).withTrimmedTop ((float) boxPadding).withHeight ((float) boxTitle),
                        juce::Justification::centredLeft, true);
        }
    }

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (plate, 6.0f, 1.0f);

    if (boxes.empty() && knobs.empty())
    {
        g.setColour (style.plateInk.withAlpha (0.6f));
        g.setFont (Theme::serif (15.0f, false));
        g.drawText (utf8 ("Bu blok için henüz ayar yok"), plate, juce::Justification::centred);
    }
}

void BlockParameterPanel::resized()
{
    auto area = plateBounds().reduced (22, 0);
    const auto plateHeight = area.getHeight();

    // Kutular, solda; dikeyde ortali (ozel bilesen plakayi doldurur).
    for (auto& box : boxes)
    {
        const auto full = plateHeight - 24;
        const auto height = box.contentHeight > 0 ? boxPadding + boxTitle + boxTitleGap + box.contentHeight + boxPadding : full;
        box.bounds = area.removeFromLeft (box.width + 28).withSizeKeepingCentre (box.width + 28, height);
        area.removeFromLeft (14);

        box.content->setBounds (box.bounds.reduced (14, 0)
                                    .withTrimmedTop (boxPadding + boxTitle + boxTitleGap)
                                    .withTrimmedBottom (boxPadding));
    }

    // Knob'lar: kalan genislige esit sutunlar.
    separatorXs.clear();
    if (knobs.empty())
        return;

    const auto columnWidth = area.getWidth() / (int) knobs.size();
    const auto knobSize = juce::jmin (104, columnWidth - 6, plateHeight - 80);
    const auto nameFont = juce::jlimit (12.5f, 19.0f, (float) columnWidth * 0.2f);
    constexpr int nameHeight = 24, valueHeight = 24;
    const auto groupHeight = nameHeight + knobSize + valueHeight;

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto column = area.removeFromLeft (columnWidth);
        if (i > 0)
            separatorXs.push_back (column.getX());

        auto group = column.withSizeKeepingCentre (columnWidth, groupHeight);
        knobs[i].name->setFont (Theme::serif (nameFont));
        knobs[i].name->setBounds (group.removeFromTop (nameHeight));

        auto& slider = *knobs[i].slider;
        slider.getProperties().set ("valueFont", (double) nameFont - 1.0);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, columnWidth, valueHeight);
        slider.sendLookAndFeelChange(); // deger yazisi yeni boyutla yeniden kurulsun
        slider.setBounds (group);
    }
}
