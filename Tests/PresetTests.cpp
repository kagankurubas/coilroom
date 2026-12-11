// ChainState, FactoryPresets ve PresetManager testleri.

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "preset/ChainState.h"
#include "preset/FactoryPresets.h"
#include "preset/PresetFormat.h"
#include "preset/PresetManager.h"
#include "preset/ProgramChange.h"

namespace
{
    // Zincir + APVTS + gecici klasorde PresetManager.
    struct Fixture
    {
        Fixture()
            : chain (TestHelpers::makeDefaultBlocks()),
              host (chain),
              directory (juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("CoilroomPresetTests_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()))),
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
            expect (f.directory.getChildFile ("Test A.coilpreset").existsAsFile());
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
            expect (! f.directory.getChildFile ("Global.coilpreset").loadFileAsString().contains ("inputGain"));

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
            f.directory.getChildFile ("Eski.coilpreset").replaceWithText (R"(<?xml version="1.0"?>
<CoilroomPreset formatVersion="1">
  <PARAMETERS chainOrder="gate,amp,cab,mod,delay,reverb">
    <PARAM id="drive_enabled" value="1.0"/>
    <PARAM id="eq_enabled" value="1.0"/>
    <PARAM id="amp_enabled" value="1.0"/>
    <PARAM id="amp_model" value="2.0"/>
    <PARAM id="amp_gain" value="7.0"/>
  </PARAMETERS>
</CoilroomPreset>)");

            if (const auto* preset = f.find ("Eski"))
                expect (f.manager.load (*preset).wasOk());

            expectEquals (f.host.get ("eq_enabled"), 0.0f, "kayitta olmayan blok kapali");
            expectEquals (f.host.get ("drive_enabled"), 0.0f, "yer tutucuyken kaydedilmis blok kapali");
            expectEquals (f.host.get ("drive_gain"), 5.0f, "eksik parametre varsayilan");
            expectEquals (f.host.get ("amp_model"), 2.0f);
            expectEquals (f.host.get ("amp_bass"), 5.0f, "eksik amp parametresi varsayilan");

            // Kayitta olmayan bloklar varsayilan siradaki yerlerine oturur.
            expectEquals (f.chain.getRequestedOrder().toString (f.chain.getBlockIds()),
                          juce::String ("gate,fuzz,drive,amp,cab,eq,mod,delay,reverb"));
        }

        beginTest ("Bozuk / yabanci dosya yuklenmez, ayarlar degismez");
        {
            Fixture f;
            f.host.set ("amp_gain", 7.5f);
            f.directory.createDirectory();
            f.directory.getChildFile ("Bozuk.coilpreset").replaceWithText ("<CoilroomPreset><PARAM");
            f.directory.getChildFile ("Yabanci.coilpreset").replaceWithText ("<CoilroomPreset><OTHER/></CoilroomPreset>");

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

class PresetNavigationTests final : public juce::UnitTest
{
public:
    PresetNavigationTests() : juce::UnitTest ("Preset gezinme", "Preset") {}

    void runTest() override
    {
        const auto numFactory = (int) FactoryPresets::getAll().size();

        beginTest ("< >: gecerli preset yokken ileri = ilk, geri = son; uclarda basa/sona doner");
        {
            Fixture f;
            expect (f.manager.saveUserPreset ("Kullanici 1").wasOk()); // gecerli = listenin sonu
            const auto presets = f.manager.getPresets();
            const auto count = (int) presets.size();
            expectEquals (count, numFactory + 1);

            expect (f.manager.loadAdjacent (+1).wasOk());
            expectEquals (f.manager.getCurrentPresetName(), presets[0].name, "son -> ilk (basa doner)");

            expect (f.manager.loadAdjacent (-1).wasOk());
            expectEquals (f.manager.getCurrentPresetName(), juce::String ("Kullanici 1"), "ilk -> son (sona doner)");

            expect (f.manager.loadAdjacent (-1).wasOk());
            expectEquals (f.manager.getCurrentPresetName(), presets[(size_t) count - 2].name);

            // Hic gecerli preset yokken
            Fixture empty;
            expect (empty.manager.loadAdjacent (+1).wasOk());
            expectEquals (empty.manager.getCurrentPresetName(), presets[0].name, "yokken ileri = ilk");
            Fixture empty2;
            expect (empty2.manager.loadAdjacent (-1).wasOk());
            expectEquals (empty2.manager.getCurrentPresetName(), presets[(size_t) numFactory - 1].name, "yokken geri = son");
        }

        beginTest ("loadByIndex: listedeki sira; aralik disi hata verir, ayarlar degismez");
        {
            Fixture f;
            expect (f.manager.loadByIndex (2).wasOk());
            expectEquals (f.manager.getCurrentPresetName(), FactoryPresets::getAll()[2].name);

            f.host.set ("amp_gain", 7.5f);
            expect (f.manager.loadByIndex (numFactory + 5).failed());
            expect (f.manager.loadByIndex (-1).failed());
            expectEquals (f.host.get ("amp_gain"), 7.5f);
            expectEquals (f.manager.getCurrentPresetName(), FactoryPresets::getAll()[2].name);
        }

        beginTest ("Ayni ad factory ve kullanicida varsa gecerli preset kullanicininki");
        {
            Fixture f;
            const auto factoryName = FactoryPresets::getAll()[0].name;
            expect (f.manager.saveUserPreset (factoryName).wasOk());
            const auto presets = f.manager.getPresets();
            const auto index = f.manager.indexOfCurrent (presets);
            expect (juce::isPositiveAndBelow (index, (int) presets.size()) && ! presets[(size_t) index].isFactory);
        }

        beginTest ("Degisti (*): knob, enable, sira degisince evet; eski degere donunce hayir; kayit/yukleme sifirlar");
        {
            Fixture f;
            expect (! f.manager.isModified(), "preset yokken hayir");
            f.host.set ("amp_gain", 9.0f);
            expect (! f.manager.isModified(), "preset yokken degisiklik de hayir");

            expect (f.manager.loadByIndex (0).wasOk());
            expect (! f.manager.isModified(), "yuklenince hayir");

            const auto gain = f.host.get ("amp_gain");
            f.host.set ("amp_gain", gain + 1.0f);
            expect (f.manager.isModified(), "knob");
            f.host.set ("amp_gain", gain);
            expect (! f.manager.isModified(), "knob eski degerine dondu");

            f.host.set ("reverb_enabled", 1.0f - f.host.get ("reverb_enabled"));
            expect (f.manager.isModified(), "enable");
            expect (f.manager.loadByIndex (0).wasOk());
            expect (! f.manager.isModified(), "yeniden yukleme sifirlar");

            f.chain.requestOrder (ChainOrder::identity (f.chain.getNumBlocks()).withMove (0, 7));
            expect (f.manager.isModified(), "zincir sirasi");

            f.host.set ("inputGain", 5.0f);
            expect (f.manager.saveUserPreset ("Benim").wasOk());
            expect (! f.manager.isModified(), "kayit sifirlar");
            f.host.set ("inputGain", -5.0f);
            expect (! f.manager.isModified(), "global ayar preset'i degistirmez");

            f.host.set ("delay_mix", 77.0f);
            expect (f.manager.isModified());
            f.manager.deleteUserPreset (*f.find ("Benim"));
            expect (! f.manager.isModified(), "gecerli preset silinince hayir");
        }

        beginTest ("Proje yuklenince: kayitta 'degisti' ise yeniden yukleme/kayda kadar degisti kalir");
        {
            Fixture f;
            f.manager.restoreSession ("Clean - Sparkle", true);
            expect (f.manager.isModified());
            f.manager.restoreSession ("Clean - Sparkle", false);
            expect (! f.manager.isModified());
            f.manager.restoreSession ("Clean - Sparkle", true);
            expect (f.manager.loadByIndex (0).wasOk());
            expect (! f.manager.isModified());
            f.manager.restoreSession ({}, true);
            expect (! f.manager.isModified(), "preset adi yoksa hayir");
        }

        beginTest ("MIDI: block'taki son Program Change bulunur (tum kanallar), yoksa -1");
        {
            juce::MidiBuffer midi;
            expectEquals (ProgramChange::findLast (midi), -1);

            midi.addEvent (juce::MidiMessage::noteOn (1, 40, 0.8f), 0);
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 7, 100), 1);
            expectEquals (ProgramChange::findLast (midi), -1, "nota ve CC program degil");

            midi.addEvent (juce::MidiMessage::programChange (1, 5), 2);
            midi.addEvent (juce::MidiMessage::programChange (10, 9), 30);
            midi.addEvent (juce::MidiMessage::noteOff (1, 40), 40);
            expectEquals (ProgramChange::findLast (midi), 9);

            juce::MidiBuffer highest;
            highest.addEvent (juce::MidiMessage::programChange (16, 127), 0);
            expectEquals (ProgramChange::findLast (highest), 127);
        }

        beginTest ("Bekleyen program: son istek kazanir, alininca temizlenir, -1 yok sayilir");
        {
            ProgramChange::Pending pending;
            expectEquals (pending.take(), -1);
            pending.push (3);
            pending.push (-1);
            pending.push (7);
            expectEquals (pending.take(), 7);
            expectEquals (pending.take(), -1);
        }
    }
};

//==============================================================================
// Isim degisikligi (MultiFX -> Coilroom): eski dosyalar calismaya devam eder.
class LegacyPresetTests final : public juce::UnitTest
{
public:
    LegacyPresetTests() : juce::UnitTest ("Eski MultiFX preset'leri", "Preset") {}

