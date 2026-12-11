#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <vector>

#include "chain/EffectChain.h"
#include "preset/PresetFormat.h"
#include "preset/PresetValidator.h"

// Preset'ler: kodda tanimli factory preset'ler (salt okunur) + kullanicinin
// kaydettikleri. Kullanici preset'i, kullanici klasorunde (varsayilan:
// %APPDATA%\Coilroom\Presets) her biri ayri bir .coilpreset (XML) dosyasidir;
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

    // %APPDATA%\Coilroom\Presets. Ilk cagrida eski MultiFX klasorundeki
    // preset'leri buraya kopyalar (bkz. migrateLegacyUserDirectory).
    static juce::File getDefaultUserDirectory();

    // Isim degisikligi: legacyDirectory'deki .mfxpreset dosyalarini directory'ye
    // .coilpreset olarak kopyalar. Sadece directory henuz yoksa calisir (bir kez);
    // eski klasore dokunmaz. Kopyalanan dosya sayisini dondurur.
    static int migrateLegacyUserDirectory (const juce::File& legacyDirectory, const juce::File& directory);
    static inline const juce::String fileExtension = PresetFormat::fileExtension;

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

    // Disaridan bir .coilpreset (ya da eski .mfxpreset): kullanici klasorune (dosya adiyla) kopyalar ve
    // yukler. Ayni adda preset varsa uzerine yazar (onayi GUI sorar; hedefi
    // importDestinationFor verir). Dosyayi once PresetValidator ile kontrol edin.
    juce::Result importPreset (const juce::File& source);
    juce::File importDestinationFor (const juce::File& source) const;

    // Disaridan gelen metin (or. AI'nin cevabi, PresetFormat::extractFromText ile
    // ayiklanmis XML): 'name' adiyla kullanici klasorune yazar ve yukler.
    juce::Result importPresetText (const juce::String& name, const juce::String& xmlText);

    // Import'tan once: bu plugin'in parametrelerine gore kontrol (bkz. PresetValidator).
    PresetValidator::Report check (const juce::File&) const;
    PresetValidator::Report check (const juce::String& xmlText) const;

    // Su anki ayarlari (gecerli preset'i degistirmeden) istenen dosyaya yazar.
    juce::Result exportCurrent (const juce::File& destination);

    const juce::File& getUserDirectory() const noexcept { return userDirectory; }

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
    juce::File legacyFileFor (const juce::String& sanitisedName) const;
    void removeLegacyCopy (const juce::String& sanitisedName) const;
    juce::File fileFor (const juce::String& sanitisedName) const;
    juce::Result writePresetFile (const juce::File&);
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
