#include "ui/PresetBar.h"

#include "BinaryData.h" // docs/PRESET_PROMPT.md (CMakeLists.txt: MultiFXBinaryData)

namespace
{
    // docs/PRESET_PROMPT.md, from the "## Prompt" heading to the end: the part
    // users paste into an AI chat. The Docs test keeps the file in step with
    // the parameters, so the embedded copy matches this build.
    juce::String aiPromptText()
    {
        const juce::String document (juce::CharPointer_UTF8 (BinaryData::PRESET_PROMPT_md),
                                     (size_t) BinaryData::PRESET_PROMPT_mdSize);
        const auto start = document.indexOf ("## Prompt");
        return (start >= 0 ? document.substring (start) : document).replace ("\r\n", "\n");
    }

    constexpr int maxIssuesShown = 12;
}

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
    menuButton.onClick = [this] { showMenu(); };
    menuButton.setTooltip ("Ice/disa aktar, preset klasoru, AI ile preset");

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
    addAndMakeVisible (menuButton);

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
    menuButton.setBounds (area.removeFromRight (30));
    area.removeFromRight (4);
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
    auto* window = new juce::AlertWindow ("Preset kaydet", "Preset adi:", juce::MessageBoxIconType::NoIcon, dialogParent());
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
                                          .withAssociatedComponent (safeThis->dialogParent()),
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
                                      .withAssociatedComponent (dialogParent()),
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
                                                                          "Preset", message, {}, dialogParent()),
                                  nullptr);
}

//==============================================================================
void PresetBar::showMenu()
{
    juce::PopupMenu menu;
    menu.addItem ("Dosyadan ice aktar...", [this] { importFromFile(); });
    menu.addItem ("Panodan ice aktar (AI cevabi)", [this] { importFromClipboard(); });
    menu.addItem ("Disa aktar...", [this] { exportToFile(); });
    menu.addSeparator();
    menu.addItem ("Preset klasorunu ac", [this] { openPresetFolder(); });
    menu.addItem ("AI prompt'unu kopyala", [this] { copyAiPrompt(); });

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuButton));
}

void PresetBar::importFromFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Preset ice aktar", juce::File(), "*.mfxpreset;*.xml;*.txt");

    juce::Component::SafePointer<PresetBar> safeThis (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safeThis] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (safeThis == nullptr || file == juce::File())
            return;

        safeThis->reviewThen (safeThis->manager.check (file), [safeThis, file]
        {
            if (safeThis == nullptr)
                return;

            const auto name = file.getFileNameWithoutExtension();
            safeThis->confirmOverwriteThen (name, [safeThis, file]
            {
                if (safeThis != nullptr)
                    if (const auto result = safeThis->manager.importPreset (file); result.failed())
                        safeThis->showError (result.getErrorMessage());
            });
        });
    });
}

void PresetBar::importFromClipboard()
{
    const auto xml = PresetFormat::extractFromText (juce::SystemClipboard::getTextFromClipboard());
    if (xml.isEmpty())
    {
        showError ("Panoda MultiFX preset'i yok.\n\nAI'nin verdigi XML'in tamamini "
                   "(<MultiFXPreset ...> ile </MultiFXPreset> arasi) kopyalayip tekrar deneyin.");
        return;
    }

    juce::Component::SafePointer<PresetBar> safeThis (this);
    reviewThen (manager.check (xml), [safeThis, xml]
    {
        if (safeThis == nullptr)
            return;

        safeThis->askName ("Panodan ice aktar", {}, [safeThis, xml] (juce::String name)
        {
            if (safeThis == nullptr)
                return;

            safeThis->confirmOverwriteThen (name, [safeThis, name, xml]
            {
                if (safeThis != nullptr)
                    if (const auto result = safeThis->manager.importPresetText (name, xml); result.failed())
                        safeThis->showError (result.getErrorMessage());
            });
        });
    });
}

void PresetBar::exportToFile()
{
    auto name = manager.getCurrentPresetName();
    if (name.isEmpty())
        name = "Preset";

    const auto suggested = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                               .getChildFile (PresetManager::sanitiseName (name) + PresetManager::fileExtension);
    chooser = std::make_unique<juce::FileChooser> ("Preset disa aktar", suggested, "*.mfxpreset");

    juce::Component::SafePointer<PresetBar> safeThis (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [safeThis] (const juce::FileChooser& fc)
    {
        const auto file = fc.getResult();
        if (safeThis == nullptr || file == juce::File())
            return;

        if (const auto result = safeThis->manager.exportCurrent (file); result.failed())
            safeThis->showError (result.getErrorMessage());
    });
}

