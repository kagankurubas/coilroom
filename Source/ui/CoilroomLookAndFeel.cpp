#include "ui/CoilroomLookAndFeel.h"

namespace
{
    using namespace Theme::Colours;

    // Birim daire uzerinde, cizim acisi 0'dan baslayan "count" adet dilim
    // (aralarinda bosluk). Knurled etek ve firca izli kapak icin; bir kez kurulur.
    const juce::Path& wedges (int count)
    {
        static std::map<int, juce::Path> cache;
        auto& path = cache[count];

        if (path.isEmpty())
        {
            const auto step = juce::MathConstants<float>::twoPi / (float) (count * 2);
            for (int i = 0; i < count; ++i)
                path.addPieSegment (-1.0f, -1.0f, 2.0f, 2.0f, (float) (i * 2) * step, (float) (i * 2 + 1) * step, 0.0f);
        }

        return path;
    }

    juce::Rectangle<float> circle (juce::Point<float> centre, float radius)
    {
        return juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre);
    }
}

CoilroomLookAndFeel::CoilroomLookAndFeel()
    : LookAndFeel_V4 (ColourScheme (juce::Colour (0xff1d1c1a), // windowBackground
                                    juce::Colour (0xff1a1918), // widgetBackground
                                    juce::Colour (0xff1d1c1a), // menuBackground
                                    juce::Colour (0xff4a4640), // outline
                                    text,                      // defaultText
                                    juce::Colour (0xff3a3020), // defaultFill
                                    juce::Colour (0xfff4dca8), // highlightedText
                                    juce::Colour (0xff8a6d3a), // highlightedFill
                                    text))                     // menuText
{
    setColour (juce::Label::textColourId, text);
    setColour (juce::Slider::textBoxTextColourId, cream);
    setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xffa9a090));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1d1c1a));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3a3020));
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (0xfff4dca8));
    setColour (juce::PopupMenu::headerTextColourId, amber);
    setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff1a1918));
    setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff4a4640));
    setColour (juce::TextEditor::focusedOutlineColourId, amber);
    setColour (juce::HyperlinkButton::textColourId, amber);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff2a2826));
    setColour (juce::TooltipWindow::textColourId, text);
    setColour (juce::TooltipWindow::outlineColourId, juce::Colour (0xff4a4640));
}

void CoilroomLookAndFeel::setUpRotary (juce::Slider& slider)
{
    const auto pi = juce::MathConstants<float>::pi;
    slider.setRotaryParameters (1.25f * pi, 2.75f * pi, true);
}

