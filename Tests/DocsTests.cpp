// Documentation and repository content that must stay in step with the code:
// - docs/PRESET_PROMPT.md: the generated parameter reference is current and the
//   example preset in it is valid.
// - presets/*.coilpreset (community presets): every file passes the validator
//   with no issues and loads.
//
// After changing parameters, refresh the reference:
//   PowerShell: $env:COILROOM_UPDATE_DOCS = 1; .\build\vs2026\CoilroomTests_artefacts\Release\CoilroomTests.exe Docs

#include <juce_core/juce_core.h>

#include "TestHelpers.h"
#include "preset/PresetManager.h"
#include "preset/PresetReference.h"
#include "preset/PresetValidator.h"

#ifndef COILROOM_SOURCE_DIR
 #error "COILROOM_SOURCE_DIR must point to the repository root (set in CMakeLists.txt)"
#endif

namespace
{
    juce::File repositoryFile (const juce::String& relativePath)
    {
        return juce::File (COILROOM_SOURCE_DIR).getChildFile (relativePath);
    }

    // Git may check text out with CRLF on Windows; compare and write with LF.
    juce::String withUnixLineEndings (const juce::String& text)
    {
        return text.replace ("\r\n", "\n");
    }

    // The first ```xml ... ``` block of a markdown document.
    juce::String firstXmlBlock (const juce::String& markdown)
    {
        const auto start = markdown.indexOf ("```xml");
        if (start < 0)
            return {};

        const auto bodyStart = markdown.indexOf (start, "\n") + 1;
        const auto end = markdown.indexOf (bodyStart, "```");
        return end > bodyStart ? markdown.substring (bodyStart, end) : juce::String();
    }
}

class DocsTests final : public juce::UnitTest
{
public:
    DocsTests() : juce::UnitTest ("Docs and community presets", "Docs") {}

    void runTest() override
    {
        EffectChain chain (TestHelpers::makeDefaultBlocks());
        TestHelpers::ParameterHost host (chain);

        const auto promptFile = repositoryFile ("docs/PRESET_PROMPT.md");
        const auto document = withUnixLineEndings (promptFile.loadFileAsString());

        beginTest ("docs/PRESET_PROMPT.md parameter reference matches the code");
        {
            expect (promptFile.existsAsFile(), promptFile.getFullPathName());

            const auto updated = PresetReference::replaceGeneratedSection (document, PresetReference::markdown (host.state, chain));
            expect (updated.isNotEmpty(), "generated-section markers are missing in docs/PRESET_PROMPT.md");

            if (juce::SystemStats::getEnvironmentVariable ("COILROOM_UPDATE_DOCS", {}) == "1")
            {
                if (updated != document)
                {
                    expect (promptFile.replaceWithText (updated, false, false, "\n"));
                    logMessage ("Updated " + promptFile.getFullPathName());
                }
            }
            else
            {
                expect (updated == document,
                        "docs/PRESET_PROMPT.md is out of date. Regenerate it: set COILROOM_UPDATE_DOCS=1 and run "
                        "CoilroomTests Docs, then commit the file.");
            }
        }

        beginTest ("The example preset in docs/PRESET_PROMPT.md is valid");
        {
            const auto example = firstXmlBlock (document);
            expect (example.isNotEmpty(), "no ```xml block found");

            const auto report = PresetValidator::checkText (example, host.state, chain);
            expect (report.issues.empty(), report.toText());
        }

        beginTest ("Every community preset (presets/*.coilpreset) is valid and loads");
        {
            const auto folder = repositoryFile ("presets");
            const auto files = folder.findChildFiles (juce::File::findFiles, true, "*" + PresetManager::fileExtension);
            expect (! files.isEmpty(), "no presets found in " + folder.getFullPathName());

            const auto scratch = juce::File::getSpecialLocation (juce::File::tempDirectory)
                                     .getChildFile ("CoilroomDocsTests_" + juce::String::toHexString (juce::Random::getSystemRandom().nextInt64()));
            PresetManager manager (host.state, chain, [&chain] (const ChainOrder& order) { chain.requestOrder (order); }, scratch);
            manager.setUseRecycleBin (false);

            for (const auto& file : files)
            {
                const auto report = PresetValidator::checkFile (file, host.state, chain);
                expect (report.issues.empty(), file.getFileName() + ":\n" + report.toText());

                const auto loaded = manager.importPreset (file);
                expect (loaded.wasOk(), file.getFileName() + ": " + loaded.getErrorMessage());
            }

            scratch.deleteRecursively();
        }
    }
};

static DocsTests docsTests;
