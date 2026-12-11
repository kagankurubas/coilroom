#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "preset/PresetManager.h"

// Preset secici: onceki, liste (factory + kullanici), "*" (kaydedilmemis
// degisiklik), sonraki, Kaydet, "..." menusu (Sil de orada).
// Secmek yukler; Kaydet ad sorar (ayni ad varsa uzerine yazmayi onaylatir);
// Sil (menude) sadece kullanici preset'inde acik, onay ister, dosyayi Geri Donusum
// Kutusu'na tasir.
//
// "..." menusu (paylasim ve AI ile preset, bkz. docs/PRESET_PROMPT.md):
// "AI ile ton" karti, dosyadan / panodan ice aktar (once PresetValidator:
// hatalar gosterilir ve AI'ya geri yapistirmak icin kopyalanabilir), disa
// aktar, preset klasorunu ac.
class PresetBar final : public juce::Component,
                        private juce::ChangeListener,
                        private juce::Timer
{
public:
    explicit PresetBar (PresetManager&);
    ~PresetBar() override;

    void resized() override;

    static constexpr int preferredWidth = 404;

    // "AI ile ton" karti (ui/AiToneView) icin.
    static juce::String aiPromptText(); // docs/PRESET_PROMPT.md, "## Prompt"tan sonuna
    void importFromClipboard();         // AI cevabini dogrular, ad sorar, kaydeder ve yukler
    std::function<void()> onShowAiTone; // menudeki "AI ile ton..."

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override; // "*" isaretini gunceller
    void step (int direction);
    void refresh();
    void loadSelected();
    void askNameAndSave();
    void save (const juce::String& name);
    void askAndDelete();
    const PresetManager::Preset* currentPreset() const;
    void showError (const juce::String& message);

    void showMenu();
    void importFromFile();
    void exportToFile();
    void openPresetFolder();

    // Hata varsa raporu gosterir (kopyalanabilir) ve durur; sadece uyari varsa
    // onay ister; sorun yoksa dogrudan devam eder.
    void reviewThen (const PresetValidator::Report&, std::function<void()> onAccepted);
    // Ayni adda kullanici preset'i varsa uzerine yazma onayi ister.
    void confirmOverwriteThen (const juce::String& name, std::function<void()> onConfirmed);
    void askName (const juce::String& title, const juce::String& suggestion, std::function<void (juce::String)> onName);
    void showInfo (const juce::String& title, const juce::String& message);
    juce::Component* dialogParent();

    PresetManager& manager;
    std::vector<PresetManager::Preset> presets; // ComboBox item ID = index + 1

    juce::ComboBox presetBox;
    juce::TextButton previousButton { juce::CharPointer_UTF8 ("\xe2\x97\x82") };  // sol ucgen
    juce::TextButton nextButton     { juce::CharPointer_UTF8 ("\xe2\x96\xb8") };  // sag ucgen
    juce::Label modifiedLabel;
    juce::TextButton saveButton { "Kaydet" };
    juce::TextButton menuButton { juce::CharPointer_UTF8 ("\xe2\x8b\xaf") };     // yatay uc nokta
    std::unique_ptr<juce::FileChooser> chooser; // async: secim bitene kadar yasamali

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};
