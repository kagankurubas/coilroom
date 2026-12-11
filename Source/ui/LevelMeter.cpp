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
    // Golge payi: cerceve bilesenin icinde biraz kucuk cizilir.
    const auto body = getLocalBounds().toFloat().reduced (2.0f, 4.0f).translated (0.0f, -2.0f);

    juce::Path bodyPath;
    bodyPath.addRoundedRectangle (body, 5.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.75f), 7, { 0, 4 }).drawForPath (g, bodyPath);

    // Krom cerceve.
    juce::ColourGradient chrome (juce::Colour (0xff6f6f6f), body.getX(), 0.0f,
                                 juce::Colour (0xff6a6a6a), body.getRight(), 0.0f, false);
    chrome.addColour (0.4, juce::Colour (0xffe2e2e2));
    g.setGradientFill (chrome);
    g.fillPath (bodyPath);

    // Aydinlatilmis kadran.
    const auto dial = body.reduced (3.0f);
    juce::ColourGradient cream (juce::Colour (0xffd6bf85), dial.getX(), 0.0f,
                                juce::Colour (0xffd6bf85), dial.getRight(), 0.0f, false);
    cream.addColour (0.5, juce::Colour (0xfff8ebc3));
    g.setGradientFill (cream);
    g.fillRoundedRectangle (dial, 3.0f);

    // Lamba isigi: kenarlardan iceri dogru; clip'te kirmizi.
    const auto glow = clipHoldTicks > 0 ? juce::Colour (0xffff3a1a) : juce::Colour (0xffffa028);
    for (int i = 0; i < 5; ++i)
    {
        g.setColour (glow.withAlpha (0.16f - (float) i * 0.03f));
        g.drawRoundedRectangle (dial.reduced ((float) i * 1.5f + 0.75f), 3.0f, 1.5f);
    }

    // Olcek: 0 dB ustu kirmizi; uzun cizgiler 0, -10, -20, -30, -40 ve +6.
    const auto yFor = [&] (float db) { return dial.getBottom() - 5.0f - (dial.getHeight() - 10.0f) * dbToProportion (db); };
    for (auto db : { 6.0f, 3.0f, 0.0f, -3.0f, -6.0f, -10.0f, -15.0f, -20.0f, -25.0f, -30.0f, -40.0f })
    {
        const auto major = db == 6.0f || db == 0.0f || db == -10.0f || db == -20.0f || db == -30.0f || db == -40.0f;
        const auto red = db >= 0.0f;
        g.setColour (red ? juce::Colour (0xffc0261b) : juce::Colour (0xff3a2a10));
        const auto y = yFor (db);
        g.drawLine (dial.getX() + 2.0f, y, dial.getX() + (major ? 11.0f : 7.0f), y, red ? 1.6f : 1.2f);
    }

    // Ibre.
    const auto needleY = yFor (displayedDb);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (juce::Rectangle<float> (dial.getX() + 2.0f, needleY, dial.getWidth() - 4.0f, 2.0f).translated (0.0f, 1.0f));
    g.setColour (juce::Colour (0xff151515));
    g.fillRect (juce::Rectangle<float> (dial.getX() + 2.0f, needleY - 1.0f, dial.getWidth() - 4.0f, 2.0f));

    // Cam yansimasi ve ince siyah kenar.
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.45f), dial.getX(), dial.getY(),
                                             juce::Colours::transparentWhite, dial.getX() + dial.getWidth() * 0.45f,
                                             dial.getY() + dial.getHeight() * 0.08f, false));
    g.fillRoundedRectangle (dial, 3.0f);
    g.setColour (juce::Colours::black);
    g.drawRoundedRectangle (dial, 3.0f, 1.0f);
}
