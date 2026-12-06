#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "blocks/EqBlock.h"

// EQ'nun frekans yaniti. GuitarEq::responseDb'den cizilir: DSP ile ayni
// katsayilar, yani egri sese uygulananin kendisi. Parametreleri atomic
// okur; knob cevrildikce timer ile yeniden cizilir.
class EqCurveView final : public juce::Component,
                          private juce::Timer
{
public:
    explicit EqCurveView (EqBlock&);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;

    float frequencyToX (double hz, juce::Rectangle<float> area) const noexcept;
    float dbToY (double db, juce::Rectangle<float> area) const noexcept;

    static constexpr double minHz = 20.0, maxHz = 20000.0, rangeDb = 15.0;
    static constexpr double displaySampleRate = 48000.0;

    EqBlock& eq;
    GuitarEq::Settings shown;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EqCurveView)
};
