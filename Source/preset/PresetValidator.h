#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <vector>

#include "chain/EffectChain.h"

// Checks a .coilpreset file before it is imported, so a hand-written or
// AI-written preset never loads silently wrong. Loading itself is forgiving
// (unknown IDs are dropped, values are clamped, missing values fall back to
// defaults); the validator reports every such case instead.
//
// Errors: the file would not load as written (bad XML, unknown parameter,
// value out of range, block switched on without any of its parameters).
// Warnings: it loads, but something is ignored or filled in.
//
// The messages are meant to be pasted back to an AI ("fix these"), so each one
// names the parameter and says what is allowed.
//
// Message thread / tools only (parses XML, allocates).
class PresetValidator
{
public:
    struct Issue
    {
        bool isError = true;
        juce::String message;
    };

    struct Report
    {
        std::vector<Issue> issues;

        bool hasErrors() const;
        int count (bool errors) const;

        // One issue per line, "ERROR: ..." / "WARNING: ...".
        juce::String toText() const;
    };

    static Report checkText (const juce::String& xmlText, const juce::AudioProcessorValueTreeState&, const EffectChain&);
    static Report checkFile (const juce::File&, const juce::AudioProcessorValueTreeState&, const EffectChain&);
};
