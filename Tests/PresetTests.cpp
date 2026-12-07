// ChainState, FactoryPresets ve PresetManager testleri.

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "blocks/AmpBlock.h"
#include "blocks/CabBlock.h"
#include "blocks/DelayBlock.h"
#include "blocks/DriveBlock.h"
#include "blocks/EqBlock.h"
#include "blocks/GateBlock.h"
#include "blocks/ModulationBlock.h"
#include "blocks/ReverbBlock.h"
#include "preset/ChainState.h"
#include "preset/FactoryPresets.h"
#include "preset/PresetManager.h"

namespace
{
    // Plugin'deki varsayilan zincir (PluginProcessor.cpp createDefaultBlocks ile ayni).
    EffectChain::BlockList makeDefaultBlocks()
    {
        EffectChain::BlockList blocks;
        blocks.push_back (std::make_unique<GateBlock>());
        blocks.push_back (std::make_unique<DriveBlock>());
        blocks.push_back (std::make_unique<AmpBlock>());
        blocks.push_back (std::make_unique<CabBlock>());
        blocks.push_back (std::make_unique<EqBlock>());
        blocks.push_back (std::make_unique<ModulationBlock>());
        blocks.push_back (std::make_unique<DelayBlock>());
        blocks.push_back (std::make_unique<ReverbBlock>());
        return blocks;
    }

    // Zincir + APVTS + gecici klasorde PresetManager.
    struct Fixture
    {
        Fixture()
            : chain (makeDefaultBlocks()),
              host (chain),
              directory (juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("MultiFXPresetTests_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()))),
              manager (host.state, chain, [this] (const ChainOrder& order) { chain.requestOrder (order); }, directory)
        {
            manager.setUseRecycleBin (false);
        }

        ~Fixture() { directory.deleteRecursively(); }

        const PresetManager::Preset* find (const juce::String& name, bool factory = false)
        {
            presets = manager.getPresets();
            for (const auto& preset : presets)
                if (preset.name == name && preset.isFactory == factory)
                    return &preset;
            return nullptr;
        }

        EffectChain chain;
        TestHelpers::ParameterHost host;
        juce::File directory;
        PresetManager manager;
        std::vector<PresetManager::Preset> presets;
    };
}

class PresetTests final : public juce::UnitTest
{
public:
    PresetTests() : juce::UnitTest ("Presetler", "Preset") {}

