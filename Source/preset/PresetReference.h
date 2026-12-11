#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include "chain/EffectChain.h"

// Generates the parameter reference for preset authors (people and AI) from the
// real parameter layout: every block, its description, and for each parameter
// the id, the allowed values and the default. Lives in docs/PRESET_PROMPT.md
// between the markers below; the "Docs" unit test fails when the file is out
// of date, so the documentation cannot drift from the code.
//
// To refresh the file after changing parameters:
//   set COILROOM_UPDATE_DOCS=1, then run CoilroomTests Docs
namespace PresetReference
{
    inline const juce::String beginMarker { "<!-- BEGIN GENERATED: parameter reference (do not edit by hand) -->" };
    inline const juce::String endMarker   { "<!-- END GENERATED: parameter reference -->" };

    juce::String markdown (const juce::AudioProcessorValueTreeState&, const EffectChain&);

    // Replaces the text between the markers. Returns an empty string if the
    // markers are missing or out of order.
    juce::String replaceGeneratedSection (const juce::String& document, const juce::String& generated);
}
