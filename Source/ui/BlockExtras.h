#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

#include "chain/EffectBlock.h"

// Parametreyle ifade edilemeyen, bloga ozel panel bilesenleri (IR secici,
// gate gostergesi...). Yeni bir blok boyle bir bilesen isterse buraya eklenir.
struct BlockExtra
{
    std::unique_ptr<juce::Component> component; // nullptr = ekstra yok
    juce::String label;
    int width = 0;
};

BlockExtra createBlockExtra (EffectBlock& block, juce::AudioProcessorValueTreeState& state);