    void runTest() override
    {
        beginTest ("Kaydet -> degistir -> yukle: parametreler, enable'lar ve zincir sirasi geri gelir");
        {
            Fixture f;
            f.host.set ("amp_model", 3.0f);
            f.host.set ("amp_gain", 8.0f);
            f.host.set ("eq_enabled", 0.0f);
            f.host.set ("reverb_mix", 40.0f);
            const auto order = ChainOrder::identity (f.chain.getNumBlocks()).withMove (7, 0); // reverb en basa
            f.chain.requestOrder (order);

            expect (f.manager.saveUserPreset ("Test A").wasOk());
            expect (f.directory.getChildFile ("Test A.mfxpreset").existsAsFile());
            expectEquals (f.manager.getCurrentPresetName(), juce::String ("Test A"));

            f.host.set ("amp_model", 0.0f);
            f.host.set ("amp_gain", 2.0f);
            f.host.set ("eq_enabled", 1.0f);
            f.host.set ("reverb_mix", 10.0f);
            f.chain.requestOrder (ChainOrder::identity (f.chain.getNumBlocks()));

            const auto* preset = f.find ("Test A");
            expect (preset != nullptr);
            if (preset != nullptr)
                expect (f.manager.load (*preset).wasOk());

            expectEquals (f.host.get ("amp_model"), 3.0f);
            expectEquals (f.host.get ("amp_gain"), 8.0f);
            expectEquals (f.host.get ("eq_enabled"), 0.0f);
            expectEquals (f.host.get ("reverb_mix"), 40.0f);
            expect (f.chain.getRequestedOrder() == order, "zincir sirasi");
        }

        beginTest ("Global ayarlar (input gain) preset'e girmez ve preset yuklenince degismez");
        {
            Fixture f;
            f.host.set ("inputGain", 6.0f);
            expect (f.manager.saveUserPreset ("Global").wasOk());
            expect (! f.directory.getChildFile ("Global.mfxpreset").loadFileAsString().contains ("inputGain"));

            f.host.set ("inputGain", -3.0f);
            if (const auto* preset = f.find ("Global"))
                expect (f.manager.load (*preset).wasOk());

            expectEquals (f.host.get ("inputGain"), -3.0f);
        }

        beginTest ("Host state'i (Scope::everything) global ayarlari da tasir");
        {
            Fixture f;
            f.host.set ("inputGain", 4.0f);
            f.host.set ("delay_time", 600.0f);
            const auto state = ChainState::capture (f.host.state, f.chain, ChainState::Scope::everything);

            f.host.set ("inputGain", 0.0f);
            f.host.set ("delay_time", 400.0f);
            expect (ChainState::restore (state, f.host.state, f.chain, ChainState::Scope::everything).has_value());

            expectEquals (f.host.get ("inputGain"), 4.0f);
            expectEquals (f.host.get ("delay_time"), 600.0f);
        }

        beginTest ("Eski preset (StateMigration): kayitta olmayan blok kapali, eksik parametre varsayilan");
        {
            Fixture f;
            f.host.set ("drive_gain", 9.0f); // oturumdaki deger eski preset'e sizmamali

            // EQ ve Drive'in hic parametresi yok; amp'in bir parametresi eksik.
            f.directory.createDirectory();
            f.directory.getChildFile ("Eski.mfxpreset").replaceWithText (R"(<?xml version="1.0"?>
<MultiFXPreset formatVersion="1">
  <PARAMETERS chainOrder="gate,amp,cab,mod,delay,reverb">
    <PARAM id="drive_enabled" value="1.0"/>
    <PARAM id="eq_enabled" value="1.0"/>
    <PARAM id="amp_enabled" value="1.0"/>
    <PARAM id="amp_model" value="2.0"/>
    <PARAM id="amp_gain" value="7.0"/>
  </PARAMETERS>
</MultiFXPreset>)");

            if (const auto* preset = f.find ("Eski"))
                expect (f.manager.load (*preset).wasOk());

            expectEquals (f.host.get ("eq_enabled"), 0.0f, "kayitta olmayan blok kapali");
            expectEquals (f.host.get ("drive_enabled"), 0.0f, "yer tutucuyken kaydedilmis blok kapali");
            expectEquals (f.host.get ("drive_gain"), 5.0f, "eksik parametre varsayilan");
            expectEquals (f.host.get ("amp_model"), 2.0f);
            expectEquals (f.host.get ("amp_bass"), 5.0f, "eksik amp parametresi varsayilan");

            // Kayitta olmayan bloklar varsayilan siradaki yerlerine oturur.
            expectEquals (f.chain.getRequestedOrder().toString (f.chain.getBlockIds()),
                          juce::String ("gate,drive,amp,cab,eq,mod,delay,reverb"));
        }

        beginTest ("Bozuk / yabanci dosya yuklenmez, ayarlar degismez");
        {
            Fixture f;
            f.host.set ("amp_gain", 7.5f);
            f.directory.createDirectory();
            f.directory.getChildFile ("Bozuk.mfxpreset").replaceWithText ("<MultiFXPreset><PARAM");
            f.directory.getChildFile ("Yabanci.mfxpreset").replaceWithText ("<MultiFXPreset><OTHER/></MultiFXPreset>");

            for (auto fileName : { "Bozuk", "Yabanci" })
                if (const auto* preset = f.find (fileName))
                    expect (f.manager.load (*preset).failed(), fileName);

            expectEquals (f.host.get ("amp_gain"), 7.5f);
        }

        beginTest ("Liste: once factory, sonra kullanici (alfabetik); ad dosya adina uygun; silme");
        {
            Fixture f;
            expect (f.manager.saveUserPreset ("b").wasOk());
            expect (f.manager.saveUserPreset ("A/2:x").wasOk());
            expect (f.manager.saveUserPreset ("   ").failed(), "bos ad");

            const auto presets = f.manager.getPresets();
            const auto numFactory = (int) FactoryPresets::getAll().size();
            expectEquals ((int) presets.size(), numFactory + 2);
            expect (presets.front().isFactory && ! presets.back().isFactory);
            expectEquals (presets[(size_t) numFactory].name, PresetManager::sanitiseName ("A/2:x"));
            expectEquals (presets.back().name, juce::String ("b"));
            expect (f.manager.userPresetExists ("b"));

            expect (f.manager.deleteUserPreset (presets.front()).failed(), "factory silinemez");
            expect (f.manager.deleteUserPreset (presets.back()).wasOk());
            expect (! f.manager.userPresetExists ("b"));
            expectEquals ((int) f.manager.getPresets().size(), numFactory + 1);
        }
    }
};

class FactoryPresetTests final : public juce::UnitTest
{
public:
    FactoryPresetTests() : juce::UnitTest ("Factory presetler", "Preset") {}

