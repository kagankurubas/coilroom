#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Coilroom gorunumu: renkler, fontlar, malzeme dokulari, blok renkleri,
// ikonlar ve logo. Tasarim kaynagi: "I2" (koyu ust menu, metal pedallar,
// dikey ibreli gostergeler, pirinc amp paneli).
//
// Hepsi GUI (message) thread'de kullanilir; dokular ilk kullanimda bir kez
// uretilir ve saklanir.
namespace Theme
{
    namespace Colours
    {
        inline const juce::Colour background { 0xff121110 };
        inline const juce::Colour headerTop  { 0xff1d1c1a };
        inline const juce::Colour divider    { 0xff2d2a26 };
        inline const juce::Colour text       { 0xffe8e2d4 };
        inline const juce::Colour cream      { 0xffe6d6b4 };
        inline const juce::Colour amber      { 0xffe8b75a };
        inline const juce::Colour ledOn      { 0xffff9d1c };
        inline const juce::Colour ledOff     { 0xff2e2519 };
        inline const juce::Colour selected   { 0xfff0cf86 };
        inline const juce::Colour insetBox   { 0xff15120d };
        inline const juce::Colour panel      { 0xff151413 };
        inline const juce::Colour arrow      { 0xff8a8378 };
    }

    // Playfair Display yerine Windows'ta hazir bulunan serif (Georgia) kullanilir.
    juce::Font serif (float height, bool bold = true);
    juce::Font sans (float height, bool bold = false);
    // LED etiketleri ve kutu basliklari: genis harf araligi.
    juce::Font label (float height, float letterSpacing = 0.12f);

    enum class Texture { brush, grain, leather };

    // Dokuyu, isik/golge olarak (overlay benzeri) area'ya tiled cizer.
    // Kirpma gerekiyorsa cagiran yapar (or. reduceClipRegion (path)).
    void fillTexture (juce::Graphics&, juce::Rectangle<float> area, Texture, float opacity);

    // Pedal ve panel renkleri (blok id'sine gore; bilinmeyen id gri).
    struct BlockStyle
    {
        juce::Colour body;  // pedal govdesi
        juce::Colour ink;   // pedal uzerindeki yazi ve ikon
        juce::Colour plate; // blok panelinin plakasi
        juce::Colour plateInk;
    };
    BlockStyle blockStyle (const juce::String& blockId);

    // Pedal ikonu, 50x30'luk kutuda; stroke ile cizilir (bazi parcalari dolu).
    void drawBlockIcon (juce::Graphics&, const juce::String& blockId, juce::Rectangle<float> area, juce::Colour);

    // Pedaldaki iki kucuk knob'un parametre sonekleri (bos: ilk iki knob).
    juce::StringArray pedalKnobSuffixes (const juce::String& blockId);

    // Logo: ic ice dort bakir yay ("sarilmis C").
    void drawLogo (juce::Graphics&, juce::Rectangle<float> area);

    void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius);

    // 24x24 kutuda cizilen ust menu ikonlari.
    enum class Icon { none, tuner, aiTone };
    void drawIcon (juce::Graphics&, Icon, juce::Rectangle<float> area, juce::Colour);
}
