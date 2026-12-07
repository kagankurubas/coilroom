#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

#include "chain/EffectChain.h"

// Preset'ler: kodda tanimli factory preset'ler (salt okunur) + kullanicinin
// kaydettikleri. Kullanici preset'i, kullanici klasorunde (varsayilan:
// %APPDATA%\MultiFX\Presets) her biri ayri bir .mfxpreset (XML) dosyasidir;
// preset adi dosya adidir.
//
// Preset = zincirdeki tum bloklarin ayarlari, enable'lari, zincir sirasi ve blok
// ayarlari (cab IR yolu). Global ayarlar (input/output gain, giris kanali)
// preset'e girmez ve preset degisince korunur. Yukleme ChainState uzerinden
// StateMigration'dan gecer: eski bir preset'te olmayan blok kapali gelir.
//
// Sadece message thread (dosya islemleri, replaceState). Audio thread'e
// dokunmaz; yeni degerler APVTS atomic'leri ve zincirin sira atomic'i
// uzerinden ulasir.
class PresetManager final : public juce::ChangeBroadcaster
{
public:
    struct Preset
    {
        juce::String name;
        bool isFactory = false;
        int factoryIndex = -1; // isFactory ise
        juce::File file;       // kullanici preset'i ise
    };

    using OrderSetter = std::function<void (const ChainOrder&)>;

    PresetManager (juce::AudioProcessorValueTreeState&, EffectChain&, OrderSetter, juce::File userDirectory);

    static juce::File getDefaultUserDirectory();
    static inline const juce::String fileExtension { ".mfxpreset" };

    // Once factory preset'ler (tanim sirasinda), sonra kullanici preset'leri (alfabetik).
    std::vector<Preset> getPresets() const;

    juce::Result load (const Preset&);

    // Ayni adda kullanici preset'i varsa uzerine yazar (onayi GUI sorar).
    juce::Result saveUserPreset (const juce::String& name);
    bool userPresetExists (const juce::String& name) const;
    juce::Result deleteUserPreset (const Preset&);

    // Dosya adi olarak gecerli hale getirilmis, bos olabilen ad.
    static juce::String sanitiseName (const juce::String& name);

    // Son yuklenen/kaydedilen preset (host state'ine de yazilir).
    const juce::String& getCurrentPresetName() const noexcept { return currentName; }
    void setCurrentPresetName (const juce::String&);

    // Testler icin: silinen dosya Geri Donusum Kutusu'na degil dogrudan silinir.
    void setUseRecycleBin (bool shouldUse) noexcept { useRecycleBin = shouldUse; }

private:
    juce::File fileFor (const juce::String& sanitisedName) const;
    juce::Result apply (const juce::ValueTree& state, const juce::String& name);

    juce::AudioProcessorValueTreeState& parameters;
    EffectChain& chain;
    OrderSetter setOrder;
    juce::File userDirectory;
    juce::String currentName;
    bool useRecycleBin = true;
};
