# Architecture

How Coilroom is put together, for people who want to change it. For setup and the
contribution workflow see [CONTRIBUTING.md](../CONTRIBUTING.md).

## Overview

```
mono in -> Input Gain -> [ Effect Chain ] -> Output Gain -> Output Limiter -> stereo out
                          Gate -> Fuzz -> Drive -> Amp -> Cab -> EQ -> Mod -> Delay -> Reverb   (default order)
```

| Folder | What lives there |
|---|---|
| `Source/PluginProcessor.*` | The `AudioProcessor`: buses, `processBlock`, host state, program changes |
| `Source/PluginEditor.*` | The window: scales `ui/MainView` (always laid out at 1040x600) to the window size, keeps the aspect ratio, remembers the size in `%APPDATA%\Coilroom\Ui.settings` and opens small enough for the screen |
| `Source/chain/` | `EffectBlock` interface, `EffectChain` (order, bypass, stereo), `ChainOrder`, `StateMigration` |
| `Source/blocks/` | One `EffectBlock` per slot: parameters + glue to the DSP |
| `Source/amp/`, `fuzz/`, `drive/`, `cab/`, `eq/`, `mod/`, `reverb/`, `dsp/` | The DSP itself, independent of JUCE parameters |
| `Source/preset/` | Presets: file format, manager, factory presets, validator, generated reference |
| `Source/tuner/`, `Source/tempo/` | Pitch detection; tap tempo and note divisions |
| `Source/ui/` | Components: chain view (pedals), parameter panels, block extras, preset bar, tuner. `MainView` (the whole interface), `PedalLayout` (pedal widths: narrower when more than 8 blocks), `Theme` (colours, textures, icons, logo) and `CoilroomLookAndFeel` (knobs, buttons, LEDs) hold the look. Each block's pedal colour, icon and mini knobs come from `Theme::blockStyle`, `drawBlockIcon` and `pedalKnobSuffixes`, keyed by block id |
| `Tests/` | `CoilroomTests` console app (JUCE `UnitTest`) |
| `Tools/OfflineRender/` | `CoilroomRender`: renders a DI file through every amp model |
| `docs/`, `presets/` | User docs (partly generated) and community presets, both checked by tests |

Everything in `COILROOM_CORE_SOURCES` (CMakeLists.txt) is compiled into the plug-in, the tests and
the render tool alike. UI code is plug-in only.

## Threads and real-time rules

`processBlock` runs on the **audio thread**. It must finish in a fraction of the buffer time,
every time. On that thread:

- **no allocation** (`new`, growing a `std::vector`, building a `juce::String`),
- **no locks** (mutexes, `MessageManagerLock`), no waiting,
- **no system calls**: no files, no logging, no console output.

Everything is allocated in `prepareToPlay` / `prepare()`. Values cross threads through atomics:

- Parameters: APVTS raw values (`std::atomic<float>`), read once per block with
  `memory_order_relaxed`.
- Chain order: one packed atomic (`ChainOrder::pack`), applied with a short crossfade.
- Tuner input: a fixed-size lock-free ring (`tuner/TunerInput.h`), analysed on the message thread.
- MIDI Program Change: the audio thread only stores the number; the preset loads on the
  message thread (`MultiFxProcessor::timerCallback`).

Parameter changes are smoothed (`SmoothedValue`, 10-50 ms) so knobs never click.
`juce::ScopedNoDenormals` is set for the whole block.

## The chain

- **Fixed set of blocks**, created in `createDefaultBlocks()` (`PluginProcessor.cpp`). The user
  reorders them by drag and drop. The order is stored as block ids (`"gate,drive,amp,..."`).
- **Bypass:** every block gets a `<id>_enabled` parameter (host-automatable) and a ~10 ms
  crossfade. Blocks that must ring out when switched off (Delay, Reverb "trails") return true
  from `handlesOwnBypass()`: they are always processed and get `setEnabled()` instead.
- **Mono to stereo:** the chain starts mono (channel 0). From the first block that returns true
  from `producesStereo()`, both channels are processed. The output is always written to the
  first two channels.
