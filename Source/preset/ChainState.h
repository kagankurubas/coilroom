#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <optional>

#include "chain/EffectChain.h"

// Plugin ayarlarinin ValueTree'ye yazilmasi / geri okunmasi. Host'un proje
// kaydi (get/setStateInformation) ve preset'ler AYNI kodu kullanir:
//
//   <PARAMETERS chainOrder="gate,drive,amp,...">       APVTS agaci + zincir sirasi
//     <PARAM id="amp_gain" value="6.5"/> ...           tum parametreler (blok enable'lari dahil)
//     <BLOCKS><BLOCK id="cab" irFile="..."/></BLOCKS>  parametre olmayan blok ayarlari
//   </PARAMETERS>
//
// Yuklerken StateMigration uygulanir: kayitta olmayan parametreler
// varsayilana, kayit aninda henuz yazilmamis bloklar kapali.
//
// Sadece message thread. Audio thread parametreleri APVTS atomic'lerinden,
// sirayi EffectChain::requestOrder'in atomic'inden okur; burada lock gerekmez.
namespace ChainState
{
    enum class Scope
    {
        everything, // host projesi: global ayarlar (input/output gain, giris kanali) dahil
        blocksOnly  // preset: sadece bloklar; global ayarlar kaydedilmez, yuklerken korunur
    };

    // Bir zincir blogunun parametresi degilse "global" (input/output gain...).
    bool isGlobalParameter (const juce::String& parameterId, const EffectChain&);

    juce::ValueTree capture (juce::AudioProcessorValueTreeState&, const EffectChain&, Scope);

    // State gecerliyse uygular ve uygulanmasi gereken zincir sirasini dondurur
    // (cagiran setChainOrder ile uygular, GUI'ye haber verir). Agac bu plugin'e
    // ait degilse hicbir sey degistirmez, std::nullopt doner.
    std::optional<ChainOrder> restore (juce::ValueTree state, juce::AudioProcessorValueTreeState&,
                                       EffectChain&, Scope);
}
