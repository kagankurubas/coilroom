#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "blocks/DelayBlock.h"
#include "tempo/TapTempo.h"

// Delay paneli: Tap dugmesi + kullanilan sure ve tempo kaynagi.
//
// Tap (en az iki vurus): BPM parametresini ayarlar; Sync kapaliysa Time'i da
// vurulan araliga (dortluk) esitler. Parametreler host'a gesture ile
// bildirilir (otomasyon/undo dogru calisir). Gosterge 10 Hz'de guncellenir.
class TapTempoView final : public juce::Component,
                           private juce::Timer
{
public:
    TapTempoView (DelayBlock&, juce::AudioProcessorValueTreeState&);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void tapped();
    void setParameter (const juce::String& suffix, float value);

    DelayBlock& delay;
    juce::AudioProcessorValueTreeState& state;
    TapTempo tapTempo;

    juce::TextButton tapButton { "TAP" };
    float shownMs = -1.0f;
    double shownHostBpm = -1.0;
    bool shownSync = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TapTempoView)
};
