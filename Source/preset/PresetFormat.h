#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

// The .mfxpreset file format, shared by PresetManager (load/save) and
// PresetValidator (checks before import). Documented for users in
// docs/PRESET_PROMPT.md.
//
//   <MultiFXPreset formatVersion="1">
//     <PARAMETERS chainOrder="gate,drive,amp,cab,eq,mod,delay,reverb">
//       <PARAM id="amp_gain" value="6.5"/>
//       ...
//       <BLOCKS> ... </BLOCKS>   (optional: per-block settings, e.g. the cab IR path)
//     </PARAMETERS>
//   </MultiFXPreset>
//
// Bump currentVersion only for changes that older builds would load wrongly.
namespace PresetFormat
{
    inline const juce::Identifier rootTag { "MultiFXPreset" };
    inline const juce::Identifier versionAttribute { "formatVersion" };
    inline const juce::Identifier chainOrderAttribute { "chainOrder" };
    inline const juce::Identifier paramTag { "PARAM" };
    inline const juce::Identifier blocksTag { "BLOCKS" };
    inline const juce::String fileExtension { ".mfxpreset" };

    constexpr int currentVersion = 1;

    // Finds a preset inside pasted text, e.g. an AI answer with prose and a
    // ```xml code block around it: from "<?xml" (or "<MultiFXPreset") to the
    // closing "</MultiFXPreset>". Empty if there is none.
    inline juce::String extractFromText (const juce::String& text)
    {
        const auto closing = "</" + rootTag.toString() + ">";
        const auto end = text.indexOf (closing);
        if (end < 0)
            return {};

        auto start = text.substring (0, end).lastIndexOf ("<" + rootTag.toString());
        if (start < 0)
            return {};

        const auto declaration = text.substring (0, start).lastIndexOf ("<?xml");
        if (declaration >= 0 && text.substring (declaration, start).trim().endsWith ("?>"))
            start = declaration;

        return text.substring (start, end + closing.length());
    }
}
