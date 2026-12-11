// PresetValidator (checks before import) and PresetManager import/export.

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "preset/FactoryPresets.h"
#include "preset/PresetFormat.h"
#include "preset/PresetManager.h"
#include "preset/PresetValidator.h"

namespace
{
    struct ValidatorFixture
    {
        ValidatorFixture()
            : chain (TestHelpers::makeDefaultBlocks()),
              host (chain),
              directory (juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getChildFile ("CoilroomValidatorTests_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()))),
              manager (host.state, chain, [this] (const ChainOrder& order) { chain.requestOrder (order); }, directory)
        {
            manager.setUseRecycleBin (false);
        }

        ~ValidatorFixture() { directory.deleteRecursively(); }

        PresetValidator::Report check (const juce::String& params, const juce::String& order = "gate,drive,amp,cab,eq,mod,delay,reverb")
        {
            const auto text = "<CoilroomPreset formatVersion=\"1\"><PARAMETERS chainOrder=\"" + order + "\">"
                              + params + "</PARAMETERS></CoilroomPreset>";
            return PresetValidator::checkText (text, host.state, chain);
        }

        static juce::String param (const juce::String& id, const juce::String& value)
        {
            return "<PARAM id=\"" + id + "\" value=\"" + value + "\"/>";
        }

        EffectChain chain;
        TestHelpers::ParameterHost host;
        juce::File directory;
        PresetManager manager;
    };

    bool mentions (const PresetValidator::Report& report, bool isError, const juce::String& text)
    {
        for (const auto& issue : report.issues)
            if (issue.isError == isError && issue.message.contains (text))
                return true;
        return false;
    }
}

class PresetValidatorTests final : public juce::UnitTest
{
public:
    PresetValidatorTests() : juce::UnitTest ("PresetValidator", "Preset") {}