    void runTest() override
    {
        const juce::String legacyXml = R"(<?xml version="1.0"?>
<MultiFXPreset formatVersion="1">
  <PARAMETERS chainOrder="gate,drive,amp,cab,eq,mod,delay,reverb">
    <PARAM id="amp_enabled" value="1.0"/>
    <PARAM id="amp_gain" value="7.5"/>
  </PARAMETERS>
</MultiFXPreset>)";

        beginTest ("Eski .mfxpreset dosyasi listede gorunur, yuklenir ve dogrulanir");
        {
            Fixture f;
            f.directory.createDirectory();
            const auto legacy = f.directory.getChildFile ("Eski Ton.mfxpreset");
            expect (legacy.replaceWithText (legacyXml));

            const auto* preset = f.find ("Eski Ton");
            expect (preset != nullptr, "eski uzantili dosya listede");
            if (preset != nullptr)
                expect (f.manager.load (*preset).wasOk());
            expectEquals (f.host.get ("amp_gain"), 7.5f);
            expect (! f.manager.check (legacy).hasErrors(), "eski kok etiketi gecerli");
            expect (f.manager.userPresetExists ("Eski Ton"));
        }

        beginTest ("AI cevabindaki eski <MultiFXPreset> bulunur");
        {
            expect (PresetFormat::extractFromText ("Here you go:\n```xml\n" + legacyXml + "\n```").startsWith ("<?xml"));
        }

