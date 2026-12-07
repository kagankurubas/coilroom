// StateMigration::prepareForLoad: eski kayitlarin yeni parametre setine uyarlanmasi.

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "blocks/DriveBlock.h"
#include "blocks/ModulationBlock.h"
#include "chain/StateMigration.h"

namespace
{
    juce::ValueTree makeState (std::initializer_list<std::pair<const char*, float>> values)
    {
        juce::ValueTree state ("PARAMETERS");
        for (const auto& [id, value] : values)
        {
            juce::ValueTree param ("PARAM");
            param.setProperty ("id", id, nullptr);
            param.setProperty ("value", value, nullptr);
            state.appendChild (param, nullptr);
        }
        return state;
    }

    EffectChain makeChain()
    {
        EffectChain::BlockList blocks;
        blocks.push_back (std::make_unique<DriveBlock>());
        blocks.push_back (std::make_unique<ModulationBlock>());
        return EffectChain (std::move (blocks));
    }
}

class StateMigrationTests final : public juce::UnitTest
{
public:
    StateMigrationTests() : juce::UnitTest ("StateMigration", "Chain") {}

    void runTest() override
    {
        beginTest ("Kayit aninda yer tutucu olan blok kapali gelir, eksik parametreler varsayilana doner");
        {
            auto chain = makeChain();
            TestHelpers::ParameterHost host (chain);

            // Oturumda drive ayarlari degistirilmis olsun: eski kayda sizmamali.
            host.set ("drive_gain", 9.0f);
            host.set ("drive_type", 2.0f);

            // Drive yer tutucuyken kaydedilmis state: sadece drive_enabled var.
            auto state = makeState ({ { "drive_enabled", 1.0f },
                                      { "mod_enabled", 1.0f }, { "mod_type", 0.0f }, { "mod_speed", 1.0f }, { "mod_depth", 30.0f } });

            StateMigration::prepareForLoad (state, host.state, chain);
            host.state.replaceState (state);

            expectEquals (host.get ("drive_enabled"), 0.0f, "yer tutucu drive kapali");
            expectEquals (host.get ("drive_gain"), 5.0f, "eksik parametre varsayilan");
            expectEquals (host.get ("drive_type"), 0.0f, "eksik parametre varsayilan");
            expectEquals (host.get ("mod_enabled"), 1.0f, "kayitli blok dokunulmaz");
            expectEquals (host.get ("mod_depth"), 30.0f);
        }

        beginTest ("Kayitta parametreleri olan blok oldugu gibi yuklenir; tek eksik parametre varsayilana");
        {
            auto chain = makeChain();
            TestHelpers::ParameterHost host (chain);
            host.set ("drive_tone", 2.0f);

            auto state = makeState ({ { "drive_enabled", 1.0f }, { "drive_type", 1.0f }, { "drive_gain", 7.0f }, { "drive_level", 4.0f },
                                      { "mod_enabled", 0.0f }, { "mod_type", 0.0f }, { "mod_speed", 0.0f }, { "mod_depth", 80.0f } });

            StateMigration::prepareForLoad (state, host.state, chain);
            host.state.replaceState (state);

            expectEquals (host.get ("drive_enabled"), 1.0f);
            expectEquals (host.get ("drive_gain"), 7.0f);
            expectEquals (host.get ("drive_tone"), 5.0f, "kayitta yok -> varsayilan (oturumdaki 2 degil)");
            expectEquals (host.get ("mod_enabled"), 0.0f, "kayitta kapali -> kapali");
        }

        beginTest ("Kayit aninda hic olmayan blok kapali gelir");
        {
            auto chain = makeChain();
            TestHelpers::ParameterHost host (chain);

            auto state = makeState ({ { "drive_enabled", 1.0f }, { "drive_type", 0.0f }, { "drive_gain", 3.0f },
                                      { "drive_tone", 5.0f }, { "drive_level", 5.0f } });

            StateMigration::prepareForLoad (state, host.state, chain);
            host.state.replaceState (state);

            expectEquals (host.get ("mod_enabled"), 0.0f);
            expectEquals (host.get ("drive_enabled"), 1.0f);
        }
    }
};

static StateMigrationTests stateMigrationTests;