    void runTest() override
    {
        beginTest ("Every factory preset and a saved user preset pass with no issues");
        {
            ValidatorFixture f;
            for (const auto& definition : FactoryPresets::getAll())
            {
                juce::ValueTree root ("CoilroomPreset");
                root.setProperty ("formatVersion", 1, nullptr);
                root.appendChild (FactoryPresets::build (definition, f.host.state, f.chain), nullptr);

                const auto report = PresetValidator::checkText (root.toXmlString(), f.host.state, f.chain);
                expect (report.issues.empty(), definition.name + ": " + report.toText());
            }

            f.host.set ("amp_gain", 7.0f);
            expect (f.manager.saveUserPreset ("Mine").wasOk());
            const auto report = PresetValidator::checkFile (f.directory.getChildFile ("Mine.coilpreset"), f.host.state, f.chain);
            expect (report.issues.empty(), report.toText());
        }

        beginTest ("A minimal hand-written preset is valid");
        {
            ValidatorFixture f;
            const auto report = f.check (ValidatorFixture::param ("amp_enabled", "1") + ValidatorFixture::param ("amp_gain", "6.5"));
            expect (report.issues.empty(), report.toText());
        }

        beginTest ("Unknown ids: the message lists the block's real parameters, or the block ids");
        {
            ValidatorFixture f;
            auto report = f.check (ValidatorFixture::param ("amp_presence", "5"));
            expect (report.hasErrors());
            expect (mentions (report, true, "amp_presence is not a parameter"));
            expect (mentions (report, true, "amp_treble"), report.toText());

            report = f.check (ValidatorFixture::param ("wah_depth", "5"));
            expect (mentions (report, true, "starts with a block id: gate, fuzz, drive, amp"), report.toText());
        }

        beginTest ("Values: range, whole-number choices, 0/1 switches, numbers only, no duplicates");
        {
            ValidatorFixture f;
            const auto p = &ValidatorFixture::param;

            expect (mentions (f.check (p ("amp_gain", "11")), true, "allowed 0 to 10"));
            expect (mentions (f.check (p ("delay_time", "5")), true, "allowed 20 to 2000 ms"));
            expect (mentions (f.check (p ("amp_model", "1.5")), true, "0 = Clean, 1 = Blues"));
            expect (mentions (f.check (p ("amp_model", "9")), true, "must be a whole number"));
            expect (mentions (f.check (p ("delay_pingpong", "2")), true, "must be 0 (off) or 1 (on)"));
            expect (mentions (f.check (p ("amp_gain", "loud")), true, "is not a number"));
            expect (mentions (f.check (p ("amp_gain", "6 dB")), true, "is not a number"));
            expect (mentions (f.check (p ("amp_gain", "5") + p ("amp_gain", "6")), true, "listed more than once"));

            expect (f.check (p ("amp_gain", "10") + p ("delay_time", "20") + p ("amp_model", "3")).issues.empty());
        }

        beginTest ("A block switched on without any of its parameters is an error (it would load off)");
        {
            ValidatorFixture f;
            const auto p = &ValidatorFixture::param;

            const auto report = f.check (p ("cab_enabled", "1"));
            expect (mentions (report, true, "cab_enabled = 1 but no other Cab parameter"), report.toText());
            expect (mentions (report, true, "cab_lowcut"));
            expect (! mentions (report, true, "cab_enabled,"), "the list names only the block's own parameters");

            expect (f.check (p ("cab_enabled", "1") + p ("cab_level", "0")).issues.empty());
            expect (f.check (p ("cab_enabled", "0")).issues.empty(), "switched off: nothing else needed");
        }

        beginTest ("Warnings: global settings, unknown elements, partial chain order, newer format");
        {
            ValidatorFixture f;
            const auto p = &ValidatorFixture::param;

            auto report = f.check (p ("inputGain", "3") + p ("amp_gain", "5"));
            expect (! report.hasErrors());
            expect (mentions (report, false, "inputGain is a global setting"));

            report = f.check ("<KNOB id=\"x\"/>" + p ("amp_gain", "5"));
            expect (! report.hasErrors() && mentions (report, false, "<KNOB> is not part of the format"));

            report = f.check (p ("amp_gain", "5") + p ("drive_enabled", "1") + p ("drive_gain", "5")
                              + p ("eq_enabled", "0"), "amp,cab");
            expect (! report.hasErrors() && mentions (report, false, "does not list drive;"), report.toText());
            expect (f.check (p ("amp_gain", "5"), "amp,cab").issues.empty(), "unlisted blocks that are off: no warning");

            report = PresetValidator::checkText ("<CoilroomPreset formatVersion=\"7\"><PARAMETERS/></CoilroomPreset>", f.host.state, f.chain);
            expect (! report.hasErrors() && mentions (report, false, "formatVersion 7 is newer"));
        }

        beginTest ("Chain order errors: unknown and repeated blocks");
        {
            ValidatorFixture f;
            auto report = f.check (ValidatorFixture::param ("amp_gain", "5"), "gate,amp,wah,cab");
            expect (mentions (report, true, "\"wah\" is not a block"));

            report = f.check (ValidatorFixture::param ("amp_gain", "5"), "gate,amp,amp");
            expect (mentions (report, true, "\"amp\" is listed more than once"));
        }

        beginTest ("Structure errors: not XML, wrong root, missing PARAMETERS, missing file");
        {
            ValidatorFixture f;
            // Cut off mid-file (e.g. an AI answer that stopped early): always rejected.
            expect (PresetValidator::checkText ("<CoilroomPreset", f.host.state, f.chain).hasErrors());
            const auto truncated = PresetValidator::checkText ("<CoilroomPreset formatVersion=\"1\"><PARAMETERS>"
                                                               "<PARAM id=\"amp_gain\" value=\"5\"/>", f.host.state, f.chain);
            expect (truncated.hasErrors(), truncated.toText());
            expect (mentions (PresetValidator::checkText ("", f.host.state, f.chain), true, "Not valid XML"));
            expect (mentions (PresetValidator::checkText ("<Preset/>", f.host.state, f.chain), true, "root element must be <CoilroomPreset>"));
            expect (mentions (PresetValidator::checkText ("<CoilroomPreset formatVersion=\"1\"/>", f.host.state, f.chain), true, "<PARAMETERS> is missing"));
            expect (mentions (PresetValidator::checkFile (f.directory.getChildFile ("nope.coilpreset"), f.host.state, f.chain), true, "File not found"));
        }

        beginTest ("A block setting pointing to a file that does not exist is a warning");
        {
            ValidatorFixture f;
            const auto report = f.check (ValidatorFixture::param ("cab_level", "0")
                                         + "<BLOCKS><BLOCK id=\"cab\" irFile=\"C:\\nowhere\\cab.wav\"/></BLOCKS>");
            expect (! report.hasErrors());
            expect (mentions (report, false, "cab: file not found"), report.toText());
        }

        beginTest ("Report text: one line per issue, errors marked");
        {
            ValidatorFixture f;
            const auto report = f.check (ValidatorFixture::param ("amp_gain", "11") + ValidatorFixture::param ("inputGain", "0"));
            expectEquals (report.count (true), 1);
            expectEquals (report.count (false), 1);
            const auto lines = juce::StringArray::fromLines (report.toText());
            expectEquals (lines.size(), 2);
            expect (lines[0].startsWith ("ERROR: amp_gain"));
            expect (lines[1].startsWith ("WARNING: inputGain"));
        }

        beginTest ("Import: copies into the preset folder under the file's name and loads it");
        {
            ValidatorFixture f;
            const auto source = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                    .getChildFile ("Coilroom import test " + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()))
                                    .getChildFile ("Crunch - Garage.coilpreset");
            expect (source.getParentDirectory().createDirectory().wasOk());
            expect (source.replaceWithText ("<CoilroomPreset formatVersion=\"1\"><PARAMETERS chainOrder=\"gate,drive,amp,cab,eq,mod,delay,reverb\">"
                                            + ValidatorFixture::param ("amp_enabled", "1") + ValidatorFixture::param ("amp_model", "2")
                                            + ValidatorFixture::param ("amp_gain", "6.5") + "</PARAMETERS></CoilroomPreset>"));

            expect (f.manager.importDestinationFor (source) == f.directory.getChildFile ("Crunch - Garage.coilpreset"));
            const auto result = f.manager.importPreset (source);
            expect (result.wasOk(), result.getErrorMessage());
            expect (f.directory.getChildFile ("Crunch - Garage.coilpreset").existsAsFile());
            expectEquals (f.manager.getCurrentPresetName(), juce::String ("Crunch - Garage"));
            expectEquals (f.host.get ("amp_model"), 2.0f);
            expectWithinAbsoluteError (f.host.get ("amp_gain"), 6.5f, 1.0e-4f);
            expectEquals (f.host.get ("drive_enabled"), 0.0f, "blocks not in the file are off");
            expect (! f.manager.isModified());

            source.getParentDirectory().deleteRecursively();
        }