        beginTest ("Ayni adla kaydetmek eski kopyayi kaldirir: listede tek kez gorunur");
        {
            Fixture f;
            f.directory.createDirectory();
            expect (f.directory.getChildFile ("Lead.mfxpreset").replaceWithText (legacyXml));
            expect (f.manager.saveUserPreset ("Lead").wasOk());

            expect (f.directory.getChildFile ("Lead.coilpreset").existsAsFile());
            expect (! f.directory.getChildFile ("Lead.mfxpreset").existsAsFile());

            int count = 0;
            for (const auto& preset : f.manager.getPresets())
                count += (! preset.isFactory && preset.name == "Lead") ? 1 : 0;
            expectEquals (count, 1);
        }

        beginTest ("Eski klasor bir kez yeni klasore kopyalanir, eski klasore dokunulmaz");
        {
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                  .getChildFile ("CoilroomMigrationTests_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
            const auto legacyDirectory = root.getChildFile ("MultiFX").getChildFile ("Presets");
            const auto directory = root.getChildFile ("Coilroom").getChildFile ("Presets");

            expect (legacyDirectory.createDirectory().wasOk());
            expect (legacyDirectory.getChildFile ("Blues.mfxpreset").replaceWithText (legacyXml));
            expect (legacyDirectory.getChildFile ("Clean.mfxpreset").replaceWithText (legacyXml));

            expectEquals (PresetManager::migrateLegacyUserDirectory (legacyDirectory, directory), 2);
            expect (directory.getChildFile ("Blues.coilpreset").existsAsFile());
            expect (directory.getChildFile ("Clean.coilpreset").existsAsFile());
            expect (legacyDirectory.getChildFile ("Blues.mfxpreset").existsAsFile(), "eski dosya yerinde");

            // Ikinci calisma bir sey yapmaz (kullanici yeni klasorde silmis olabilir).
            directory.getChildFile ("Blues.coilpreset").deleteFile();
            expectEquals (PresetManager::migrateLegacyUserDirectory (legacyDirectory, directory), 0);
            expect (! directory.getChildFile ("Blues.coilpreset").existsAsFile());

            // Eski klasor yoksa yeni klasor olusturulmaz.
            const auto nowhere = root.getChildFile ("Yok");
            expectEquals (PresetManager::migrateLegacyUserDirectory (nowhere, root.getChildFile ("Bos")), 0);
            expect (! root.getChildFile ("Bos").exists());

            root.deleteRecursively();
        }
    }
};

static PresetTests presetTests;
static FactoryPresetTests factoryPresetTests;
static PresetNavigationTests presetNavigationTests;
static LegacyPresetTests legacyPresetTests;
