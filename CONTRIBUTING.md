# Contributing to Coilroom

Thanks for helping! Contributions of every size are welcome: presets, bug reports, new effects,
amp models, documentation, translations.

- **Presets** need no programming: see [presets/README.md](presets/README.md).
- **Bugs and ideas:** open an issue (templates included). For audio bugs, say your sample rate,
  buffer size, host (Standalone or which DAW) and audio interface.
- **Code:** read this page and [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md), then open a pull
  request. For larger changes (a new block, UI rework) open an issue first so we can agree on the
  approach.

## Getting started

Requirements (Windows):

- Visual Studio 2026 or 2022 with the "Desktop development with C++" workload
- CMake 3.22 or newer, Git

```powershell
git clone --recurse-submodules https://github.com/kagankurubas/coilroom.git
cd coilroom
cmake --preset vs2026            # or vs2022
cmake --build --preset debug     # or release
.\build\vs2026\CoilroomTests_artefacts\Debug\CoilroomTests.exe          # all tests
.\build\vs2026\CoilroomTests_artefacts\Debug\CoilroomTests.exe Preset   # one category
```

Outputs: `build/vs2026/Coilroom_artefacts/<Config>/Standalone/Coilroom.exe` and `.../VST3/Coilroom.vst3`.
To make your DAW see the build, run `scripts/link-vst3.ps1` once from an administrator
PowerShell (it symlinks the build into `C:\Program Files\Common Files\VST3`).

### Installer and releases

`installer/Coilroom.iss` (Inno Setup 6) builds `Coilroom-Setup-<version>.exe`. Locally, after a
Release build:

```powershell
iscc /DAppVersion=0.1.0 /DBuildDir=..\build\vs2026\Coilroom_artefacts\Release installer\Coilroom.iss
```

To publish a version: set `project(Coilroom VERSION x.y.z)` in `CMakeLists.txt`, commit, then push
a tag `vx.y.z`. CI checks that the two match, builds the installer and a VST3 zip and creates the
GitHub Release. Installing over a dev symlink (from `link-vst3.ps1`) replaces the link with a copy.

macOS and Linux are not set up yet. JUCE supports them, so a pull request that adds and tests
them is very welcome.

## Ground rules

