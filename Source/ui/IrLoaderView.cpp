#include "ui/IrLoaderView.h"
#include "Utf8.h"

IrLoaderView::IrLoaderView (CabBlock& cabToUse)
    : cab (cabToUse)
{
    nameLabel.setJustificationType (juce::Justification::centredLeft);
    nameLabel.setColour (juce::Label::backgroundColourId, juce::Colour (0xff2b2f35));
    nameLabel.setMinimumHorizontalScale (0.7f);

    statusLabel.setJustificationType (juce::Justification::topLeft);
    statusLabel.setColour (juce::Label::textColourId, juce::Colour (0xffff6b6b));
    statusLabel.setFont (juce::FontOptions (12.0f));
    statusLabel.setMinimumHorizontalScale (1.0f);

    loadButton.setTooltip (utf8 ("Kendi kabin IR dosyanızı yükleyin (WAV, AIFF, FLAC)"));
    builtInButton.setTooltip (utf8 ("Yüklenen dosyayı bırak, seçili kabin modelini kullan"));
    loadButton.onClick    = [this] { chooseFile(); };
    builtInButton.onClick = [this] { cab.useBuiltInImpulseResponse(); showError ({}); };

    for (auto* c : std::initializer_list<juce::Component*> { &nameLabel, &statusLabel, &loadButton, &builtInButton })
        addAndMakeVisible (c);

    timerCallback();
    startTimerHz (4);
}

void IrLoaderView::timerCallback()
{
    // Model parametresi (otomasyon, preset) de adi degistirir: ad da karsilastirilir.
    const auto version = cab.getImpulseResponseVersion();
    const auto name = cab.getImpulseResponseName();
    if (version == shownVersion && name == shownName)
        return;

    shownVersion = version;
    shownName = name;
    nameLabel.setText (name, juce::dontSendNotification);
    nameLabel.setTooltip (cab.getImpulseResponseFile().getFullPathName());
    builtInButton.setEnabled (cab.isUsingFile());
}

void IrLoaderView::chooseFile()
{
    const auto current = cab.getImpulseResponseFile();
    const auto startFolder = current.existsAsFile() ? current.getParentDirectory()
                                                    : juce::File::getSpecialLocation (juce::File::userDocumentsDirectory);

    chooser = std::make_unique<juce::FileChooser> (utf8 ("Cab IR dosyası seç"), startFolder, "*.wav;*.aif;*.aiff;*.flac");

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file == juce::File())
                                  return; // iptal

                              showError (cab.loadImpulseResponseFile (file));
                          });
}

void IrLoaderView::showError (const juce::String& message)
{
    statusLabel.setText (message, juce::dontSendNotification);
}

void IrLoaderView::resized()
{
    auto area = getLocalBounds();

    nameLabel.setBounds (area.removeFromTop (26));
    area.removeFromTop (6);

    auto buttons = area.removeFromTop (26);
    loadButton.setBounds (buttons.removeFromLeft (buttons.getWidth() * 3 / 5).reduced (0, 0).withTrimmedRight (4));
    builtInButton.setBounds (buttons);

    area.removeFromTop (4);
    statusLabel.setBounds (area);
}
