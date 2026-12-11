#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "ui/Theme.h"

// Coilroom'un JUCE kontrol cizimleri (bkz. ui/Theme.h).
//
// Bilesen ozellikleri (getProperties) ile secilen varyantlar:
//   Slider  "mini"     = true  -> pedal uzerindeki kucuk knob (olcek cizgisi yok)
//   Slider  "valueFont"= float -> deger yazisinin boyutu
//   Button  "accent"   = true  -> amber ("AI ile ton") dugme
//   Button  "icon"     = int   -> Theme::Icon, yazinin solunda
// ToggleButton'lar LED + etiket olarak cizilir.
//
// Renkler: knob olcek cizgileri Slider::rotarySliderOutlineColourId, deger
// yazisi Slider::textBoxTextColourId.
class CoilroomLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    CoilroomLookAndFeel();

    // Knob'larin olcek araligi (tasarim: -135..+135 derece).
    static void setUpRotary (juce::Slider&);

    // Knurled etek + firca izli kapak; bounds kare olmali.
    static void drawKnob (juce::Graphics&, juce::Rectangle<float> bounds, float angle,
                          juce::Colour tickColour, float startAngle, float endAngle, bool mini);

    // "Dugme" gorunumu (koyu, ince cerceveli), ust menu ve panel icin.
    static void drawPanelButton (juce::Graphics&, juce::Rectangle<float>, bool highlighted, bool down,
                                 bool accent, bool on);

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&,
                               bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;

    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;

    void drawComboBox (juce::Graphics&, int width, int height, bool down, int buttonX, int buttonY,
                       int buttonW, int buttonH, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;

    juce::Font getPopupMenuFont() override;
};
