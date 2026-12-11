#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

// The .coilpreset preset file format, shared by PresetManager (load/save) and
// PresetValidator (checks before import). Documented for users in
// docs/PRESET_PROMPT.md.
//
//   <CoilroomPreset formatVersion="1">
//     <PARAMETERS chainOrder="gate,fuzz,drive,amp,cab,eq,mod,delay,reverb">
//       <PARAM id="amp_gain" value="6.5"/>
//       ...
//       <BLOCKS> ... </BLOCKS>   (optional: per-block settings, e.g. the cab IR path)
//     </PARAMETERS>
//   </CoilroomPreset>
//
// Files from before the rename (.mfxpreset, <MultiFXPreset>) are still read:
// shared presets and old AI answers keep working. New files use the new names.
//
// Bump currentVersion only for changes that older builds would load wrongly.
namespace PresetFormat
{
    inline const juce::Identifier rootTag { "CoilroomPreset" };
    inline const juce::Identifier legacyRootTag { "MultiFXPreset" };
    inline const juce::Identifier versionAttribute { "formatVersion" };
    inline const juce::Identifier chainOrderAttribute { "chainOrder" };
    inline const juce::Identifier paramTag { "PARAM" };
    inline const juce::Identifier blocksTag { "BLOCKS" };
    inline const juce::String fileExtension { ".coilpreset" };
    inline const juce::String legacyFileExtension { ".mfxpreset" };

    // Both the current and the pre-rename root tag.
    inline bool isRootTag (const juce::String& tagName)
    {
        return tagName == rootTag.toString() || tagName == legacyRootTag.toString();
    }

    inline bool isPresetFile (const juce::File& file)
    {
        return file.hasFileExtension (fileExtension) || file.hasFileExtension (legacyFileExtension);
    }

    constexpr int currentVersion = 1;

    // Finds a preset inside pasted text, e.g. an AI answer with prose and a
    // ```xml code block around it: from "<?xml" (or "<CoilroomPreset") to the
    // closing "</CoilroomPreset>". Empty if there is none. Also finds the
    // pre-rename <MultiFXPreset>.
    inline juce::String extractFromText (const juce::String& text, const juce::Identifier& tag)
    {
        const auto closing = "</" + tag.toString() + ">";
        const auto end = text.indexOf (closing);
        if (end < 0)
            return {};

        auto start = text.substring (0, end).lastIndexOf ("<" + tag.toString());
        if (start < 0)
            return {};

        const auto declaration = text.substring (0, start).lastIndexOf ("<?xml");
        if (declaration >= 0 && text.substring (declaration, start).trim().endsWith ("?>"))
            start = declaration;

        return text.substring (start, end + closing.length());
    }

    inline juce::String extractFromText (const juce::String& text)
    {
        const auto current = extractFromText (text, rootTag);
        return current.isNotEmpty() ? current : extractFromText (text, legacyRootTag);
    }
}
