#include "chain/StateMigration.h"

namespace
{
    // APVTS'in parametre kayit formati: <PARAM id="..." value="..."/>
    const juce::Identifier paramTag ("PARAM");
    const juce::Identifier idProperty ("id");
    const juce::Identifier valueProperty ("value");

    bool hasParameter (const juce::ValueTree& state, const juce::String& id)
    {
        return state.getChildWithProperty (idProperty, id).isValid();
    }

    void setParameter (juce::ValueTree& state, const juce::String& id, float value)
    {
        auto child = state.getChildWithProperty (idProperty, id);

        if (! child.isValid())
        {
            child = juce::ValueTree (paramTag);
            child.setProperty (idProperty, id, nullptr);
            state.appendChild (child, nullptr);
        }

        child.setProperty (valueProperty, value, nullptr);
    }
}

void StateMigration::prepareForLoad (juce::ValueTree& state,
                                     const juce::AudioProcessorValueTreeState& parameters,
                                     const EffectChain& chain)
{
    // Kayitta hangi parametreler vardi? (Varsayilanlari eklemeden ONCE bak.)
    juce::StringArray savedIds;
    for (const auto& child : state)
        if (child.hasType (paramTag))
            savedIds.add (child.getProperty (idProperty).toString());

    // 2. Kayit sirasinda yazilmamis bloklar kapali.
    juce::StringArray blocksToDisable;

    for (int i = 0; i < chain.getNumBlocks(); ++i)
    {
        const auto& block = chain.getBlock (i);
        const auto prefix = block.getId() + "_";
        const auto enabledId = EffectChain::enabledParameterId (block).getParamID();

        bool blockHasOwnParameters = false, anySaved = false;

        for (auto* parameter : parameters.processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            {
                const auto id = ranged->getParameterID();
                if (id.startsWith (prefix) && id != enabledId)
                {
                    blockHasOwnParameters = true;
                    anySaved = anySaved || savedIds.contains (id);
                }
            }

        if (blockHasOwnParameters && ! anySaved)
            blocksToDisable.add (enabledId);
    }

    // 0. Bugun olmayan parametreler atilir. APVTS bilinmeyen PARAM'lari agacta
    //    tasir ve bir sonraki kayda geri yazar; ayni ID ileride yeniden
    //    eklenirse eski deger "dirilirdi" (varsayilan yerine).
    for (int i = state.getNumChildren(); --i >= 0;)
    {
        const auto child = state.getChild (i);
        if (child.hasType (paramTag)
            && parameters.getParameter (child.getProperty (idProperty).toString()) == nullptr)
            state.removeChild (i, nullptr);
    }

    // 1. Eksik parametreler varsayilanla.
    for (auto* parameter : parameters.processor.getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
            if (! hasParameter (state, ranged->getParameterID()))
                setParameter (state, ranged->getParameterID(), ranged->convertFrom0to1 (ranged->getDefaultValue()));

    for (const auto& id : blocksToDisable)
        setParameter (state, id, 0.0f);
}
