#include "ui/TapTempoView.h"
#include "Utf8.h"

TapTempoView::TapTempoView (DelayBlock& block, juce::AudioProcessorValueTreeState& parameters)
    : delay (block), state (parameters)
{
    tapButton.setTooltip (utf8 ("Tempoda en az iki kez basın"));
    tapButton.onClick = [this] { tapped(); };
    // Fareye basildigi anda say (birakmayi beklemek vurusu geciktirir).
    tapButton.setTriggeredOnMouseDown (true);
    addAndMakeVisible (tapButton);

    timerCallback();
    startTimerHz (10);
}

void TapTempoView::tapped()
{
    const auto bpm = tapTempo.tap (juce::Time::getMillisecondCounterHiRes() * 0.001);
    if (! bpm.has_value())
        return;

    const auto clampedBpm = juce::jlimit (40.0, 240.0, *bpm);
    setParameter ("bpm", (float) clampedBpm);

    if (! delay.isSynced())
        setParameter ("time", (float) (60000.0 / *bpm));
}

void TapTempoView::setParameter (const juce::String& suffix, float value)
{
    if (auto* parameter = state.getParameter (delay.makeParameterId (suffix).getParamID()))
    {
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
        parameter->endChangeGesture();
    }
}

void TapTempoView::timerCallback()
{
    const auto ms = delay.getEffectiveTimeMs();
    const auto hostBpm = delay.getHostTempo();
    const auto synced = delay.isSynced();

    if (std::abs (ms - shownMs) > 0.05f || hostBpm != shownHostBpm || synced != shownSync)
    {
        shownMs = ms;
        shownHostBpm = hostBpm;
        shownSync = synced;
        repaint();
    }
}

void TapTempoView::resized()
{
    tapButton.setBounds (getLocalBounds().removeFromTop (40).reduced (4, 2));
}

void TapTempoView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    area.removeFromTop (44);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (shownMs > 0.0f ? juce::String (shownMs, 0) + " ms" : juce::String ("-"),
                area.removeFromTop (20), juce::Justification::centred);

    juce::String source;
    if (! shownSync)
        source = utf8 ("Sync kapalı");
    else if (shownHostBpm > 0.0)
        source = "DAW " + juce::String (shownHostBpm, 1) + " BPM";
    else
        source = "BPM knob'u";

    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (source, area.removeFromTop (16), juce::Justification::centred);
}
