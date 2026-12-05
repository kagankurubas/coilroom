#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Tum parametre ID'leri tek yerde. ID string'leri host'un kaydettigi state'in
// parcasi oldugu icin bir kez yayinlandiktan sonra DEGISTIRILMEMELI.
namespace Params
{
    namespace ID
    {
        inline const juce::ParameterID inputGain  { "inputGain",  1 };
        inline const juce::ParameterID outputGain { "outputGain", 1 };
    }

    namespace Range
    {
        inline constexpr float inputGainMinDb  = -24.0f;
        inline constexpr float inputGainMaxDb  =  24.0f;
        inline constexpr float outputGainMinDb = -60.0f;
        inline constexpr float outputGainMaxDb =  12.0f;
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
