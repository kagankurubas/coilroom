#include "ui/AiToneView.h"
#include "Utf8.h"

namespace
{
    const juce::Colour cardColour { 0xff1d1c1a };
    const juce::Colour accent { 0xffe8b75a };

    void setUpText (juce::Label& label, const juce::String& text, float size, bool bold = false)
    {
        label.setText (text, juce::dontSendNotification);
        label.setFont (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
        label.setJustificationType (juce::Justification::topLeft);
        label.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (bold ? 1.0f : 0.85f));
        label.setMinimumHorizontalScale (1.0f);
    }
}

AiToneView::AiToneView (Actions actionsToUse)
    : actions (std::move (actionsToUse))
{
    setUpText (title, "AI ile ton", 20.0f, true);
    setUpText (intro, utf8 ("İstediğiniz sesi kendi cümlelerinizle tarif edin, Claude ya da ChatGPT gibi bir "
                      "yapay zekâ preset'i yazsın. Coilroom kontrol edip yükler."), 14.0f);
    setUpText (step1, utf8 ("1.  Prompt'u kopyalayın:"), 15.0f, true);
    setUpText (step2, utf8 ("2.  Bir yapay zekâ sohbetine yapıştırın. En sondaki \"My request:\" satırına "
                      "istediğiniz sesi yazın (ör. \"Comfortably Numb solo tonu\", \"sıcak bir blues sesi\")."),
               14.0f);
    setUpText (step3, utf8 ("3.  Cevabın tamamını kopyalayın ve:"), 15.0f, true);

    for (auto* link : { &claudeLink, &chatGptLink })
    {
        link->setFont (juce::FontOptions (14.0f), false, juce::Justification::centredLeft);
        link->setColour (juce::HyperlinkButton::textColourId, accent);
    }

    copyButton.onClick = [this] { copyPrompt(); };
    importButton.onClick = [this]
    {
        // Once kart kapanir; dogrulama/ad pencereleri editorun ustunde acilir.
        auto import = actions.importFromClipboard;
        if (actions.close)
            actions.close();
        if (import)
            import();
    };
    closeButton.onClick = [this] { if (actions.close) actions.close(); };

    importButton.getProperties().set ("accent", true);

    for (auto* c : std::initializer_list<juce::Component*> { &title, &intro, &step1, &copyButton, &step2,
                                                              &claudeLink, &chatGptLink, &step3, &importButton,
                                                              &closeButton })
    {
        addAndMakeVisible (c);
        // Dugmeler odak almasin: tiklaninca odak kartta kalir, Esc calisir.
        c->setWantsKeyboardFocus (false);
        c->setMouseClickGrabsKeyboardFocus (false);
    }

    setWantsKeyboardFocus (true);
}

void AiToneView::copyPrompt()
{
    if (actions.promptText)
        juce::SystemClipboard::copyTextToClipboard (actions.promptText());

    copyButton.setButtonText (utf8 ("Kopyalandı"));
    copyButton.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff4caf50).darker (0.3f));
}

juce::Rectangle<int> AiToneView::cardBounds() const
{
    return getLocalBounds().withSizeKeepingCentre (juce::jmin (560, getWidth() - 40),
                                                   juce::jmin (340, getHeight() - 40));
}

void AiToneView::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));

    const auto card = cardBounds().toFloat();
    g.setColour (cardColour);
    g.fillRoundedRectangle (card, 10.0f);
    g.setColour (juce::Colours::white.withAlpha (0.15f));
    g.drawRoundedRectangle (card.reduced (0.5f), 10.0f, 1.0f);
}

void AiToneView::resized()
{
    auto area = cardBounds().reduced (24, 18);

    auto top = area.removeFromTop (28);
    closeButton.setBounds (top.removeFromRight (70).withSizeKeepingCentre (70, 26));
    title.setBounds (top);

    intro.setBounds (area.removeFromTop (40));
    area.removeFromTop (10);

    auto row1 = area.removeFromTop (30);
    step1.setBounds (row1.removeFromLeft (230));
    copyButton.setBounds (row1.removeFromLeft (170).withSizeKeepingCentre (170, 28));
    area.removeFromTop (12);

    step2.setBounds (area.removeFromTop (54));
    auto links = area.removeFromTop (22).withTrimmedLeft (22);
    claudeLink.setBounds (links.removeFromLeft (90));
    chatGptLink.setBounds (links.removeFromLeft (110));
    area.removeFromTop (14);

    auto row3 = area.removeFromTop (30);
    step3.setBounds (row3.removeFromLeft (290));
    importButton.setBounds (row3.removeFromLeft (170).withSizeKeepingCentre (170, 28));
}

void AiToneView::mouseDown (const juce::MouseEvent& event)
{
    grabKeyboardFocus();

    if (! cardBounds().contains (event.getPosition()) && actions.close)
        actions.close();
}

bool AiToneView::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey && actions.close)
    {
        actions.close();
        return true;
    }
    return false;
}
