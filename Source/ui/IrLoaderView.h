#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "Utf8.h"

#include "blocks/CabBlock.h"

// Cab blogunun IR secici: aktif IR'in adi (kabin modeli ya da dosya), "IR Yukle..."
// ve dosyadan kabin modeline donen "Modele don" butonu.
// IR baska yerden de degisebilir (host projeyi yukler); Timer ile yoklanir.
class IrLoaderView final : public juce::Component,
                           private juce::Timer
{
public:
    explicit IrLoaderView (CabBlock&);

    void resized() override;

private:
    void timerCallback() override;
    void chooseFile();
    void showError (const juce::String& message);

    CabBlock& cab;
    int shownVersion = -1;
    juce::String shownName;

    juce::Label nameLabel, statusLabel;
    juce::TextButton loadButton { utf8 ("IR Yükle...") }, builtInButton { utf8 ("Modele dön") };
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IrLoaderView)
};