1. **The audio thread is sacred.** In `process()` / `processBlock()`: no allocation, no locks, no
   files or logging. Allocate in `prepare()`. Smooth parameter changes. See
   [Threads and real-time rules](docs/ARCHITECTURE.md#threads-and-real-time-rules).
2. **Never break saved projects and presets.** Do not rename or reorder parameter ids, block ids
   or choice lists; append new choices and factory presets at the end. See
   [Parameters and compatibility](docs/ARCHITECTURE.md#parameters-and-compatibility).
3. **Measure, then claim.** DSP changes come with a test that measures the behaviour (level,
   frequency response, timing, aliasing), not only "does not crash". The existing tests show how.
4. **No new compiler warnings.** CI builds with JUCE's recommended warning flags.
5. **Keep the docs true.** If you change parameters, regenerate the preset reference (below).

## Recipes

### Adding a block

1. Create `Source/blocks/MyBlock.h/.cpp` deriving from `EffectBlock`. Pick a short, permanent id
   (`"comp"`) and a display name.
2. In `addParameters`, create parameters with `makeParameterId("suffix")`; give them units
   (`withLabel`) and sensible ranges. In `attachParameters`, keep the raw-value pointers.
3. Implement `prepare`, `reset` and `process` (real-time rules!). Return a one or two sentence
   `getDescription()`: it ends up in the docs and in the AI prompt.
4. Put the DSP in its own folder (`Source/comp/`) when it is more than a few lines, so tests can
   use it without parameters.
5. Add the block to `createDefaultBlocks()` in `PluginProcessor.cpp` **and** to
   `TestHelpers::makeDefaultBlocks()`. Old projects and presets load with it switched off
   (`StateMigration`).
6. Add the `.cpp` files to `COILROOM_CORE_SOURCES` in `CMakeLists.txt`, and a `Tests/MyBlockTests.cpp`.
7. Give the pedal its look in `Source/ui/Theme.cpp`, keyed by the block id. Without these the pedal
   shows up grey, with no icon and no mini knobs:
   - `blockStyle`: body colour, plus the plate colour of its parameter panel;
   - `pedalKnobSuffixes`: the two parameters (suffixes) that get mini knobs on the pedal;
   - `drawBlockIcon`: the icon on the pedal.
8. Regenerate the docs and add a factory preset that shows the block off (optional).

### Adding an amp model, drive type, mod type or reverb type

These are lists of `{ name, implementation }`:

| What | List | Interface |
|---|---|---|
| Amp model | `createAmpModels()` in `amp/AmpModels.cpp` | `AmpModel` (or a new `AmpVoicing`) |
| Drive type | `createDrivePedals()` in `drive/DrivePedal.cpp` | voicing of `DrivePedal` |
| Mod type | `createModulationEffects()` in `mod/ModulationEffects.cpp` | `ModulationEffect` |
| Reverb type | `createReverbAlgorithms()` in `reverb/ReverbAlgorithms.cpp` | `ReverbAlgorithm` |

Append to the **end** of the list (the index is saved). The choice parameter, the UI and the docs
pick it up automatically. Add tests (see `AmpQualityTests`, `ChorusTests`, `ReverbTests`) and,
ideally, a factory preset.

### Adding a factory preset

Append a definition to `FactoryPresets.cpp` (enabled blocks + values that differ from the
defaults, in real units). `PresetTests` checks every id and range. User-made presets go to
`presets/` instead (no code needed).

### Regenerating the preset reference

`docs/PRESET_PROMPT.md` contains tables generated from the code. After changing parameters or a
block description:

```powershell
$env:COILROOM_UPDATE_DOCS = 1
.\build\vs2026\CoilroomTests_artefacts\Debug\CoilroomTests.exe Docs
Remove-Item Env:COILROOM_UPDATE_DOCS
```

Commit the updated file. Without this, the `Docs` test (and CI) fails.

## Tools

`CoilroomRender` runs a DI recording (unprocessed guitar) through every amp model with default
settings, faster than real time, and writes WAV files plus a level/brightness report
(`Renders/`). Useful for comparing models by ear and by numbers:

```powershell
.\build\vs2026\CoilroomRender_artefacts\Release\CoilroomRender.exe di.wav            # -> .\Renders\
.\build\vs2026\CoilroomRender_artefacts\Release\CoilroomRender.exe di.wav --ir cab.wav
.\build\vs2026\CoilroomRender_artefacts\Release\CoilroomRender.exe di.wav --no-cab   # amp only
```

## Roadmap

The goal: an easy, good-sounding, free guitar rig for everyone, including people who never
touch code and people with modest computers. Roughly in order:

1. **Code signing:** free signing for open-source projects (e.g. SignPath Foundation) so Windows
   stops warning about the installer. (The installer and GitHub Releases are done.)
2. **Website:** a simple download page with its own domain (GitHub Pages can serve it), always
   linking to the latest release.
3. **Lighter mode for modest CPUs:** first measure on low-power laptops, then one "Eco" switch in
   the same download (less oversampling, lighter reverb) rather than a separate release.
4. **More cab impulse responses**: only files whose licence allows redistribution (CC0, CC BY,
   CC BY-SA); add them to `assets/ir/<maker>/` with the licence, `CabModels.h` and `CREDITS.md`.
5. **Automatic guitar-input detection**, **English interface** and a language option.
6. **Talkbox / vocoder** using a microphone on a second input.
7. **AI inside the plug-in (v2):** describe a tone in Coilroom; the preset is generated with the
   Claude API (user's own key) and validated with `PresetValidator` before loading.
8. **macOS and Linux** builds.

## Style

- Follow the surrounding code: JUCE style (Allman braces, a space before call parentheses,
  `camelCase`), `const auto` where it helps, small functions, comments that say *why*.
- Comments and identifiers in English for new code. Older comments are in Turkish (ASCII);
  translating them while you are in a file is welcome.
- The UI is in Turkish today; an English UI / language option is on the roadmap. Keep new UI
  strings short and in one place so they are easy to translate later.

## Pull requests

- One topic per pull request; describe what and why, and how you tested it (tests, and what you
  heard / saw in the Standalone or a DAW).
- CI must be green: Release build, all tests, docs up to date.
- By contributing you agree that your contribution is licensed under the project's license,
  [AGPLv3](LICENSE).

Be kind and constructive. We are all here because we like guitars.

## License and third-party components

Coilroom is licensed under the [GNU AGPL v3](LICENSE). Third-party components:

- [JUCE](https://juce.com) 9, used under the AGPLv3 (`libs/JUCE`).
- VST3 SDK by Steinberg Media Technologies GmbH (MIT license, bundled with JUCE).
- ASIO SDK headers by Steinberg Media Technologies GmbH (GPLv3 option, bundled with JUCE).
- Built-in cabinet impulse responses by Zach Weeks (CC BY-SA 4.0) and Darwin's Cat (CC BY 4.0),
  in `assets/ir/`: see [CREDITS.md](CREDITS.md). They are separate files under their own licences,
  not part of the AGPLv3 code.

VST is a registered trademark and ASIO a trademark of Steinberg Media Technologies GmbH. Other
product names (e.g. Tube Screamer, RAT, Fuzz Face, Big Muff, Leslie) are used only to describe sound character and
belong to their owners; Coilroom is not affiliated with them.