    void runTest() override
    {
        beginTest ("Her amp modeli icin en az bir preset; adlar tekil; tum ID'ler ve degerler gecerli");
        {
            Fixture f;
            const auto numModels = (int) createAmpModels().size();
            std::vector<int> perModel ((size_t) numModels, 0);
            juce::StringArray names;

            for (const auto& definition : FactoryPresets::getAll())
            {
                expect (! names.contains (definition.name), "tekil ad: " + definition.name);
                names.add (definition.name);

                for (const auto& block : definition.enabledBlocks)
                    expect (f.chain.getBlockIds().contains (block), definition.name + ": blok " + block);

                for (const auto& [id, value] : definition.values)
                {
                    auto* parameter = f.host.state.getParameter (id);
                    expect (parameter != nullptr, definition.name + ": parametre " + id);
                    if (parameter != nullptr)
                        expectWithinAbsoluteError (parameter->convertFrom0to1 (parameter->convertTo0to1 (value)), value,
                                                   0.01f, definition.name + ": aralik disi " + id);

                    if (id == "amp_model")
                        ++perModel[(size_t) juce::jlimit (0, numModels - 1, juce::roundToInt (value))];
                }
            }

            for (int model = 0; model < numModels; ++model)
                expectGreaterThan (perModel[(size_t) model], 0, "amp modeli " + juce::String (model));
        }

        beginTest ("Factory preset yuklenince: tanimdaki degerler, sadece listelenen bloklar acik, varsayilan sira");
        {
            Fixture f;
            for (const auto& preset : f.manager.getPresets())
            {
                if (! preset.isFactory)
                    continue;

                f.host.set ("amp_bass", 9.0f); // tanimda yoksa varsayilana donmeli
                f.chain.requestOrder (ChainOrder::identity (f.chain.getNumBlocks()).withMove (0, 7));
                expect (f.manager.load (preset).wasOk(), preset.name);

                const auto& definition = FactoryPresets::getAll()[(size_t) preset.factoryIndex];
                for (const auto& [id, value] : definition.values)
                    expectWithinAbsoluteError (f.host.get (id), value, 0.01f, preset.name + ": " + id);

                for (const auto& block : f.chain.getBlockIds())
                    expectEquals (f.host.get (block + "_enabled"), definition.enabledBlocks.contains (block) ? 1.0f : 0.0f,
                                  preset.name + ": " + block + " enable");

                bool setsBass = false;
                for (const auto& [id, value] : definition.values)
                    setsBass = setsBass || id == "amp_bass";
                if (! setsBass)
                    expectEquals (f.host.get ("amp_bass"), 5.0f, preset.name + ": tanimsiz parametre varsayilan");

                expect (f.chain.getRequestedOrder() == ChainOrder::identity (f.chain.getNumBlocks()), preset.name + ": sira");
                expectEquals (f.manager.getCurrentPresetName(), preset.name);
            }
        }
    }
};

static PresetTests presetTests;
static FactoryPresetTests factoryPresetTests;
