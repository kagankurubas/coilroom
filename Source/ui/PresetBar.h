#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "preset/PresetManager.h"

// Preset secici: < > (onceki/sonraki), liste (factory + kullanici), "*"
// (kaydedilmemis degisiklik), Kaydet, Sil, "..." menusu.
// Secmek yukler; Kaydet ad sorar (ayni ad varsa uzerine yazmayi onaylatir);
// Sil sadece kullanici preset'inde acik, onay ister, dosyayi Geri Donusum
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
    juce::TextButton previousButton { "<" }, nextButton { ">" };
    juce::Label modifiedLabel;
    juce::TextButton saveButton { "Kaydet" }, deleteButton { "Sil" };
    juce::TextButton menuButton { "..." };
    std::unique_ptr<juce::FileChooser> chooser; // async: secim bitene kadar yasamali

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};
