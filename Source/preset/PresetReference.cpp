#include "preset/PresetReference.h"

namespace
{
    juce::String formatNumber (double value)
    {
        auto text = juce::String (value, 3);
        if (text.containsChar ('.'))
            text = text.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
        return text == "-0" ? juce::String ("0") : text;
    }

    juce::String withLabel (const juce::String& text, const juce::RangedAudioParameter& parameter)
    {
        const auto label = parameter.getLabel().trim();
        return label.isEmpty() ? text : text + " " + label;
    }

    struct Row
    {
        juce::String values, defaultValue;
    };

    Row describe (const juce::RangedAudioParameter& parameter)
    {
        const auto defaultValue = parameter.convertFrom0to1 (parameter.getDefaultValue());

        if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (&parameter))
        {
            juce::StringArray options;
            for (int i = 0; i < choice->choices.size(); ++i)
                options.add (juce::String (i) + " = " + choice->choices[i]);

            const auto index = juce::roundToInt (defaultValue);
            return { options.joinIntoString (", "), juce::String (index) + " (" + choice->choices[index] + ")" };
        }

        if (dynamic_cast<const juce::AudioParameterBool*> (&parameter) != nullptr)
            return { "0 = off, 1 = on", defaultValue >= 0.5f ? "1 (on)" : "0 (off)" };

        const auto& range = parameter.getNormalisableRange();
        return { withLabel (formatNumber (range.start) + " to " + formatNumber (range.end), parameter),
                 withLabel (formatNumber (defaultValue), parameter) };
    }
}

juce::String PresetReference::markdown (const juce::AudioProcessorValueTreeState& parameters, const EffectChain& chain)
{
    juce::String text;
    text << "Block order (default signal flow): `" << chain.getBlockIds().joinIntoString (",") << "`\n";

    for (int i = 0; i < chain.getNumBlocks(); ++i)
    {
        const auto& block = chain.getBlock (i);

        text << "\n### `" << block.getId() << "`: " << block.getName() << "\n\n";
        if (block.getDescription().isNotEmpty())
            text << block.getDescription() << "\n\n";

        text << "| id | values | default |\n"
             << "|---|---|---|\n";

        for (auto* parameter : parameters.processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                if (ranged->getParameterID().startsWith (block.getId() + "_"))
                {
                    const auto row = describe (*ranged);
                    text << "| `" << ranged->getParameterID() << "` | " << row.values << " | " << row.defaultValue << " |\n";
                }
    }

    return text;
}

juce::String PresetReference::replaceGeneratedSection (const juce::String& document, const juce::String& generated)
{
    const auto begin = document.indexOf (beginMarker);
    const auto end = document.indexOf (endMarker);
    if (begin < 0 || end < begin)
        return {};

    return document.substring (0, begin + beginMarker.length()) + "\n\n" + generated + "\n" + document.substring (end);
}