void PresetBar::openPresetFolder()
{
    const auto& folder = manager.getUserDirectory();
    if (const auto created = folder.createDirectory(); created.failed())
    {
        showError (created.getErrorMessage());
        return;
    }

    folder.startAsProcess();
}

void PresetBar::copyAiPrompt()
{
    juce::SystemClipboard::copyTextToClipboard (aiPromptText());
    showInfo ("AI ile preset",
              "Prompt panoya kopyalandi.\n\n"
              "1. Claude, ChatGPT gibi bir AI sohbetine yapistirin.\n"
              "2. En sondaki \"My request:\" satirina istediginiz sesi yazin.\n"
              "3. AI'nin cevabini kopyalayin, sonra bu menuden \"Panodan ice aktar\".");
}

//==============================================================================
void PresetBar::reviewThen (const PresetValidator::Report& report, std::function<void()> onAccepted)
{
    if (report.issues.empty())
    {
        onAccepted();
        return;
    }

    auto lines = juce::StringArray::fromLines (report.toText());
    const auto hidden = lines.size() - maxIssuesShown;
    if (hidden > 0)
    {
        lines.removeRange (maxIssuesShown, hidden);
        lines.add ("... ve " + juce::String (hidden) + " sorun daha (Kopyala hepsini alir)");
    }

    const auto fullText = report.toText();
    juce::Component::SafePointer<PresetBar> safeThis (this);

    if (report.hasErrors())
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle ("Preset yuklenemez")
                                          .withMessage ("Bu preset'te sorun var:\n\n" + lines.joinIntoString ("\n")
                                                        + "\n\nAI ile yaptiysaniz \"Kopyala\"ya basin ve AI'ya "
                                                          "\"Please fix these\" diyerek yapistirin.")
                                          .withButton ("Kopyala", 1)
                                          .withButton ("Kapat", 0)
                                          .withAssociatedComponent (dialogParent()),
                                      [fullText] (int copy)
                                      {
                                          if (copy == 1)
                                              juce::SystemClipboard::copyTextToClipboard (fullText);
                                      });
        return;
    }

    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                      .withTitle ("Preset ice aktar")
                                      .withMessage ("Preset yuklenebilir, ama:\n\n" + lines.joinIntoString ("\n")
                                                    + "\n\nYine de ice aktarilsin mi?")
                                      .withButton ("Ice aktar", 1)
                                      .withButton ("Vazgec", 0)
                                      .withAssociatedComponent (dialogParent()),
                                  [safeThis, onAccepted] (int accepted)
                                  {
                                      if (safeThis != nullptr && accepted == 1)
                                          onAccepted();
                                  });
}

void PresetBar::confirmOverwriteThen (const juce::String& name, std::function<void()> onConfirmed)
{
    if (! manager.userPresetExists (name))
    {
        onConfirmed();
        return;
    }

    juce::Component::SafePointer<PresetBar> safeThis (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                      .withTitle ("Preset ice aktar")
                                      .withMessage ("\"" + PresetManager::sanitiseName (name) + "\" zaten var. Uzerine yazilsin mi?")
                                      .withButton ("Uzerine yaz", 1)
                                      .withButton ("Vazgec", 0)
                                      .withAssociatedComponent (dialogParent()),
                                  [safeThis, onConfirmed] (int overwrite)
                                  {
                                      if (safeThis != nullptr && overwrite == 1)
                                          onConfirmed();
                                  });
}

void PresetBar::askName (const juce::String& title, const juce::String& suggestion, std::function<void (juce::String)> onName)
{
    auto* window = new juce::AlertWindow (title, "Preset adi:", juce::MessageBoxIconType::NoIcon, dialogParent());
    window->addTextEditor ("name", suggestion);
    window->addButton ("Tamam", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton ("Vazgec", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PresetBar> safeThis (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window, onName] (int result)
    {
        const auto name = window->getTextEditorContents ("name");
        if (safeThis == nullptr || result != 1)
            return;

        if (PresetManager::sanitiseName (name).isEmpty())
        {
            safeThis->showError ("Preset adi bos olamaz.");
            return;
        }

        onName (name);
    }), true);
}

void PresetBar::showInfo (const juce::String& title, const juce::String& message)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions::makeOptionsOk (juce::MessageBoxIconType::InfoIcon,
                                                                          title, message, {}, dialogParent()),
                                  nullptr);
}

juce::Component* PresetBar::dialogParent()
{
    // Diyaloglar editorun ortasinda acilsin (preset bar en ustte: yukari tasardi).
    if (auto* parent = getParentComponent())
        return parent;
    return this;
}
