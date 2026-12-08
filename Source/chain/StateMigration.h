#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "chain/EffectChain.h"

// Kayitli bir state'i (APVTS agaci), yuklemeden ONCE bugunku parametre setine
// uyarlar. Message thread'de, replaceState'ten once cagrilir.
//
// 0. Bugun olmayan (silinmis/bilinmeyen) parametreler agactan atilir.
//
// 1. Kayitta olmayan parametreler VARSAYILAN degerle eklenir. (JUCE'un
//    replaceState'i eksik parametreyi oldugu degerde birakir: ayni state'i
//    yuklemek, o anki ayarlara gore farkli sonuc verirdi.)
//
// 2. Kayit sirasinda henuz yazilmamis bloklar KAPALI baslar: blogun "_enabled"
//    disinda tek bir parametresi bile kayitta yoksa, o blok o zaman ya yoktu
//    ya da yer tutucuydu (PassThrough). Boylece eski bir kaydin sesi, sonradan
//    eklenen bir efekt yuzunden degismez.
namespace StateMigration
{
    void prepareForLoad (juce::ValueTree& state,
                         const juce::AudioProcessorValueTreeState& parameters,
                         const EffectChain& chain);
}
