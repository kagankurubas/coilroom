#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

#include "preset/PresetManager.h"

// Preset secici: < > (onceki/sonraki), liste (factory + kullanici), "*"
// (kaydedilmemis degisiklik), Kaydet, Sil.
// Secmek yukler; Kaydet ad sorar (ayni ad varsa uzerine yazmayi onaylatir);
// Sil sadece kullanici preset'inde acik, onay ister, dosyayi Geri Donusum
// Kutusu'na tasir.
class PresetBar final : public juce::Component,
                        private juce::ChangeListener,
                        private juce::Timer
{
public:
    explicit PresetBar (PresetManager&);
    ~PresetBar() override;

    void resized() override;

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

    PresetManager& manager;
    std::vector<PresetManager::Preset> presets; // ComboBox item ID = index + 1

    juce::ComboBox presetBox;
    juce::TextButton previousButton { "<" }, nextButton { ">" };
    juce::Label modifiedLabel;
    juce::TextButton saveButton { "Kaydet" }, deleteButton { "Sil" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};
