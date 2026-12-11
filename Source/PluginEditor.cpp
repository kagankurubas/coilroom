#include "PluginEditor.h"

namespace
{
    juce::PropertiesFile::Options settingsOptions()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = "Ui";       // %APPDATA%\Coilroom\Ui.settings
        options.folderName          = "Coilroom";
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        options.millisecondsBeforeSaving = 1000;  // surukleme bitince bir kez yazar
        return options;
    }

    const juce::Identifier scaleKey ("scale");
}

MultiFxEditor::MultiFxEditor (MultiFxProcessor& p)
    : AudioProcessorEditor (&p),
      settings (std::make_unique<juce::PropertiesFile> (settingsOptions()))
{
    setLookAndFeel (&*lookAndFeel);
    juce::LookAndFeel::setDefaultLookAndFeel (&*lookAndFeel); // dialoglar ve menuler
    ++openEditors;

    // Arayuz LookAndFeel ayarlandiktan SONRA kurulur.
    view = std::make_unique<MainView> (p);
    addAndMakeVisible (*view);

    juce::Rectangle<int> screen { 1920, 1080 };
    if (const auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        screen = display->userBounds.toNearestInt();

    const auto scale = initialScale (settings->getDoubleValue (scaleKey.toString(), 1.0), screen);

    setResizable (true, false);
    setResizeLimits (juce::roundToInt (MainView::width * minScale), juce::roundToInt (MainView::height * minScale),
                     juce::roundToInt (MainView::width * maxScale), juce::roundToInt (MainView::height * maxScale));
    getConstrainer()->setFixedAspectRatio ((double) MainView::width / MainView::height);
    setSize (juce::roundToInt (MainView::width * scale), juce::roundToInt (MainView::height * scale));

    userResizing = true;
}

int MultiFxEditor::openEditors = 0; // sadece message thread

MultiFxEditor::~MultiFxEditor()
{
    settings->saveIfNeeded();
    view.reset();

    setLookAndFeel (nullptr);
    // Son Coilroom penceresi kapaniyorsa varsayilan LookAndFeel geri alinir
    // (paylasilan nesne birazdan yok edilecek).
    if (--openEditors == 0)
        juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

double MultiFxEditor::initialScale (double savedScale, juce::Rectangle<int> screenArea)
{
    // Pencere cercevesi / DAW'in eklenti penceresi basligi icin pay.
    const auto fitScale = juce::jmin ((screenArea.getWidth() - 40) / (double) MainView::width,
                                      (screenArea.getHeight() - 80) / (double) MainView::height);

    const auto wanted = savedScale > 0.0 ? savedScale : 1.0;
    return juce::jlimit (minScale, maxScale, juce::jmin (wanted, fitScale));
}

void MultiFxEditor::resized()
{
    if (view == nullptr)
        return;

    const auto scale = juce::jmin (getWidth() / (float) MainView::width, getHeight() / (float) MainView::height);
    view->setTransform (juce::AffineTransform::scale (scale));
    view->setBounds (0, 0, MainView::width, MainView::height);

    if (userResizing)
        settings->setValue (scaleKey.toString(), scale);
}
