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

    // getPresets() sirasindaki index ile yukler (MIDI Program Change: 0 = ilk factory).
    juce::Result loadByIndex (int index);

    // Listede gecerli preset'ten 'step' kadar ileri/geri (sondan basa doner).
    // Gecerli preset listede yoksa: ileri -> ilk, geri -> son.
    juce::Result loadAdjacent (int step);

    // Gecerli preset'in listedeki yeri, yoksa -1. Ayni ad hem factory hem
    // kullanicida varsa kullanici preset'i (kaydedilen ad gecerli preset olur).
    int indexOfCurrent (const std::vector<Preset>&) const;

    // Ayni adda kullanici preset'i varsa uzerine yazar (onayi GUI sorar).
    juce::Result saveUserPreset (const juce::String& name);
    bool userPresetExists (const juce::String& name) const;
    juce::Result deleteUserPreset (const Preset&);

    // Dosya adi olarak gecerli hale getirilmis, bos olabilen ad.
    static juce::String sanitiseName (const juce::String& name);

    // Son yuklenen/kaydedilen preset (host state'ine de yazilir).
    const juce::String& getCurrentPresetName() const noexcept { return currentName; }

    // Gecerli preset yuklendigi/kaydedildigi andan beri degisti mi (bir knob
    // degisip eski degerine donerse "degismedi" sayilir). Preset yoksa false.
    // Durumu yakalayip karsilastirir: GUI'den ~5 Hz yoklamak icin yeterince ucuz.
    bool isModified();

    // Host projesi yuklenince: o anki state'i referans al. Proje kaydedilirken
    // preset degistirilmis idiyse (wasModified) yeniden yukleme/kayda kadar "degisti" kalir.
    void restoreSession (const juce::String& presetName, bool wasModified);

    // Testler icin: silinen dosya Geri Donusum Kutusu'na degil dogrudan silinir.
    void setUseRecycleBin (bool shouldUse) noexcept { useRecycleBin = shouldUse; }

private:
    juce::File fileFor (const juce::String& sanitisedName) const;
    juce::Result apply (const juce::ValueTree& state, const juce::String& name);
    void setCurrent (const juce::String& name, bool forceModified);
    juce::ValueTree captureBlocks();

    juce::AudioProcessorValueTreeState& parameters;
    EffectChain& chain;
    OrderSetter setOrder;
    juce::File userDirectory;
    juce::String currentName;
    juce::ValueTree reference;     // gecerli preset yuklendigi/kaydedildigi andaki state
    bool forcedModified = false;
    bool useRecycleBin = true;
};
