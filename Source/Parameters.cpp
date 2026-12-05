#include "Parameters.h"

namespace Params
{
    namespace
    {
        juce::AudioParameterFloatAttributes decibelAttributes()
        {
            return juce::AudioParameterFloatAttributes()
                .withLabel ("dB")
                .withStringFromValueFunction ([] (float value, int)
                {
                    return (value > 0.0f ? "+" : "") + juce::String (value, 1) + " dB";
                })
                .withValueFromStringFunction ([] (const juce::String& text)
                {
                    return text.retainCharacters ("+-.0123456789").getFloatValue();
                });
        }
    }

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout (const EffectChain& chain)
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            ID::inputGain, "Input Gain",
            juce::NormalisableRange<float> (Range::inputGainMinDb, Range::inputGainMaxDb, 0.1f),
            0.0f, decibelAttributes()));

        // Output icin -12 dB merkezli skew: knob'un ust yarisi 0 dB civarinda
        // daha hassas ayar verir.
        juce::NormalisableRange<float> outputRange (Range::outputGainMinDb, Range::outputGainMaxDb, 0.1f);
        outputRange.setSkewForCentre (-12.0f);

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            ID::outputGain, "Output Gain", outputRange, 0.0f, decibelAttributes()));

        // Bir kurulum ayari, muzikal bir parametre degil: automation'a kapali.
        layout.add (std::make_unique<juce::AudioParameterChoice> (
            ID::inputChannel, "Input Channel", juce::StringArray { "Input 1", "Input 2" }, 0,
            juce::AudioParameterChoiceAttributes().withAutomatable (false)));

        chain.addParametersTo (layout);

        return layout;
    }
}
