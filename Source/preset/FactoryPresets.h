#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <utility>
#include <vector>

#include "chain/EffectChain.h"

// Kodda tanimli, salt okunur preset'ler. Her biri:
//  - acik bloklarin listesi (listede olmayan blok KAPALI),
//  - varsayilandan farkli parametre degerleri (gercek birimlerle: Hz, %, 0..10,
//    choice icin secenek index'i, bool icin 0/1).
// Geri kalan her parametre varsayilan degerindedir; zincir varsayilan sirada.
namespace FactoryPresets
{
    struct Definition
    {
        juce::String name;
        juce::StringArray enabledBlocks;
        std::vector<std::pair<juce::String, float>> values;
    };

    const std::vector<Definition>& getAll();

    // Tam bir ChainState agaci (bkz. ChainState): tum blok parametreleri dahil,
    // global parametreler haric. Message thread.
    juce::ValueTree build (const Definition&, const juce::AudioProcessorValueTreeState&, const EffectChain&);
}
