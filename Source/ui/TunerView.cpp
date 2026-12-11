#include "ui/TunerView.h"
#include "Utf8.h"

#include "ui/Theme.h"

namespace
{
    constexpr double holdSeconds = 0.6;   // sinyal kesilince son nota bu kadar gorunur
    constexpr double smoothing = 0.35;    // her okumada hedefe yaklasma orani

    const juce::Colour background { 0xff151413 };
    const juce::Colour inTune     { 0xff4caf50 };
    const juce::Colour offTune    { 0xffff9800 };
    const juce::Colour idle       { 0xff6b7075 };
}

TunerView::TunerView (MultiFxProcessor& p)
    : processor (p)
{
    muteButton.setToggleState (processor.isTunerMuted(), juce::dontSendNotification);
    muteButton.setTooltip (utf8 ("Akort ederken çıkışı kıs (pedal tuner gibi)"));
    muteButton.onClick = [this] { processor.setTunerMute (muteButton.getToggleState()); };
    addAndMakeVisible (muteButton);

    processor.setTunerActive (true);
    startTimerHz (25);
}

TunerView::~TunerView()
{
    stopTimer();
    processor.setTunerActive (false); // Mute da etkisiz kalir
}

void TunerView::timerCallback()
{
    const auto now = juce::Time::getMillisecondCounterHiRes() * 0.001;

    if (const auto reading = analyser.update (processor.getTunerInput(), processor.getSampleRate()))
    {
        if (! hasReading || reading->note.midi != displayedMidi)
        {
            displayedMidi = reading->note.midi;
            displayedCents = reading->note.cents;
            displayedHz = reading->frequencyHz;
        }
        else
        {
            displayedCents += smoothing * (reading->note.cents - displayedCents);
            displayedHz += smoothing * (reading->frequencyHz - displayedHz);
        }

        hasReading = true;
        lastReadingTime = now;
        repaint();
    }
    else if (hasReading && now - lastReadingTime > holdSeconds)
    {
        hasReading = false;
        repaint();
    }
}

juce::Rectangle<int> TunerView::displayBounds() const
{
    return getLocalBounds().reduced (24, 20);
}

void TunerView::resized()
{
    auto area = displayBounds().reduced (24, 16);
    muteButton.setBounds (area.removeFromRight (190).withSizeKeepingCentre (190, 28));
    area.removeFromRight (16);

    noteArea = area.removeFromLeft (150);
    area.removeFromLeft (16);
    infoArea = area.removeFromBottom (32);
    meterArea = area;
}

void TunerView::paint (juce::Graphics& g)
{
    // Blok paneliyle ayni kasa (deri) ve icinde gomulu koyu ekran.
    const auto bounds = getLocalBounds().toFloat();
    juce::Path casePath;
    casePath.addRoundedRectangle (bounds, 12.0f);
    g.setColour (background);
    g.fillPath (casePath);
    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (casePath);
        Theme::fillTexture (g, bounds, Theme::Texture::leather, 0.22f);
    }
    g.setColour (juce::Colour (0xff050505));
    g.drawRoundedRectangle (bounds.reduced (1.0f), 12.0f, 2.0f);

    const auto display = displayBounds().toFloat();
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.fillRoundedRectangle (display.translated (0.0f, 1.0f), 8.0f);
    g.setColour (Theme::Colours::insetBox);
    g.fillRoundedRectangle (display, 8.0f);
    g.setGradientFill (juce::ColourGradient::vertical (juce::Colours::black.withAlpha (0.9f), display.getY(),
                                                       juce::Colours::transparentBlack, display.getY() + 8.0f));
    g.fillRoundedRectangle (display.withHeight (9.0f), 8.0f);

    const auto tuned = hasReading && std::abs (displayedCents) <= inTuneCents;
    const auto accent = ! hasReading ? idle : tuned ? inTune : offTune;

    // Nota + oktav
    {
        Tuning::Note note;
        note.midi = displayedMidi;
        auto area = noteArea;

        g.setColour (accent);
        g.setFont (juce::FontOptions (72.0f, juce::Font::bold));
        // Okuma yokken nota yerine uzun cizgi (em dash): kisa "-" 72 pt'de kayboluyordu.
        const auto name = hasReading ? note.getName() : juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94"));
        g.drawText (name, area.removeFromLeft (110), juce::Justification::centredRight);

        if (hasReading)
        {
            g.setFont (juce::FontOptions (24.0f));
            g.drawText (juce::String (note.getOctave()), area.withTrimmedTop (area.getHeight() / 2), juce::Justification::topLeft);
        }
    }

    // Cent olcegi: -50 .. +50
    const auto meter = meterArea.toFloat().reduced (8.0f, 10.0f);
    const auto centreX = meter.getCentreX();
    auto xForCents = [&] (double cents) { return (float) (centreX + juce::jlimit (-50.0, 50.0, cents) / 50.0 * meter.getWidth() * 0.5); };

    g.setColour (inTune.withAlpha (0.18f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xForCents (-inTuneCents), meter.getY(), xForCents (inTuneCents), meter.getBottom() - 16.0f));

    g.setFont (juce::FontOptions (12.0f));
    for (int cents = -50; cents <= 50; cents += 10)
    {
        const auto x = xForCents (cents);
        const auto major = cents % 50 == 0 || cents == 0;
        g.setColour (juce::Colours::white.withAlpha (major ? 0.7f : 0.3f));
        g.drawLine (x, meter.getY() + (major ? 0.0f : 12.0f), x, meter.getBottom() - 18.0f, major ? 2.0f : 1.0f);
        if (major)
            g.drawText ((cents > 0 ? "+" : "") + juce::String (cents), juce::Rectangle<float> (x - 20.0f, meter.getBottom() - 16.0f, 40.0f, 16.0f),
                        juce::Justification::centred);
    }

    if (hasReading)
    {
        const auto x = xForCents (displayedCents);
        g.setColour (accent);
        g.fillRoundedRectangle (juce::Rectangle<float> (x - 3.0f, meter.getY() - 4.0f, 6.0f, meter.getHeight() - 10.0f), 3.0f);
    }

    // Cent / Hz / yon
    g.setFont (juce::FontOptions (15.0f));
    g.setColour (juce::Colours::white.withAlpha (hasReading ? 0.9f : 0.5f));

    juce::String info;
    if (! hasReading)
        info = utf8 ("Bir tel çalın (A4 = 440 Hz)");
    else
    {
        Tuning::Note note;
        note.midi = displayedMidi;
        info << (displayedCents >= 0.0 ? "+" : "") << juce::String (displayedCents, 1) << " cent   "
             << juce::String (displayedHz, 2) << " Hz (hedef " << juce::String (note.getTargetHz(), 2) << " Hz)   "
             << (tuned ? "Akortta" : displayedCents > 0.0 ? utf8 ("Tiz: teli gevşetin") : utf8 ("Pes: teli sıkın"));
    }
    g.drawText (info, infoArea, juce::Justification::centred);
}
