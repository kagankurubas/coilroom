#include "ui/BlockExtras.h"

#include "blocks/CabBlock.h"
#include "blocks/DelayBlock.h"
#include "blocks/EqBlock.h"
#include "blocks/GateBlock.h"
#include "ui/EqCurveView.h"
#include "ui/GateMeterView.h"
#include "ui/IrLoaderView.h"
#include "ui/TapTempoView.h"

BlockExtra createBlockExtra (EffectBlock& block, juce::AudioProcessorValueTreeState& state)
{
    if (auto* cab = dynamic_cast<CabBlock*> (&block))
        return { std::make_unique<IrLoaderView> (*cab), "Impulse Response", 260 };

    if (auto* gate = dynamic_cast<GateBlock*> (&block))
        return { std::make_unique<GateMeterView> (*gate), "Seviye / Esik", 260 };

    if (auto* eq = dynamic_cast<EqBlock*> (&block))
        return { std::make_unique<EqCurveView> (*eq), "Frekans Yaniti", 220 };

    if (auto* delay = dynamic_cast<DelayBlock*> (&block))
        return { std::make_unique<TapTempoView> (*delay, state), "Tempo", 100 };

    return {};
}
