#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "dsp/PeakMeterSource.h"

// Dikey ibreli (edgewise) analog peak meter: krom cerceve, aydinlatilmis krem
// kadran, yatay ibre. Clip olunca kadran isigi bir saniye kirmiziya doner.
// Tamamen GUI (message) thread'de calisir: kendi Timer'i ile
// PeakMeterSource'tan biriken peak'i ceker; audio thread'e hic dokunmaz.
class LevelMeter final : public juce::Component,
                         private juce::Timer
{
public:
    explicit LevelMeter (PeakMeterSource& sourceToUse);
    ~LevelMeter() override;

    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    float dbToProportion (float db) const noexcept;

    static constexpr float minDb = -40.0f;
    static constexpr float maxDb = 6.0f;
    static constexpr int   refreshHz = 30;
    static constexpr float decayDbPerSecond = 24.0f;

    PeakMeterSource& source;
    float displayedDb = minDb;
    int clipHoldTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LevelMeter)
};
