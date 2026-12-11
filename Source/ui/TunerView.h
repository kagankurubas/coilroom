#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Utf8.h"

#include "PluginProcessor.h"
#include "tuner/TunerAnalyser.h"

// Tuner ekrani (blok paneli yerine gosterilir). Varken processor'un tuner
// girisi acik; yok edilince (Tuner kapatilinca ya da editor kapaninca) kapanir,
// boylece GUI yokken cikis susturulu kalmaz.
//
// Perde analizi burada, message thread'de, 25 Hz timer ile (~1 ms/analiz).
// Ekran: nota + oktav, -50..+50 cent ibresi (+-3 cent yesil), cent ve Hz.
class TunerView final : public juce::Component,
                        private juce::Timer
{
public:
    explicit TunerView (MultiFxProcessor&);
    ~TunerView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr double inTuneCents = 3.0;

private:
    juce::Rectangle<int> displayBounds() const; // kasanin icindeki koyu ekran
    void timerCallback() override;

    MultiFxProcessor& processor;
    TunerAnalyser analyser;

    // Gosterilen (yumusatilmis) deger. Nota degisince yumusatma sifirlanir.
    bool hasReading = false;
    int displayedMidi = 0;
    double displayedCents = 0.0, displayedHz = 0.0;
    double lastReadingTime = 0.0;

    juce::ToggleButton muteButton { utf8 ("Çıkışı sustur (Mute)") };
    juce::Rectangle<int> noteArea, meterArea, infoArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TunerView)
};
