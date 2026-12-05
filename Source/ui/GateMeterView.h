#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "blocks/GateBlock.h"

// Gate ayari icin gosterge: detektorun gordugu seviye (cubuk), threshold
// (sari cizgi) ve gate durumu (LED). Threshold'u, calmadigin anda cubugun
// hemen ustune, calarken altinda kalacak sekilde ayarlarsin.
class GateMeterView final : public juce::Component,
                            private juce::Timer
{
public:
    explicit GateMeterView (GateBlock&);

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    float dbToX (float db, juce::Rectangle<float> bar) const noexcept;

    static constexpr float minDb = -90.0f;
    static constexpr float maxDb = 0.0f;
    static constexpr int refreshHz = 30;

    GateBlock& gate;
    float displayedDb = minDb;
    bool open = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GateMeterView)
};