        beginTest ("Pasted AI answer: the preset XML is found inside prose and a code fence");
        {
            const juce::String preset = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<CoilroomPreset formatVersion=\"1\">"
                                        "<PARAMETERS/></CoilroomPreset>";
            const auto answer = "Here is your preset:\n\n```xml\n" + preset + "\n```\n\nName: Lead - Test. Use the neck pickup.";
            expectEquals (PresetFormat::extractFromText (answer), preset);

            expectEquals (PresetFormat::extractFromText ("x <CoilroomPreset><PARAMETERS/></CoilroomPreset> y"),
                          juce::String ("<CoilroomPreset><PARAMETERS/></CoilroomPreset>"), "no declaration");
            expect (PresetFormat::extractFromText ("Sorry, I cannot help with that.").isEmpty());
            expect (PresetFormat::extractFromText ("<CoilroomPreset formatVersion=\"1\"><PARAMETERS>").isEmpty(), "cut off");
        }

        beginTest ("Import from text: saved under the given name and loaded");
        {
            ValidatorFixture f;
            const auto xml = "<CoilroomPreset formatVersion=\"1\"><PARAMETERS>" + ValidatorFixture::param ("reverb_enabled", "1")
                             + ValidatorFixture::param ("reverb_decay", "6") + "</PARAMETERS></CoilroomPreset>";
            expect (f.manager.check (xml).issues.empty());

            const auto result = f.manager.importPresetText ("Ambient: Wash?", xml);
            expect (result.wasOk(), result.getErrorMessage());
            expectEquals (f.manager.getCurrentPresetName(), PresetManager::sanitiseName ("Ambient: Wash?"));
            expect (f.directory.getChildFile (PresetManager::sanitiseName ("Ambient: Wash?") + ".coilpreset").existsAsFile());
            expectWithinAbsoluteError (f.host.get ("reverb_decay"), 6.0f, 1.0e-4f);
            expect (f.manager.importPresetText ("  ", xml).failed(), "empty name");
        }

        beginTest ("Export: writes the current sound (any name), valid and reloadable; current preset unchanged");
        {
            ValidatorFixture f;
            f.host.set ("amp_gain", 8.0f);
            f.host.set ("delay_enabled", 1.0f);
            expect (f.manager.saveUserPreset ("Base").wasOk());
            f.host.set ("amp_gain", 3.0f);

            const auto exported = f.directory.getChildFile ("out").getChildFile ("Shared tone");
            expect (exported.getParentDirectory().createDirectory().wasOk());
            expect (f.manager.exportCurrent (exported).wasOk());

            const auto file = exported.withFileExtension (".coilpreset");
            expect (file.existsAsFile());
            const auto report = PresetValidator::checkFile (file, f.host.state, f.chain);
            expect (report.issues.empty(), report.toText());
            expectEquals (f.manager.getCurrentPresetName(), juce::String ("Base"));
            expect (f.manager.isModified(), "export does not change the reference");

            f.host.set ("amp_gain", 5.0f);
            expect (f.manager.importPreset (file).wasOk());
            expectWithinAbsoluteError (f.host.get ("amp_gain"), 3.0f, 1.0e-4f);
            expectEquals (f.host.get ("delay_enabled"), 1.0f);
        }
    }
};

static PresetValidatorTests presetValidatorTests;
