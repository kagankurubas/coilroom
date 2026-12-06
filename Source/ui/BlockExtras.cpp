#include "ui/BlockExtras.h"

#include "blocks/CabBlock.h"
#include "blocks/EqBlock.h"
#include "blocks/GateBlock.h"
#include "ui/EqCurveView.h"
#include "ui/GateMeterView.h"
#include "ui/IrLoaderView.h"

BlockExtra createBlockExtra (EffectBlock& block)
{
    if (auto* cab = dynamic_cast<CabBlock*> (&block))
        return { std::make_unique<IrLoaderView> (*cab), "Impulse Response", 260 };

    if (auto* gate = dynamic_cast<GateBlock*> (&block))
        return { std::make_unique<GateMeterView> (*gate), "Seviye / Esik", 260 };

    if (auto* eq = dynamic_cast<EqBlock*> (&block))
        return { std::make_unique<EqCurveView> (*eq), "Frekans Yaniti", 220 };

    return {};
}