//==============================================================================
void CoilroomLookAndFeel::drawKnob (juce::Graphics& g, juce::Rectangle<float> bounds, float angle,
                                    juce::Colour tickColour, float startAngle, float endAngle, bool mini)
{
    const auto centre = bounds.getCentre();
    const auto radius = bounds.getWidth() * 0.5f;

    // Olcek cizgileri: 11 adet, -135..+135 derece.
    if (! mini)
    {
        juce::Path ticks;
        for (int i = 0; i <= 10; ++i)
        {
            const auto a = startAngle + (endAngle - startAngle) * (float) i / 10.0f;
            const auto direction = juce::Point<float> (std::sin (a), -std::cos (a));
            ticks.startNewSubPath (centre + direction * radius * 0.80f);
            ticks.lineTo (centre + direction * radius * 0.94f);
        }
        g.setColour (tickColour);
        g.strokePath (ticks, juce::PathStrokeType (juce::jmax (1.2f, radius * 0.036f)));
    }

    // Etek (knurled): koyu tabanda acik dilimler; altinda golge.
    const auto skirtRadius = radius * (mini ? 1.0f : 0.68f);
    juce::Path skirt;
    skirt.addEllipse (circle (centre, skirtRadius));
    juce::DropShadow (juce::Colours::black.withAlpha (mini ? 0.7f : 0.6f), mini ? 4 : (int) (radius * 0.24f),
                      { 0, mini ? 2 : (int) (radius * 0.16f) })
        .drawForPath (g, skirt);

    g.setColour (juce::Colour (0xff0a0a0a));
    g.fillPath (skirt);
    g.setColour (mini ? juce::Colour (0xff262626) : juce::Colour (0xff202020));
    g.fillPath (wedges (mini ? 30 : 45), juce::AffineTransform::scale (skirtRadius).translated (centre));

    // Kapak: firca izli metal (dilimler), sol ustte parlama, altta golge.
    const auto capRadius = mini ? skirtRadius * 0.64f : radius * 0.5f;
    const auto capArea = circle (centre, capRadius);
    const auto capLight = mini ? juce::Colour (0xffc9c9c9) : juce::Colour (0xffdccda6);
    const auto capDark  = mini ? juce::Colour (0xff9c9c9c) : juce::Colour (0xffa8976f);

    g.setColour (capDark);
    g.fillEllipse (capArea);
    g.setColour (capLight);
    g.fillPath (wedges (mini ? 60 : 90), juce::AffineTransform::scale (capRadius).translated (centre));

    juce::ColourGradient shine (juce::Colours::white.withAlpha (0.7f),
                                capArea.getX() + capArea.getWidth() * 0.38f, capArea.getY() + capArea.getHeight() * 0.28f,
                                juce::Colours::transparentWhite,
                                capArea.getX() + capArea.getWidth() * 0.38f + capRadius * 0.84f,
                                capArea.getY() + capArea.getHeight() * 0.28f, true);
    g.setGradientFill (shine);
    g.fillEllipse (capArea);

    juce::ColourGradient shadow (juce::Colours::transparentBlack, centre.x, centre.y,
                                 juce::Colours::black.withAlpha (0.35f), centre.x, capArea.getBottom(), false);
    g.setGradientFill (shadow);
    g.fillEllipse (capArea);

    // Ibre.
    const auto direction = juce::Point<float> (std::sin (angle), -std::cos (angle));
    g.setColour (juce::Colour (0xff141414));
    g.drawLine ({ centre + direction * capRadius * 0.12f, centre + direction * capRadius * 0.9f },
                juce::jmax (1.5f, capRadius * 0.115f));
}

void CoilroomLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                            float startAngle, float endAngle, juce::Slider& slider)
{
    const auto size = (float) juce::jmin (width, height);
    const auto bounds = juce::Rectangle<float> (size, size).withCentre (juce::Rectangle<int> (x, y, width, height)
                                                                            .toFloat().getCentre());
    const auto angle = startAngle + sliderPos * (endAngle - startAngle);

    drawKnob (g, bounds, angle, slider.findColour (juce::Slider::rotarySliderOutlineColourId),
              startAngle, endAngle, (bool) slider.getProperties()["mini"]);
}

juce::Label* CoilroomLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    const auto size = slider.getProperties().getWithDefault ("valueFont", 14.0);

    label->setFont (Theme::serif ((float) (double) size));
    label->setColour (juce::Label::textColourId, slider.findColour (juce::Slider::textBoxTextColourId));
    label->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    label->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
    label->setColour (juce::TextEditor::textColourId, text);
    label->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff1a1918));
    label->setColour (juce::TextEditor::highlightColourId, juce::Colour (0xff8a6d3a));
    return label;
}

//==============================================================================
void CoilroomLookAndFeel::drawPanelButton (juce::Graphics& g, juce::Rectangle<float> area, bool highlighted,
                                           bool down, bool accent, bool on)
{
    area = area.reduced (0.5f, 0.5f);
    constexpr float corner = 6.0f;

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRoundedRectangle (area.translated (0.0f, 1.0f), corner);

    auto top    = accent || on ? juce::Colour (0xff3a3020) : juce::Colour (0xff2a2826);
    auto bottom = accent || on ? juce::Colour (0xff241d13) : juce::Colour (0xff1a1918);
    if (highlighted) { top = top.brighter (0.15f); bottom = bottom.brighter (0.15f); }
    if (down)        { std::swap (top, bottom); }

    g.setGradientFill (juce::ColourGradient (top, 0.0f, area.getY(), bottom, 0.0f, area.getBottom(), false));
    g.fillRoundedRectangle (area, corner);

    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.drawHorizontalLine ((int) area.getY() + 1, area.getX() + corner, area.getRight() - corner);

    g.setColour (on ? amber : accent ? juce::Colour (0xff8a6d3a) : juce::Colour (0xff4a4640));
    g.drawRoundedRectangle (area, corner, 1.0f);
}

void CoilroomLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& button, const juce::Colour&,
                                                bool highlighted, bool down)
{
    drawPanelButton (g, button.getLocalBounds().toFloat(), highlighted, down,
                     (bool) button.getProperties()["accent"],
                     button.getClickingTogglesState() && button.getToggleState());
}

juce::Font CoilroomLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return Theme::sans (15.5f);
}

void CoilroomLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& button, bool, bool)
{
    const auto accent = (bool) button.getProperties()["accent"];
    auto colour = accent ? juce::Colour (0xfff4dca8) : text;
    if (! button.isEnabled())
        colour = colour.withAlpha (0.4f);

    const auto font = getTextButtonFont (button, button.getHeight());
    const auto icon = (Theme::Icon) (int) button.getProperties().getWithDefault ("icon", 0);
    const auto label = button.getButtonText();

    constexpr float iconSize = 16.0f, iconGap = 8.0f;
    const auto textWidth = juce::GlyphArrangement::getStringWidth (font, label);
    const auto groupWidth = textWidth + (icon != Theme::Icon::none ? iconSize + (label.isEmpty() ? 0.0f : iconGap) : 0.0f);

    auto area = button.getLocalBounds().toFloat();
    auto group = area.withSizeKeepingCentre (juce::jmin (groupWidth, area.getWidth()), area.getHeight());

    if (icon != Theme::Icon::none)
    {
        Theme::drawIcon (g, icon, group.removeFromLeft (iconSize).withSizeKeepingCentre (iconSize, iconSize), colour);
        group.removeFromLeft (iconGap);
    }

    g.setColour (colour);
    g.setFont (font);
    g.drawText (label, group, juce::Justification::centredLeft, false);
}

//==============================================================================
void CoilroomLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool)
{
    const auto on = button.getToggleState();
    auto area = button.getLocalBounds().toFloat();

    // LED biraz iceride: aciksa etrafindaki isilti dugmenin icinde kalsin
    // (kenarda kesilip tasmis gibi gorunmesin).
    area.removeFromLeft (4.0f);
    const auto led = area.removeFromLeft (9.0f).withSizeKeepingCentre (9.0f, 9.0f);
    area.removeFromLeft (7.0f);

    if (on)
    {
        g.setColour (ledOn.withAlpha (0.35f));
        g.fillEllipse (led.expanded (3.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffd9a0), led.getX() + 3.0f, led.getY() + 3.0f,
                                                 ledOn.darker (0.3f), led.getRight(), led.getBottom(), true));
    }
    else
    {
        g.setColour (ledOff);
    }
    g.fillEllipse (led);

    auto colour = on ? juce::Colour (0xfff0b54a) : juce::Colour (0xff8d8576);
    if (highlighted && ! on)
        colour = colour.brighter (0.3f);

    g.setColour (colour);
    g.setFont (Theme::label (12.0f));
    g.drawText (button.getButtonText().toUpperCase(), area, juce::Justification::centredLeft, true);
}

//==============================================================================
void CoilroomLookAndFeel::drawComboBox (juce::Graphics& g, int width, int height, bool down, int, int, int, int,
                                        juce::ComboBox& box)
{
    drawPanelButton (g, { (float) width, (float) height }, box.isMouseOver (true), down, false, false);

    // Asagi ok.
    const auto arrowArea = juce::Rectangle<float> ((float) width - 22.0f, (float) height * 0.5f - 2.0f, 8.0f, 4.5f);
    juce::Path chevron;
    chevron.startNewSubPath (arrowArea.getX(), arrowArea.getY());
    chevron.lineTo (arrowArea.getCentreX(), arrowArea.getBottom());
    chevron.lineTo (arrowArea.getRight(), arrowArea.getY());
    g.setColour (text.withAlpha (box.isEnabled() ? 0.85f : 0.35f));
    g.strokePath (chevron, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

juce::Font CoilroomLookAndFeel::getComboBoxFont (juce::ComboBox&)
{
    return Theme::sans (15.5f);
}

void CoilroomLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& label)
{
    label.setBounds (8, 1, box.getWidth() - 34, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
}

juce::Font CoilroomLookAndFeel::getPopupMenuFont()
{
    return Theme::sans (15.0f);
}
