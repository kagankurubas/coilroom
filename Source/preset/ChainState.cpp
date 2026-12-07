#include "preset/ChainState.h"

#include "chain/StateMigration.h"

namespace
{
    const juce::Identifier chainOrderProperty { "chainOrder" };
    const juce::Identifier blocksTag { "BLOCKS" };
    const juce::Identifier blockTag  { "BLOCK" };
    const juce::Identifier blockIdProperty { "id" };

    // APVTS'in parametre kayit formati: <PARAM id="..." value="..."/>
    const juce::Identifier paramTag ("PARAM");
    const juce::Identifier paramIdProperty ("id");
    const juce::Identifier paramValueProperty ("value");
}

bool ChainState::isGlobalParameter (const juce::String& parameterId, const EffectChain& chain)
{
    for (int i = 0; i < chain.getNumBlocks(); ++i)
        if (parameterId.startsWith (chain.getBlock (i).getId() + "_"))
            return false;
    return true;
}

juce::ValueTree ChainState::capture (juce::AudioProcessorValueTreeState& parameters,
                                     const EffectChain& chain, Scope scope)
{
    // copyState() derin kopya: sira ve blok bilgisini paylasilan agaca degil bu
    // kopyaya yaziyoruz.
    auto state = parameters.copyState();

    if (scope == Scope::blocksOnly)
        for (int i = state.getNumChildren(); --i >= 0;)
        {
            const auto child = state.getChild (i);
            if (child.hasType (paramTag) && isGlobalParameter (child.getProperty (paramIdProperty).toString(), chain))
                state.removeChild (i, nullptr);
        }

    state.setProperty (chainOrderProperty, chain.getRequestedOrder().toString (chain.getBlockIds()), nullptr);

    juce::ValueTree blocks (blocksTag);
    for (int i = 0; i < chain.getNumBlocks(); ++i)
    {
        juce::ValueTree blockState (blockTag);
        blockState.setProperty (blockIdProperty, chain.getBlock (i).getId(), nullptr);
        chain.getBlock (i).saveState (blockState);
        blocks.appendChild (blockState, nullptr);
    }
    state.appendChild (blocks, nullptr);

    return state;
}

std::optional<ChainOrder> ChainState::restore (juce::ValueTree state, juce::AudioProcessorValueTreeState& parameters,
                                               EffectChain& chain, Scope scope)
{
    if (! state.hasType (parameters.state.getType()))
        return std::nullopt;

    // Disaridan gelen agaci degistirmeden calis.
    state = state.createCopy();

    // Eski/eksik/bozuk sira bilgisi de gecerli bir siraya donusur (fromString).
    const auto orderText = state.getProperty (chainOrderProperty).toString();
    state.removeProperty (chainOrderProperty, nullptr);

    // Blok ayarlarini APVTS agacina karistirmadan ayir.
    const auto blocks = state.getChildWithName (blocksTag);
    state.removeChild (blocks, nullptr);

    if (scope == Scope::blocksOnly)
    {
        // Preset global ayarlari degistirmez: agaca su anki degerleri yaz.
        // (Yazilmasa StateMigration onlari varsayilana dondururdu.)
        for (int i = state.getNumChildren(); --i >= 0;)
            if (state.getChild (i).hasType (paramTag)
                && isGlobalParameter (state.getChild (i).getProperty (paramIdProperty).toString(), chain))
                state.removeChild (i, nullptr);

        for (auto* parameter : parameters.processor.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                if (isGlobalParameter (ranged->getParameterID(), chain))
                {
                    juce::ValueTree param (paramTag);
                    param.setProperty (paramIdProperty, ranged->getParameterID(), nullptr);
                    param.setProperty (paramValueProperty, ranged->convertFrom0to1 (ranged->getValue()), nullptr);
                    state.appendChild (param, nullptr);
                }
    }

    // Eksik parametreler varsayilana; kayit aninda yazilmamis bloklar kapali.
    StateMigration::prepareForLoad (state, parameters, chain);
    parameters.replaceState (state);

    // Kaydi olmayan blok gecersiz ValueTree alir: varsayilanina doner (or. dahili IR).
    for (int i = 0; i < chain.getNumBlocks(); ++i)
        chain.getBlock (i).loadState (blocks.getChildWithProperty (blockIdProperty, chain.getBlock (i).getId()));

    return ChainOrder::fromString (orderText, chain.getBlockIds());
}
