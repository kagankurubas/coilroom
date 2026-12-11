#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

// Zincirdeki her efektin (gate, drive, amp, eq, delay, reverb...) uyguladigi interface.
//
// Kanal sozlesmesi:
//   - Zincir mono baslar; process() 1 kanalli block alir.
//   - producesStereo() true donen ilk bloktan once zincir kanal 0'i kanal 1'e
//     kopyalar; o bloktan itibaren tum bloklar 2 kanal alir.
//   - Bu yuzden her blok hem 1 hem 2 kanali isleyebilmeli; prepare() her zaman
//     numChannels = 2 ile cagrilir (kanal basina state'i hazir tutmak icin).
//
// Thread sozlesmesi:
//   - addParameters / attachParameters: constructor sirasinda, message thread.
//   - prepare: audio thread durmusken. Allocation SADECE burada.
//   - reset / process: audio thread. Allocation, lock, sistem cagrisi yok.
//
// Bypass (on/off): EffectChain her blok icin bir "<id>_enabled" parametresi
// ekler ve varsayilan olarak crossfade'i kendisi yapar. Kapatilinca kuyrugu
// dogal sonmesi gereken bloklar (delay/reverb "trails") handlesOwnBypass()
// ile bunu devralir: zincir o blogu her zaman process eder ve sadece
// setEnabled() ile durumu bildirir.
class EffectBlock
{
public:
    EffectBlock (juce::String blockId, juce::String displayName)
        : id (std::move (blockId)), name (std::move (displayName)) {}

    virtual ~EffectBlock() = default;

    // ID: state ve parametre ID'lerinin parcasi, yayinlandiktan sonra degismemeli.
    const juce::String& getId() const noexcept   { return id; }
    const juce::String& getName() const noexcept { return name; }

    // Blok kendi parametre ID'lerini bununla uretir: "<blockId>_<suffix>".
    juce::ParameterID makeParameterId (const juce::String& suffix) const
    {
        return { id + "_" + suffix, 1 };
    }

    // Blogun parametrelerini host'a bildirmek icin gruba ekler.
    virtual void addParameters (juce::AudioProcessorParameterGroup&) {}

    // One or two sentences for users and AI preset authors: what the block does
    // and how its controls behave. Shown in docs/PRESET_PROMPT.md (generated).
    virtual juce::String getDescription() const { return {}; }

    // APVTS olustuktan sonra: parametrelerin std::atomic<float>* pointer'larini al.
    virtual void attachParameters (juce::AudioProcessorValueTreeState&) {}

    virtual void prepare (const juce::dsp::ProcessSpec& spec) = 0;

    // Ic state'i (filtre gecmisi, delay buffer'i...) sifirla. Bypass'tan donuste
    // ve zincir sirasi degisince cagrilir.
    virtual void reset() noexcept = 0;

    // In-place isleme. Block'un kanal sayisi 1 veya 2 olabilir.
    virtual void process (const juce::dsp::ProcessContextReplacing<float>& context) noexcept = 0;

    // Mono girisi stereo'ya acan bloklar (stereo delay, reverb) true dondurur.
    virtual bool producesStereo() const noexcept { return false; }

    // "<id>_enabled" parametresinin varsayilani (yeni proje / sifir state).
    virtual bool isOnByDefault() const noexcept { return true; }

    // true ise: blok kapaliyken de process() edilir; kapali halde girisini
    // tiksiz kesmek ve dry'i gecirmek blogun isidir. Kuyruk bittiyse process()
    // hicbir sey yapmadan donebilir (CPU tasarrufu).
    virtual bool handlesOwnBypass() const noexcept { return false; }
    virtual void setEnabled (bool shouldBeEnabled) noexcept { juce::ignoreUnused (shouldBeEnabled); }

    // Host'un tempo'su (BPM); host vermiyorsa (Standalone, transport bilgisi
    // yok) 0. Processor her process block'tan once cagirir: audio thread.
    virtual void setHostTempo (double bpm) noexcept { juce::ignoreUnused (bpm); }

    // Tip secen bloklarda (Mod) bazi parametreler secili tipte kullanilmaz;
    // UI onlari soluk gosterir. parameterId tam ID'dir ("mod_rate").
    // Message thread; parametre degerlerini atomic'lerden okur.
    virtual bool isParameterRelevant (const juce::String& parameterId) const
    {
        juce::ignoreUnused (parameterId);
        return true;
    }

    // Parametre OLMAYAN ayarlar (or. yuklenen IR dosyasinin yolu) icin.
    // Host state kaydederken/yuklerken cagrilir: message thread ya da host'un
    // baska bir thread'i, ama ASLA audio thread. Eski projelerde blockState
    // gecersiz (isValid() == false) olabilir: varsayilanlara donun.
    virtual void saveState (juce::ValueTree& blockState) const { juce::ignoreUnused (blockState); }
    virtual void loadState (const juce::ValueTree& blockState) { juce::ignoreUnused (blockState); }

private:
    const juce::String id;
    const juce::String name;

    JUCE_DECLARE_NON_COPYABLE (EffectBlock)
};
