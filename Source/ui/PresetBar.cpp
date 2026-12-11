#include "ui/PresetBar.h"
#include "Utf8.h"

#include "BinaryData.h" // docs/PRESET_PROMPT.md (CMakeLists.txt: CoilroomBinaryData)

namespace
{
    constexpr int maxIssuesShown = 12;
}

// docs/PRESET_PROMPT.md, from the "## Prompt" heading to the end: the part
// users paste into an AI chat. The Docs test keeps the file in step with the
// parameters, so the embedded copy matches this build.
juce::String PresetBar::aiPromptText()
{
    const juce::String document (juce::CharPointer_UTF8 (BinaryData::PRESET_PROMPT_md),
                                 (size_t) BinaryData::PRESET_PROMPT_mdSize);
    const auto start = document.indexOf ("## Prompt");
    return (start >= 0 ? document.substring (start) : document).replace ("\r\n", "\n");
}

PresetBar::PresetBar (PresetManager& managerToUse)
    : manager (managerToUse)
{
    presetBox.setTextWhenNothingSelected (utf8 ("Preset seç..."));
    presetBox.onChange = [this] { loadSelected(); };
    saveButton.onClick = [this] { askNameAndSave(); };
    previousButton.onClick = [this] { step (-1); };
    nextButton.onClick = [this] { step (+1); };
    previousButton.setTooltip (utf8 ("Önceki preset"));
    nextButton.setTooltip ("Sonraki preset");
    menuButton.onClick = [this] { showMenu(); };
    menuButton.setTooltip (utf8 ("AI ile ton, içe/dışa aktar, sil, preset klasörü"));

    for (auto* button : { &previousButton, &nextButton, &saveButton, &menuButton })
        button->setWantsKeyboardFocus (false);

    modifiedLabel.setJustificationType (juce::Justification::centred);
    modifiedLabel.setBorderSize ({}); // dar alanda "*" yerine ".." cikmasin
    modifiedLabel.setColour (juce::Label::textColourId, juce::Colour (0xffe8b75a));
    modifiedLabel.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    modifiedLabel.setTooltip (utf8 ("Preset değiştirildi, kaydedilmedi"));

    addAndMakeVisible (previousButton);
    addAndMakeVisible (nextButton);
    addAndMakeVisible (modifiedLabel);
    addAndMakeVisible (presetBox);
    addAndMakeVisible (saveButton);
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
    // Tasarim: onceki | liste * | sonraki | Kaydet | ...
    auto area = getLocalBounds();
    previousButton.setBounds (area.removeFromLeft (40));
    area.removeFromLeft (8);
    menuButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (8);
    saveButton.setBounds (area.removeFromRight (80));
    area.removeFromRight (8);
    nextButton.setBounds (area.removeFromRight (40));
    area.removeFromRight (2);
    modifiedLabel.setBounds (area.removeFromRight (16));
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
            presetBox.addSectionHeading (utf8 ("Kullanıcı"));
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
    auto* window = new juce::AlertWindow ("Preset kaydet", utf8 ("Preset adı:"), juce::MessageBoxIconType::NoIcon, dialogParent());
    window->addTextEditor ("name", manager.getCurrentPresetName());
    window->addButton ("Kaydet", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (utf8 ("Vazgeç"), 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PresetBar> safeThis (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window] (int result)
    {
        const auto name = window->getTextEditorContents ("name");
        if (safeThis == nullptr || result != 1)
            return;

        if (PresetManager::sanitiseName (name).isEmpty())
        {
            safeThis->showError (utf8 ("Preset adı boş olamaz."));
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
                                          .withMessage ("\"" + PresetManager::sanitiseName (name) + utf8 ("\" zaten var. Üzerine yazılsın mı?"))
                                          .withButton (utf8 ("Üzerine yaz"), 1)
                                          .withButton (utf8 ("Vazgeç"), 0)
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
                                      .withMessage ("\"" + preset.name + utf8 ("\" silinsin mi? (Dosya Geri Dönüşüm Kutusu'na taşınır.)"))
                                      .withButton ("Sil", 1)
                                      .withButton (utf8 ("Vazgeç"), 0)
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
    menu.addItem ("AI ile ton...", onShowAiTone != nullptr, false, [this] { if (onShowAiTone) onShowAiTone(); });
    menu.addSeparator();
    menu.addItem (utf8 ("Dosyadan içe aktar..."), [this] { importFromFile(); });
    menu.addItem (utf8 ("Panodan içe aktar (AI cevabı)"), [this] { importFromClipboard(); });
    menu.addItem (utf8 ("Dışa aktar..."), [this] { exportToFile(); });
    menu.addSeparator();
    const auto* selected = currentPreset();
    menu.addItem ("Preset'i sil...", selected != nullptr && ! selected->isFactory, false, [this] { askAndDelete(); });
    menu.addItem (utf8 ("Preset klasörünü aç"), [this] { openPresetFolder(); });

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (menuButton));
}

void PresetBar::importFromFile()
{
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Preset içe aktar"), juce::File(), "*.coilpreset;*.mfxpreset;*.xml;*.txt");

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
        showError (utf8 ("Panoda Coilroom preset'i yok.\n\nAI'nin verdiği XML'in tamamını "
                   "(<CoilroomPreset ...> ile </CoilroomPreset> arası) kopyalayıp tekrar deneyin."));
        return;
    }

    juce::Component::SafePointer<PresetBar> safeThis (this);
    reviewThen (manager.check (xml), [safeThis, xml]
    {
        if (safeThis == nullptr)
            return;

        safeThis->askName (utf8 ("Panodan içe aktar"), {}, [safeThis, xml] (juce::String name)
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
    chooser = std::make_unique<juce::FileChooser> (utf8 ("Preset dışa aktar"), suggested, "*.coilpreset");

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
        lines.add ("... ve " + juce::String (hidden) + utf8 (" sorun daha (Kopyala hepsini alır)"));
    }

    const auto fullText = report.toText();
    juce::Component::SafePointer<PresetBar> safeThis (this);

    if (report.hasErrors())
    {
        juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                          .withIconType (juce::MessageBoxIconType::WarningIcon)
                                          .withTitle (utf8 ("Preset yüklenemez"))
                                          .withMessage ("Bu preset'te sorun var:\n\n" + lines.joinIntoString ("\n")
                                                        + utf8 ("\n\nAI ile yaptıysanız \"Kopyala\"ya basın ve AI'ya "
                                                          "\"Please fix these\" diyerek yapıştırın."))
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
                                      .withTitle (utf8 ("Preset içe aktar"))
                                      .withMessage (utf8 ("Preset yüklenebilir, ama:\n\n") + lines.joinIntoString ("\n")
                                                    + utf8 ("\n\nYine de içe aktarılsın mı?"))
                                      .withButton (utf8 ("İçe aktar"), 1)
                                      .withButton (utf8 ("Vazgeç"), 0)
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
                                      .withTitle (utf8 ("Preset içe aktar"))
                                      .withMessage ("\"" + PresetManager::sanitiseName (name) + utf8 ("\" zaten var. Üzerine yazılsın mı?"))
                                      .withButton (utf8 ("Üzerine yaz"), 1)
                                      .withButton (utf8 ("Vazgeç"), 0)
                                      .withAssociatedComponent (dialogParent()),
                                  [safeThis, onConfirmed] (int overwrite)
                                  {
                                      if (safeThis != nullptr && overwrite == 1)
                                          onConfirmed();
                                  });
}

void PresetBar::askName (const juce::String& title, const juce::String& suggestion, std::function<void (juce::String)> onName)
{
    auto* window = new juce::AlertWindow (title, utf8 ("Preset adı:"), juce::MessageBoxIconType::NoIcon, dialogParent());
    window->addTextEditor ("name", suggestion);
    window->addButton ("Tamam", 1, juce::KeyPress (juce::KeyPress::returnKey));
    window->addButton (utf8 ("Vazgeç"), 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<PresetBar> safeThis (this);
    window->enterModalState (true, juce::ModalCallbackFunction::create ([safeThis, window, onName] (int result)
    {
        const auto name = window->getTextEditorContents ("name");
        if (safeThis == nullptr || result != 1)
            return;

        if (PresetManager::sanitiseName (name).isEmpty())
        {
            safeThis->showError (utf8 ("Preset adı boş olamaz."));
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
