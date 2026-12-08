#include "mod/ChorusEffect.h"
#include "mod/ModulationEffect.h"
#include "mod/RotaryEffect.h"

std::vector<ModulationEffectEntry> createModulationEffects()
{
    std::vector<ModulationEffectEntry> effects;
    effects.push_back ({ "Rotary", std::make_unique<RotaryEffect>() });
    effects.push_back ({ "Chorus", std::make_unique<ChorusEffect>() });
    // Yeni tipler (Flanger, Phaser...) BURAYA, sona eklenir.
    return effects;
}
