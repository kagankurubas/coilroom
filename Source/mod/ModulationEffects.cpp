#include "mod/ModulationEffect.h"
#include "mod/RotaryEffect.h"

std::vector<ModulationEffectEntry> createModulationEffects()
{
    std::vector<ModulationEffectEntry> effects;
    effects.push_back ({ "Rotary", std::make_unique<RotaryEffect>() });
    // Yeni tipler (Chorus, Flanger, Phaser...) BURAYA, sona eklenir.
    return effects;
}
