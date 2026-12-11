#include "preset/PresetValidator.h"

#include "preset/PresetFormat.h"

#include <algorithm>
#include <cmath>

namespace
{
    juce::String formatNumber (double value)
    {
        auto text = juce::String (value, 3);
        if (text.containsChar ('.'))
            text = text.trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
        return text == "-0" ? juce::String ("0") : text;
    }

    // Accepts what juce::String::getDoubleValue would read without guessing:
    // an optional sign, digits, an optional fraction and exponent.
    bool parseNumber (const juce::String& text, double& result)
    {
        const auto trimmed = text.trim();
        if (trimmed.isEmpty() || ! trimmed.containsOnly ("+-0123456789.eE") || ! trimmed.containsAnyOf ("0123456789"))
            return false;

        result = trimmed.getDoubleValue();
        return std::isfinite (result);
    }

    // "0 = Clean, 1 = Blues, ..."
    juce::String describeChoices (const juce::StringArray& choices)
    {
        juce::StringArray parts;
        for (int i = 0; i < choices.size(); ++i)
            parts.add (juce::String (i) + " = " + choices[i]);
        return parts.joinIntoString (", ");
    }

    struct Checker
    {
        const juce::AudioProcessorValueTreeState& parameters;
        const EffectChain& chain;
        PresetValidator::Report report;

        void error (const juce::String& message)   { report.issues.push_back ({ true, message }); }
        void warning (const juce::String& message) { report.issues.push_back ({ false, message }); }

        const EffectBlock* blockForParameter (const juce::String& id) const
        {
            for (int i = 0; i < chain.getNumBlocks(); ++i)
                if (id.startsWith (chain.getBlock (i).getId() + "_"))
                    return &chain.getBlock (i);
            return nullptr;
        }

