#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Utf8.h"

// "AI ile ton": editorun ustunde acilan kisa rehber karti. Muzisyen bir sesi
// kendi cumleleriyle bir yapay zekaya (Claude, ChatGPT...) tarif eder, AI
// preset'i yazar, Coilroom dogrulayip yukler:
//   1. Prompt'u kopyala (docs/PRESET_PROMPT.md, plugin'e gomulu)
//   2. AI sohbetine yapistir, istedigi sesi yaz (siteleri acan baglantilar)
//   3. Cevabi kopyala -> Panodan ice aktar (PresetBar: dogrulama, ad, kayit)
//
// Arka plan karartilir; Kapat, Esc ya da kartin disina tiklamak kapatir.
// Esc icin sahibi, karti ekledikten SONRA grabKeyboardFocus() cagirmali
// (addAndMakeVisible gorunur yapip sonra ekler: visibilityChanged aninda
// kart henuz ekranda degildir, odak istegi reddedilir).
// Sadece message thread; ses tarafina dokunmaz.
class AiToneView final : public juce::Component
{
public:
    struct Actions
    {
        std::function<juce::String()> promptText;
        std::function<void()> importFromClipboard;
        std::function<void()> close; // sahibi karti siler (async)
    };

    explicit AiToneView (Actions);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::Rectangle<int> cardBounds() const;
    void copyPrompt();

    Actions actions;

    juce::Label title, intro, step1, step2, step3;
    juce::TextButton copyButton { "Prompt'u kopyala" };
    juce::TextButton importButton { utf8 ("Panodan içe aktar") };
    juce::TextButton closeButton { "Kapat" };
    juce::HyperlinkButton claudeLink { "claude.ai", juce::URL ("https://claude.ai/new") };
    juce::HyperlinkButton chatGptLink { "chatgpt.com", juce::URL ("https://chatgpt.com/") };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AiToneView)
};
