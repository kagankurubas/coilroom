#include "ui/GateMeterView.h"
#include "Utf8.h"

GateMeterView::GateMeterView (GateBlock& gateToUse)
    : gate (gateToUse)
{
    startTimerHz (refreshHz);
}

void GateMeterView::timerCallback()
{
    const auto peakDb = juce::Decibels::gainToDecibels (gate.getDetectorLevel().takePeak(), minDb);

    // Aninda yukselis, ~30 dB/sn dusus: okunakli bir gosterge.
    displayedDb = juce::jmax (peakDb, displayedDb - 30.0f / (float) refreshHz, minDb);
    open = gate.isOpenForDisplay();
    repaint();
}

float GateMeterView::dbToX (float db, juce::Rectangle<float> bar) const noexcept
{
    const auto proportion = juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
    return bar.getX() + proportion * bar.getWidth();
}

void GateMeterView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();

    // Durum LED'i + yazi
    auto status = area.removeFromTop (24.0f);
    const auto led = status.removeFromLeft (24.0f).reduced (5.0f);
    g.setColour (open ? juce::Colour (0xff2ecc71) : juce::Colour (0xffc0392b));
    g.fillEllipse (led);

    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (open ? utf8 ("AÇIK") : juce::String ("KAPALI"), status.withTrimmedLeft (4.0f), juce::Justification::centredLeft);

    area.removeFromTop (8.0f);

    // Seviye cubugu
    const auto bar = area.removeFromTop (18.0f);
    g.setColour (juce::Colour (0xff1a1a1a));
    g.fillRoundedRectangle (bar, 3.0f);

    const auto thresholdDb = gate.getThresholdDb();
    const auto levelX = dbToX (displayedDb, bar);

    g.setColour (displayedDb > thresholdDb ? juce::Colour (0xff2ecc71) : juce::Colour (0xff5d6d7e));
    g.fillRoundedRectangle (bar.withRight (levelX), 3.0f);

    // Threshold isareti
    const auto thresholdX = dbToX (thresholdDb, bar);
    g.setColour (juce::Colour (0xfff1c40f));
    g.fillRect (thresholdX - 1.5f, bar.getY() - 3.0f, 3.0f, bar.getHeight() + 6.0f);

    // Olcek
    area.removeFromTop (6.0f);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.setFont (juce::FontOptions (11.0f));

    for (auto db : { -90.0f, -60.0f, -30.0f, 0.0f })
    {
        // Uctaki yazilar cubugun icine hizalanir (kenarda kesilmesin).
        const auto x = juce::jlimit (bar.getX() + 20.0f, bar.getRight() - 20.0f, dbToX (db, bar));
        const auto justification = db <= -90.0f ? juce::Justification::centredLeft
                                 : db >= 0.0f   ? juce::Justification::centredRight
                                                : juce::Justification::centred;
        g.drawText (juce::String ((int) db), juce::Rectangle<float> (x - 20.0f, area.getY(), 40.0f, 14.0f),
                    justification);
    }

    area.removeFromTop (18.0f);
    g.drawFittedText (utf8 ("Eşiği, çalmazken çubuğun hemen üstüne ayarlayın."),
                      area.toNearestInt(), juce::Justification::topLeft, 2);
}