        juce::StringArray parameterIdsOf (const EffectBlock& block) const
        {
            juce::StringArray ids;
            for (auto* parameter : parameters.processor.getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                    if (ranged->getParameterID().startsWith (block.getId() + "_"))
                        ids.add (ranged->getParameterID());
            return ids;
        }

        void checkValue (const juce::RangedAudioParameter& parameter, const juce::String& id, double value)
        {
            if (auto* choice = dynamic_cast<const juce::AudioParameterChoice*> (&parameter))
            {
                if (value != std::floor (value) || value < 0 || value >= choice->choices.size())
                    error (id + " = " + formatNumber (value) + ": must be a whole number ("
                           + describeChoices (choice->choices) + ").");
                return;
            }

            if (dynamic_cast<const juce::AudioParameterBool*> (&parameter) != nullptr)
            {
                if (value != 0.0 && value != 1.0)
                    error (id + " = " + formatNumber (value) + ": must be 0 (off) or 1 (on).");
                return;
            }

            const auto& range = parameter.getNormalisableRange();
            if (value < range.start || value > range.end)
                error (id + " = " + formatNumber (value) + ": out of range, allowed "
                       + formatNumber (range.start) + " to " + formatNumber (range.end)
                       + (parameter.getLabel().isNotEmpty() ? " " + parameter.getLabel() : juce::String()) + ".");
        }

        void checkParameters (const juce::XmlElement& state)
        {
            juce::StringArray seen;
            juce::StringArray enabledOn;

            for (auto* child : state.getChildIterator())
            {
                if (child->hasTagName (PresetFormat::blocksTag.toString()))
                {
                    checkBlockSettings (*child);
                    continue;
                }

                if (! child->hasTagName (PresetFormat::paramTag.toString()))
                {
                    warning ("<" + child->getTagName() + "> is not part of the format and is ignored.");
                    continue;
                }

                const auto id = child->getStringAttribute ("id").trim();
                if (id.isEmpty())
                {
                    error ("A <PARAM> has no id attribute.");
                    continue;
                }

                if (seen.contains (id))
                {
                    error (id + " is listed more than once.");
                    continue;
                }
                seen.add (id);

                double value = 0.0;
                if (! child->hasAttribute ("value") || ! parseNumber (child->getStringAttribute ("value"), value))
                {
                    error (id + ": value \"" + child->getStringAttribute ("value") + "\" is not a number.");
                    continue;
                }

                auto* parameter = dynamic_cast<juce::RangedAudioParameter*> (parameters.getParameter (id));
                const auto* block = blockForParameter (id);

                if (parameter == nullptr)
                {
                    if (block != nullptr)
                        error (id + " is not a parameter. Parameters of the " + block->getName() + " block: "
                               + parameterIdsOf (*block).joinIntoString (", ") + ".");
                    else
                        error (id + " is not a parameter. Every parameter id starts with a block id: "
                               + chain.getBlockIds().joinIntoString (", ") + ".");
                    continue;
                }

                if (block == nullptr)
                {
                    warning (id + " is a global setting (not part of a preset) and is ignored.");
                    continue;
                }

                checkValue (*parameter, id, value);

                if (id == EffectChain::enabledParameterId (*block).getParamID() && value == 1.0)
                    enabledOn.add (block->getId());
            }

            // A block whose own parameters are all missing loads switched off
            // (StateMigration: such a block did not exist when the state was saved).
            for (int i = 0; i < chain.getNumBlocks(); ++i)
            {
                const auto& block = chain.getBlock (i);
                if (! enabledOn.contains (block.getId()))
                    continue;

                const auto enabledId = EffectChain::enabledParameterId (block).getParamID();
                bool hasOwnParameter = false;
                for (const auto& id : seen)
                    hasOwnParameter = hasOwnParameter || (id.startsWith (block.getId() + "_") && id != enabledId);

                auto ownIds = parameterIdsOf (block);
                ownIds.removeString (enabledId);
                if (! hasOwnParameter && ! ownIds.isEmpty())
                    error (enabledId + " = 1 but no other " + block.getName() + " parameter is listed, so the block "
                           "would load switched off. List at least one of: " + ownIds.joinIntoString (", ") + ".");
            }
        }

        // Per-block settings (e.g. the cab's IR file). A path to a file that is
        // not on this computer loads as the block's default.
        void checkBlockSettings (const juce::XmlElement& blocks)
        {
            for (auto* blockState : blocks.getChildIterator())
                for (int i = 0; i < blockState->getNumAttributes(); ++i)
                {
                    const auto value = blockState->getAttributeValue (i);
                    if (juce::File::isAbsolutePath (value) && ! juce::File (value).existsAsFile())
                        warning (blockState->getStringAttribute ("id") + ": file not found (" + value
                                 + "); the block uses its default.");
                }
        }

        void checkChainOrder (const juce::XmlElement& state)
        {
            if (! state.hasAttribute (PresetFormat::chainOrderAttribute.toString()))
                return; // default order: fine

            const auto blockIds = chain.getBlockIds();
            juce::StringArray listed;

            for (auto token : juce::StringArray::fromTokens (state.getStringAttribute (PresetFormat::chainOrderAttribute.toString()), ",", {}))
            {
                token = token.trim();
                if (! blockIds.contains (token))
                    error ("chainOrder: \"" + token + "\" is not a block. Blocks: " + blockIds.joinIntoString (", ") + ".");
                else if (listed.contains (token))
                    error ("chainOrder: \"" + token + "\" is listed more than once.");
                else
                    listed.add (token);
            }

            // Sadece preset'in ACTIGI bloklar: kapali (ya da hic yazilmamis, yani kapali
            // yuklenen) bir blogun yeri sesi degistirmez. Yeni eklenen bloklar
            // (or. fuzz) eski preset'lerde boylece uyari uretmez.
            auto isSwitchedOn = [&] (const juce::String& blockId)
            {
                for (auto* param : state.getChildIterator())
                    if (param->getStringAttribute ("id") == blockId + "_enabled")
                        return param->getDoubleAttribute ("value") != 0.0;
                return false;
            };

            juce::StringArray missing;
            for (const auto& id : blockIds)
                if (! listed.contains (id) && isSwitchedOn (id))
                    missing.add (id);

            if (! missing.isEmpty())
                warning ("chainOrder does not list " + missing.joinIntoString (", ")
                         + "; they keep their default position.");
        }

        void check (const juce::XmlElement& root)
        {
            if (! PresetFormat::isRootTag (root.getTagName()))
            {
                error ("The root element must be <" + PresetFormat::rootTag.toString() + ">, not <" + root.getTagName() + ">.");
                return;
            }

            const auto version = root.getIntAttribute (PresetFormat::versionAttribute.toString(), 0);
            if (version > PresetFormat::currentVersion)
                warning ("formatVersion " + juce::String (version) + " is newer than this build understands ("
                         + juce::String (PresetFormat::currentVersion) + "); some settings may be ignored.");
            else if (version < 1)
                warning ("formatVersion is missing; assuming " + juce::String (PresetFormat::currentVersion) + ".");

            const auto stateTag = parameters.state.getType().toString();
            auto* state = root.getChildByName (stateTag);
            if (state == nullptr)
            {
                error ("<" + stateTag + "> is missing inside <" + root.getTagName() + ">.");
                return;
            }

            checkParameters (*state);
            checkChainOrder (*state);
        }
    };
}

bool PresetValidator::Report::hasErrors() const
{
    return count (true) > 0;
}

int PresetValidator::Report::count (bool errors) const
{
    return (int) std::count_if (issues.begin(), issues.end(), [errors] (const Issue& issue) { return issue.isError == errors; });
}

juce::String PresetValidator::Report::toText() const
{
    juce::StringArray lines;
    for (const auto& issue : issues)
        lines.add ((issue.isError ? "ERROR: " : "WARNING: ") + issue.message);
    return lines.joinIntoString ("\n");
}

PresetValidator::Report PresetValidator::checkText (const juce::String& xmlText,
                                                    const juce::AudioProcessorValueTreeState& parameters,
                                                    const EffectChain& chain)
{
    Checker checker { parameters, chain, {} };

    juce::XmlDocument document (xmlText);
    const auto root = document.getDocumentElement();

    // XmlDocument can return an element for truncated input; the parse error decides.
    if (root == nullptr || document.getLastParseError().isNotEmpty())
        checker.error ("Not valid XML: " + (document.getLastParseError().isNotEmpty() ? document.getLastParseError()
                                                                                        : juce::String ("empty file")) + ".");
    else
        checker.check (*root);

    return checker.report;
}

PresetValidator::Report PresetValidator::checkFile (const juce::File& file,
                                                    const juce::AudioProcessorValueTreeState& parameters,
                                                    const EffectChain& chain)
{
    if (! file.existsAsFile())
    {
        Report report;
        report.issues.push_back ({ true, "File not found: " + file.getFullPathName() });
        return report;
    }

    return checkText (file.loadFileAsString(), parameters, chain);
}
