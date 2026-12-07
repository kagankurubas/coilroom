#include "ui/PresetBar.h"

PresetBar::PresetBar (PresetManager& managerToUse)
    : manager (managerToUse)
{
    presetBox.setTextWhenNothingSelected ("Preset sec...");
    presetBox.onChange = [this] { loadSelected(); };
    saveButton.onClick = [this] { askNameAndSave(); };
    deleteButton.onClick = [this] { askAndDelete(); };
    previousButton.onClick = [this] { step (-1); };
    nextButton.onClick = [this] { step (+1); };
    previousButton.setTooltip ("Onceki preset");
    nextButton.setTooltip ("Sonraki preset");

    modifiedLabel.setJustificationType (juce::Justification::centred);
    modifiedLabel.setColour (juce::Label::textColourId, juce::Colours::orange);
    modifiedLabel.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    modifiedLabel.setTooltip ("Preset degistirildi, kaydedilmedi");

    addAndMakeVisible (previousButton);
    addAndMakeVisible (nextButton);
    addAndMakeVisible (modifiedLabel);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (saveButton);
    addAndMakeVisible (deleteButton);

    manager.addChangeListener (this);
    refresh();
    startTimerHz (5);
}

PresetBar::~PresetBar()
{
    stopTimer();
    manager.removeChangeListener (this);
}

void PresetBar::timerCallback()
{
    const auto text = manager.isModified() ? "*" : "";
    if (modifiedLabel.getText() != text)
        modifiedLabel.setText (text, juce::dontSendNotification);
}

void PresetBar::step (int direction)
{
    if (const auto result = manager.loadAdjacent (direction); result.failed())
        showError (result.getErrorMessage());
}

void PresetBar::resized()
{
    auto area = getLocalBounds();
    previousButton.setBounds (area.removeFromLeft (26));
    area.removeFromLeft (2);
    nextButton.setBounds (area.removeFromLeft (26));
    area.removeFromLeft (6);
    deleteButton.setBounds (area.removeFromRight (50));
    area.removeFromRight (6);
    saveButton.setBounds (area.removeFromRight (70));
    area.removeFromRight (4);
    modifiedLabel.setBounds (area.removeFromRight (14));
    area.removeFromRight (2);
    presetBox.setBounds (area);
}

void PresetBar::changeListenerCallback (juce::ChangeBroadcaster*)
{
    refresh();
}

const PresetManager::Preset* PresetBar::currentPreset() const
{
    const auto index = presetBox.getSelectedId() - 1;
    return juce::isPositiveAndBelow (index, (int) presets.size()) ? &presets[(size_t) index] : nullptr;
}

// Listeyi diskten yeniden okur ve gecerli preset'i secili gosterir.
void PresetBar::refresh()
{
    presets = manager.getPresets();
    presetBox.clear (juce::dontSendNotification);

    bool userHeadingAdded = false;
    presetBox.addSectionHeading ("Factory");

    for (size_t i = 0; i < presets.size(); ++i)
    {
        if (! presets[i].isFactory && ! userHeadingAdded)
        {
            presetBox.addSeparator();
            presetBox.addSectionHeading ("Kullanici");
            userHeadingAdded = true;
        }
        presetBox.addItem (presets[i].name, (int) i + 1);
    }

    // Ayni ad hem factory hem kullanicida olabilir: kullanici preset'ini tercih et
    // (kaydedilen preset'in adi gecerli preset olur).
    const auto& current = manager.getCurrentPresetName();
    const auto selectedId = manager.indexOfCurrent (presets) + 1;

    presetBox.setSelectedId (selectedId, juce::dontSendNotification);
    if (selectedId == 0 && current.isNotEmpty())
        presetBox.setText (current, juce::dontSendNotification);

    const auto* selected = currentPreset();
    deleteButton.setEnabled (selected != nullptr && ! selected->isFactory);
    timerCallback(); // "*" hemen guncellensin
}

void PresetBar::loadSelected()
{
    if (const auto* preset = currentPreset())
    {
        const auto copy = *preset; // load -> refresh listeyi yeniden kurar
        if (const auto result = manager.load (copy); result.failed())
            showError (result.getErrorMessage());
    }
}

void PresetBar::askNameAndSave()
{
    auto* window = new juce::AlertWindow ("Preset kaydet", "Preset adi:", juce::MessageBoxIconType::NoIcon, this);
    window->addTextEditor ("name", manager.getCurrentPresetName());
    window->addButton ("Kaydet", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Vazgec", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PresetBar> safeThis (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window] (int result)
    {
        const auto name = window->getTextEditorContents ("name");
        if (safeThis == nullptr || result != 1)
            return;

        if (PresetManager::sanitiseName (name).isEmpty())
        {
            safeThis->showError ("Preset adi bos olamaz.");
            return;
        }

        if (! safeThis->manager.userPresetExists (name))
        {
            safeThis->save (name);
            return;
        }

        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                          .withTitle ("Preset kaydet")
                                          .withMessage ("\"" + PresetManager::sanitiseName (name) + "\" zaten var. Uzerine yazilsin mi?")
                                          .withButton ("Uzerine yaz", 1)
                                          .withButton ("Vazgec", 0)
                                          .withAssociatedComponent (safeThis.getComponent()),
                                      [safeThis, name] (int overwrite)
                                      {
                                          if (safeThis != nullptr && overwrite == 1)
                                              safeThis->save (name);
                                      });
    }), true); // true: pencere kapaninca silinir
}

void PresetBar::save (const juce::String& name)
{
    if (const auto result = manager.saveUserPreset (name); result.failed())
        showError (result.getErrorMessage());
}

void PresetBar::askAndDelete()
{
    const auto* selected = currentPreset();
    if (selected == nullptr || selected->isFactory)
        return;

    const auto preset = *selected;
    juce::Component::SafePointer<PresetBar> safeThis (this);

    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::WarningIcon)
                                      .withTitle ("Preset sil")
                                      .withMessage ("\"" + preset.name + "\" silinsin mi? (Dosya Geri Donusum Kutusu'na tasinir.)")
                                      .withButton ("Sil", 1)
                                      .withButton ("Vazgec", 0)
                                      .withAssociatedComponent (this),
                                  [safeThis, preset] (int confirmed)
                                  {
                                      if (safeThis == nullptr || confirmed != 1)
                                          return;
                                      if (const auto result = safeThis->manager.deleteUserPreset (preset); result.failed())
                                          safeThis->showError (result.getErrorMessage());
                                  });
}

void PresetBar::showError (const juce::String& message)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOk (juce::MessageBoxIconType::WarningIcon,
                                                                          "Preset", message, {}, this),
                                  nullptr);
}
