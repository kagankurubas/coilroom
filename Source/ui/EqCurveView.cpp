#include "ui/EqCurveView.h"

EqCurveView::EqCurveView (EqBlock& eqToUse)
    : eq (eqToUse), shown (eqToUse.readSettings())
{
    startTimerHz (30);
}

void EqCurveView::timerCallback()
{
    const auto settings = eq.readSettings();
    if (! (settings == shown))
    {
        shown = settings;
        repaint();
    }
}

float EqCurveView::frequencyToX (double hz, juce::Rectangle<float> area) const noexcept
{
    return area.getX() + (float) (std::log (hz / minHz) / std::log (maxHz / minHz)) * area.getWidth();
}

float EqCurveView::dbToY (double db, juce::Rectangle<float> area) const noexcept
{
    const auto proportion = juce::jlimit (0.0, 1.0, (rangeDb - db) / (2.0 * rangeDb));
    return area.getY() + (float) proportion * area.getHeight();
}

void EqCurveView::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff1a1a1a));
    g.fillRoundedRectangle (area, 4.0f);

    auto plot = area.reduced (6.0f).withTrimmedBottom (14.0f);

    // Izgara: frekanslar ve dB cizgileri
    g.setFont (juce::FontOptions (10.0f));
    for (auto hz : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const auto x = frequencyToX (hz, plot);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.drawVerticalLine (juce::roundToInt (x), plot.getY(), plot.getBottom());
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText (hz >= 1000.0 ? juce::String ((int) (hz / 1000.0)) + "k" : juce::String ((int) hz),
                    juce::Rectangle<float> (x - 15.0f, plot.getBottom() + 1.0f, 30.0f, 12.0f), juce::Justification::centred);
    }

    for (auto db : { -12.0, -6.0, 0.0, 6.0, 12.0 })
    {
        const auto y = dbToY (db, plot);
        g.setColour (juce::Colours::white.withAlpha (db == 0.0 ? 0.25f : 0.08f));
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
    }

    // Yanit egrisi
    juce::Path curve;
    const auto numPoints = juce::jmax (2, (int) plot.getWidth());
    for (int i = 0; i < numPoints; ++i)
    {
        const auto hz = minHz * std::pow (maxHz / minHz, (double) i / (numPoints - 1));
        const auto point = juce::Point<float> (frequencyToX (hz, plot),
                                               dbToY (GuitarEq::responseDb (shown, displaySampleRate, hz), plot));
        if (i == 0) curve.startNewSubPath (point);
        else        curve.lineTo (point);
    }

    g.setColour (juce::Colour (0xff3498db));
    g.strokePath (curve, juce::PathStrokeType (2.0f));
}
