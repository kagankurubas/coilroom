#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "PluginProcessor.h"
#include "ui/CoilroomLookAndFeel.h"
#include "ui/MainView.h"

// Coilroom'un penceresi. Arayuz (MainView) her zaman 1040x600 mantiksal
// pikselde yerlesir; pencere kenarindan buyutulup kucultulunce (oran sabit)
// tamami olceklenir. Kucuk ekranlarda (or. 1366x768, %125) ekrana sigacak
// boyutta acilir; kullanicinin sectigi boyut hatirlanir (%APPDATA%\Coilroom\Ui.settings).
class MultiFxEditor final : public juce::AudioProcessorEditor
{
public:
    explicit MultiFxEditor (MultiFxProcessor&);
    ~MultiFxEditor() override;

    void resized() override;

    static constexpr double minScale = 0.7, maxScale = 2.0;

    // Acilis olcegi: kayitli olcek (yoksa 1.0), ekrana sigan en buyuk olcekle
    // ve [minScale, maxScale] ile sinirli. fitScale: kullanilabilir ekran alani
    // (mantiksal piksel) icin pencere cercevesiyle birlikte sigan olcek.
    static double initialScale (double savedScale, juce::Rectangle<int> screenArea);

private:
    // Ilk uye: tum alt bilesenler bunu kullanir, en son yok edilmeli. Editorler
    // arasinda paylasilir; varsayilan LookAndFeel de (dialoglar, menuler) budur.
    juce::SharedResourcePointer<CoilroomLookAndFeel> lookAndFeel;
    static int openEditors; // varsayilan LookAndFeel'i son pencere geri alir

    std::unique_ptr<juce::PropertiesFile> settings;
    std::unique_ptr<MainView> view;
    bool userResizing = false; // acilis boyutu ayarlandiktan sonra true: olcek kaydedilir

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MultiFxEditor)
};
