#include "ui/BlockExtras.h"
#include "Utf8.h"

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
        return { std::make_unique<IrLoaderView> (*cab), "IMPULSE RESPONSE", 260 };

    if (auto* gate = dynamic_cast<GateBlock*> (&block))
        return { std::make_unique<GateMeterView> (*gate), utf8 ("SEVİYE / EŞİK"), 260 };

    if (auto* eq = dynamic_cast<EqBlock*> (&block))
        return { std::make_unique<EqCurveView> (*eq), utf8 ("FREKANS YANITI"), 220 };

    if (auto* delay = dynamic_cast<DelayBlock*> (&block))
        return { std::make_unique<TapTempoView> (*delay, state), "TEMPO", 100 };

    return {};
}
