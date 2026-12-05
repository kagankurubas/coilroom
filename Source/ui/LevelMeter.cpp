#include "LevelMeter.h"

LevelMeter::LevelMeter (PeakMeterSource& sourceToUse)
    : source (sourceToUse)
{
    startTimerHz (refreshHz);
}

LevelMeter::~LevelMeter()
{
    stopTimer();
}

void LevelMeter::timerCallback()
{
    const auto peak   = source.takePeak();
    const auto peakDb = juce::Decibels::gainToDecibels (peak, minDb);

    // Ballistics: aninda yukselis, yavas dusus (okunabilir bir meter icin).
    const auto decayPerTick = decayDbPerSecond / static_cast<float> (refreshHz);
    displayedDb = juce::jmax (peakDb, displayedDb - decayPerTick, minDb);

    if (peak >= 1.0f)               // 0 dBFS ve ustu: clip
        clipHoldTicks = refreshHz;  // ~1 saniye kirmizi goster
    else if (clipHoldTicks > 0)
        --clipHoldTicks;

    repaint();
}

float LevelMeter::dbToProportion (float db) const noexcept
{
    return juce::jlimit (0.0f, 1.0f, (db - minDb) / (maxDb - minDb));
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();

    // Clip LED
    auto clipArea = bounds.removeFromTop (6.0f);
    bounds.removeFromTop (3.0f);
    g.setColour (clipHoldTicks > 0 ? juce::Colours::red : juce::Colour (0xff3a2020));
    g.fillRoundedRectangle (clipArea, 2.0f);

    // Arka plan
    g.setColour (juce::Colour (0xff1a1a1a));
    g.fillRoundedRectangle (bounds, 3.0f);

    // Seviye cubugu: yesil -> sari (-12 dB) -> kirmizi (0 dB)
    const auto meterArea = bounds.reduced (2.0f);
    juce::ColourGradient gradient (juce::Colours::red,          meterArea.getX(), meterArea.getY(),
                                   juce::Colour (0xff2ecc71), meterArea.getX(), meterArea.getBottom(),
                                   false);
    gradient.addColour (1.0 - dbToProportion (0.0f),   juce::Colours::orange);
    gradient.addColour (1.0 - dbToProportion (-12.0f), juce::Colours::yellow);
    gradient.addColour (1.0 - dbToProportion (-24.0f), juce::Colour (0xff2ecc71));

    const auto levelHeight = meterArea.getHeight() * dbToProportion (displayedDb);
    g.setGradientFill (gradient);
    g.fillRect (meterArea.withTop (meterArea.getBottom() - levelHeight));

    // Olcek cizgileri
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    for (auto db : { 0.0f, -12.0f, -24.0f, -48.0f })
    {
        const auto y = meterArea.getBottom() - meterArea.getHeight() * dbToProportion (db);
        g.drawHorizontalLine (juce::roundToInt (y), meterArea.getX(), meterArea.getRight());
    }
}