- **Disabled and idle costs nothing:** fully bypassed blocks are skipped; Delay stops when its
  tail has died out.
- **Host blocks larger than announced** are split into chunks (`EffectChain::process`).

### Writing a block

Derive from `EffectBlock` (`Source/chain/EffectBlock.h`):

| Method | Thread | Purpose |
|---|---|---|
| `addParameters` | message | Create the parameters (ids via `makeParameterId(suffix)`) |
| `attachParameters` | message | Keep pointers to the APVTS atomics |
| `getDescription` | message | One or two sentences for users and AI preset authors |
| `prepare`, `reset` | message, before audio starts | Allocate, clear state |
| `process` | **audio** | Process in place; no allocation, no locks |
| `isParameterRelevant` | message | Dim knobs the current mode does not use |
| `setHostTempo` | audio | Host BPM (0 = none) |
| `saveState`, `loadState` | message | Settings that are not parameters (e.g. the cab IR path) |

Step by step: [CONTRIBUTING.md > Adding a block](../CONTRIBUTING.md#adding-a-block).

## Parameters and compatibility

Parameter ids (`<blockId>_<suffix>`), block ids and choice indices are stored in DAW projects
and preset files. **Once released, never rename or reorder them.**

- New choices (amp models, drive types, mod types, reverb types) go to the **end** of their list.
- New factory presets go to the **end** of `FactoryPresets.cpp`: MIDI program numbers follow
  that order.

`StateMigration::prepareForLoad` (`Source/chain/`) runs before any state is loaded (DAW project
or preset):

1. Parameters that no longer exist are dropped. APVTS would otherwise carry them and write them
   back, and a reused id would revive an old value.
2. Missing parameters get their default (JUCE would leave them unchanged).
3. A block none of whose own parameters were saved is switched off: it did not exist when the
   state was saved, so an old project keeps its sound.

## Presets

| File | Role |
|---|---|
| `preset/PresetFormat.h` | File format constants; `extractFromText` finds a preset in pasted text |
| `preset/ChainState.*` | Capture and restore of the whole chain (used by host state and presets) |
| `preset/PresetManager.*` | Factory + user presets, load/save/delete, import/export, "modified" flag |
| `preset/FactoryPresets.cpp` | Built-in presets (only what differs from defaults) |
| `preset/PresetValidator.*` | Checks a preset before import; messages are written for humans and AI |
| `preset/PresetReference.*` | Generates the parameter reference in `docs/PRESET_PROMPT.md` |

A preset file (`.coilpreset`) is XML:

```xml
<CoilroomPreset formatVersion="1">
  <PARAMETERS chainOrder="gate,fuzz,drive,amp,cab,eq,mod,delay,reverb">
    <PARAM id="amp_gain" value="6.5"/>
    ...
    <BLOCKS><BLOCK id="cab" irFile=""/></BLOCKS>
  </PARAMETERS>
</CoilroomPreset>
```

Global settings (input/output gain, input channel) are not part of presets; DAW projects store
them. User presets live in `%APPDATA%\Coilroom\Presets`, one file per preset.

The project was called MultiFX before. Files from that time (`.mfxpreset`, `<MultiFXPreset>`)
still load and validate. On first start, presets in `%APPDATA%\MultiFX\Presets` are copied to the
new folder as `.coilpreset` files; the old folder is left as it is.

**Documentation that cannot drift:** the parameter tables in `docs/PRESET_PROMPT.md` are generated
from the real parameter layout and each block's `getDescription()`. The `Docs` test fails when
they are out of date; the same test validates the example preset there and every file in
`presets/`. The plug-in embeds the file (`CoilroomBinaryData`) for the "AI ile ton" [AI tone] guide (`ui/AiToneView`).

## Blocks and their DSP

- **Gate** (`dsp/NoiseGate.h`): envelope detector, 4 dB hysteresis, hold, 0.5 ms attack,
  adjustable release and range. The panel meter shows the detector level against the threshold.
- **Fuzz** (`fuzz/FuzzPedal.*`): same building blocks as Drive (4x oversampling, ADAA clipper) but
  far more gain and no clean blend. Face: one asymmetric stage (germanium style, even harmonics),
  cleans up when the input drops. Muff: two clipping stages with a 100 Hz - 3 kHz band between
  them, then a tone control that blends a 400 Hz low-pass and a 1.2 kHz high-pass (mid scoop).
  Off by default in new projects (`EffectBlock::isOnByDefault`), so it does not stack on Drive.
- **Drive** (`drive/DrivePedal.*`): pedal types as voicings of one design: 4x oversampling and
  an ADAA (antiderivative anti-aliasing) clipper (`dsp/AdaaClipper.h`, shared with the amp).
  Overdrive: ~720 Hz high-pass before clipping plus clean blend (Tube Screamer style).
  Distortion: hard clipping, ~450 Hz bass cut before it (RAT style). Boost: wide headroom.
  Level 5 = bypass loudness.
- **Amp** (`amp/`): models behind the `AmpModel` interface; today Clean, Blues, Crunch and Metal
  are voicings of one waveshaper design (`AmpVoicing`), 4x oversampled with ADAA and low-passes
  between stages. `AmpQualityTests` require aliasing at least 60 dB below the harmonics.
- **Cab** (`cab/`): zero-latency convolution with an impulse response. The **Model** parameter
  picks a built-in cabinet (`cab/CabModels.h`): WAVs in `assets/ir/` (own CC licences, see
  `CREDITS.md`) embedded as binary data, pre-levelled by `assets/ir/prepare_irs.py`. A model change
  is requested on the audio thread with `Convolution::loadImpulseResponse` from memory, which is
  wait-free; JUCE prepares it in the background and crossfades. Users can also load a mono IR file
  (up to 1 s), which replaces the model until "Modele dön". IRs are energy-normalised at their own
  sample rate, so level and tone match at 44.1 and 96 kHz. A new model goes at the end of the list
  (the parameter stores its index).
- **EQ** (`eq/GuitarEq.*`): RBJ biquads: low cut, low shelf, parametric mid, high shelf, high cut,
  level. The panel curve uses the same coefficients as the DSP (`GuitarEq::responseDb`).
- **Mod** (`mod/`): types behind `ModulationEffect`. Rotary: 800 Hz crossover, horn and drum
  rotors with Doppler (fractional delay) and amplitude modulation, two virtual mics, inertia
  between Slow and Fast. Chorus: 7 ms ± 3 ms sine-swept delay, left/right 90° apart, equal-power
  mix.
- **Delay** (`dsp/EchoDelay.*`): stereo echo up to 2 s; feedback limited by tanh; filtered
  repeats; ping-pong; trails. Time changes glide (tape-like pitch bend, no clicks). Tempo sync:
  note divisions × host tempo, or the BPM knob / TAP button when the host gives none
  (`tempo/`).
- **Reverb** (`reverb/`): Room and Hall are an 8-line FDN (Householder feedback, per-line damping
  and slow modulation) with early reflections; Vintage is a Dattorro plate tank. Pre-delay, low
  cut, mix and trails are shared by all types.

**Tuner** (`tuner/`): not a chain block. While open, the audio thread copies the selected input
into a lock-free ring; YIN pitch detection runs on the message thread at 25 Hz (about 1 ms per
analysis). Optional output mute with a 10 ms fade.

**Output limiter** (`dsp/OutputLimiter.h`): last stage, protects ears and speakers; the output
meter shows the level before it.

## Tests

`CoilroomTests` (JUCE `UnitTest`, run all or one category by name) measures behaviour, not just
"it runs": aliasing tables, RT60 of the reverbs, gate timing, delay times at every sample rate,
tuner accuracy within 0.1 cent, CPU cost, every block at 44.1 to 192 kHz and 32 to 2048 sample
buffers, state migration, preset round trips, the preset validator and the generated docs.
CI (`.github/workflows/ci.yml`) builds Release on Windows and runs them on every push and pull
request.
