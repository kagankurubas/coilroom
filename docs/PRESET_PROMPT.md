# Create a Coilroom preset with AI

Describe a sound in plain words ("the clean intro tone of a 70s prog-rock ballad", "tight
modern metal rhythm") and let an AI assistant (Claude, ChatGPT, Gemini, ...) write the preset
file for you. No account, API key or plug-in setting is needed: it is a copy-paste workflow.

## How to use it

The quickest way, with no files involved (Coilroom's menus are currently in Turkish; the
English meaning is in brackets):

1. In Coilroom, click the gold **AI ile ton** [AI tone] button at the top and press
   **Prompt'u kopyala** [copy prompt]. The prompt below is now on your clipboard.
2. Paste it into a new chat with an AI assistant. Replace the last line
   (`My request: ...`) with the sound you want: name songs, players or genres, and mention your
   guitar and pickups if you like.
3. Copy the assistant's whole answer (prose around the XML is fine).
4. In Coilroom: **AI ile ton** > **Panodan içe aktar** [import from clipboard] (also in the
   **...** menu next to the preset list), and give the preset a
   name. It is checked, saved to your preset list and loaded.
   - If Coilroom lists problems, press **Kopyala** [copy] and paste them back into the chat with
     "Please fix these". Then import the corrected answer.
5. Play, adjust the knobs to taste and press **Kaydet** [save]. Share good ones: see
   [presets/README.md](../presets/README.md).

Without the plug-in at hand, copy everything from "Prompt" below to the end of this file
instead. Save the answer as `<Preset name>.coilpreset` and use **...** > **Dosyadan içe aktar**
[import from file] later.

Prefer to write presets by hand? The same rules and the parameter reference below are all you
need, and a text editor is enough. Or simply turn knobs in Coilroom and press **Kaydet**.

---

## Prompt

You are designing a preset for **Coilroom**, a guitar multi-effect plug-in. Answer with
**one complete XML file** in a code block, followed by a suggested preset name and two or three
short playing tips (pickup choice, picking dynamics). Explain nothing else unless asked.

### File format

```xml
<?xml version="1.0" encoding="UTF-8"?>
<CoilroomPreset formatVersion="1">
  <PARAMETERS chainOrder="gate,fuzz,drive,amp,cab,eq,mod,delay,reverb">
    <PARAM id="gate_enabled" value="1"/>
    <PARAM id="gate_threshold" value="-72"/>
    <PARAM id="gate_release" value="400"/>
    <PARAM id="drive_enabled" value="1"/>
    <PARAM id="drive_type" value="0"/>
    <PARAM id="drive_gain" value="3.5"/>
    <PARAM id="drive_tone" value="4.5"/>
    <PARAM id="drive_level" value="6"/>
    <PARAM id="amp_enabled" value="1"/>
    <PARAM id="amp_model" value="1"/>
    <PARAM id="amp_gain" value="4.5"/>
    <PARAM id="amp_bass" value="4.5"/>
    <PARAM id="amp_mid" value="6.5"/>
    <PARAM id="amp_treble" value="4.5"/>
    <PARAM id="amp_master" value="5"/>
    <PARAM id="cab_enabled" value="1"/>
    <PARAM id="cab_level" value="0"/>
    <PARAM id="eq_enabled" value="1"/>
    <PARAM id="eq_lowcut" value="90"/>
    <PARAM id="eq_mid_freq" value="800"/>
    <PARAM id="eq_mid_gain" value="2"/>
    <PARAM id="eq_highcut" value="7000"/>
    <PARAM id="mod_enabled" value="1"/>
    <PARAM id="mod_type" value="1"/>
    <PARAM id="mod_rate" value="0.4"/>
    <PARAM id="mod_depth" value="25"/>
    <PARAM id="mod_mix" value="20"/>
    <PARAM id="delay_enabled" value="1"/>
    <PARAM id="delay_time" value="440"/>
    <PARAM id="delay_feedback" value="35"/>
    <PARAM id="delay_mix" value="24"/>
    <PARAM id="delay_lowcut" value="150"/>
    <PARAM id="delay_highcut" value="3500"/>
    <PARAM id="reverb_enabled" value="1"/>
    <PARAM id="reverb_type" value="1"/>
    <PARAM id="reverb_decay" value="4.5"/>
    <PARAM id="reverb_predelay" value="30"/>
    <PARAM id="reverb_mix" value="30"/>
  </PARAMETERS>
</CoilroomPreset>
```

(This example is a slow, singing 70s lead: light overdrive into an edge-of-breakup amp,
mid push, subtle chorus, dark tape-like echo and a big hall.)

### Rules

1. Use only the parameter ids in the reference below, with values inside the allowed range.
   Write plain numbers (`6.5`, `-72`), no units.
2. Choices are written as their **number** (`amp_model` 1 = Blues). On/off is 0 or 1.
3. A block is **on** only if `<block>_enabled` is 1 **and** at least one other parameter of that
   block is listed. Blocks you leave out are **off**; parameters you leave out keep their
   default. (The "default" column below is what a missing parameter becomes.)
4. `chainOrder` lists block ids in signal order. Keep the default order unless the sound
   needs a different one (for example modulation before the amp).
5. Do not add input/output gain or other global settings: they are not part of a preset.
6. Sound like a real rig:
   - Keep the **cab** on whenever the amp is on; an amp without a cab sounds harsh and fizzy.
   - Gain staging: **Drive Level 5** is unity; push the amp with a drive by lowering Drive
     Gain and raising Level. Amp Master 4 to 6 is a normal loudness.
   - For high gain, leave the gate on (threshold around -55 dB); for clean and ambient sounds
     use a low threshold (-70 dB or lower) so long notes are not cut.
   - Delay and reverb mixes of 10 to 30 % sit behind the guitar; more is an ambient effect.

### Parameter reference

<!-- BEGIN GENERATED: parameter reference (do not edit by hand) -->

Block order (default signal flow): `gate,fuzz,drive,amp,cab,eq,mod,delay,reverb`

### `gate`: Gate

Noise gate: silences hiss and hum between notes. Lower threshold = opens for quieter playing; Range = how far it turns down.

| id | values | default |
|---|---|---|
| `gate_enabled` | 0 = off, 1 = on | 1 (on) |
| `gate_threshold` | -90 to -20 dB | -60 dB |
| `gate_hold` | 0 to 500 ms | 20 ms |
| `gate_release` | 5 to 2000 ms | 100 ms |
| `gate_range` | -80 to 0 dB | -80 dB |

### `fuzz`: Fuzz

Fuzz pedal, usually first in the chain. Face = Fuzz Face style germanium fuzz, warm and round, cleans up when the guitar volume is lowered; Muff = Big Muff style, thick, long sustain, Tone scoops the mids. Level 5 = same loudness as bypassed.

| id | values | default |
|---|---|---|
| `fuzz_enabled` | 0 = off, 1 = on | 0 (off) |
| `fuzz_type` | 0 = Face, 1 = Muff | 0 (Face) |
| `fuzz_gain` | 0 to 10 | 5 |
| `fuzz_tone` | 0 to 10 | 5 |
| `fuzz_level` | 0 to 10 | 5 |

### `drive`: Drive

Pedal in front of the amp. Overdrive = Tube Screamer style mid boost, Distortion = RAT style, Boost = clean level boost. Level 5 = same loudness as bypassed.

| id | values | default |
|---|---|---|
| `drive_enabled` | 0 = off, 1 = on | 1 (on) |
| `drive_type` | 0 = Overdrive, 1 = Distortion, 2 = Boost | 0 (Overdrive) |
| `drive_gain` | 0 to 10 | 5 |
| `drive_tone` | 0 to 10 | 5 |
| `drive_level` | 0 to 10 | 5 |

### `amp`: Amp

Amp model. Clean, Blues (edge of breakup), Crunch (classic rock), Metal (high gain). Gain = amount of distortion; Bass/Mid/Treble = tone stack; Master = output level.

| id | values | default |
|---|---|---|
| `amp_enabled` | 0 = off, 1 = on | 1 (on) |
| `amp_model` | 0 = Clean, 1 = Blues, 2 = Crunch, 3 = Metal | 0 (Clean) |
| `amp_gain` | 0 to 10 | 5 |
| `amp_bass` | 0 to 10 | 5 |
| `amp_mid` | 0 to 10 | 5 |
| `amp_treble` | 0 to 10 | 5 |
| `amp_master` | 0 to 10 | 5 |

### `cab`: Cab

Speaker cabinet (impulse response). Model: built-in cabinets (1x12 SM57, 1x12 Ribbon, 1x12 Mix: a real, miked 1x12; 4x12 Grit). Low/High Cut trim the speaker's range; Level in dB. A loaded IR file replaces the model.

| id | values | default |
|---|---|---|
| `cab_enabled` | 0 = off, 1 = on | 1 (on) |
| `cab_model` | 0 = 1x12 SM57, 1 = 1x12 Ribbon, 2 = 1x12 Mix, 3 = 4x12 Grit | 0 (1x12 SM57) |
| `cab_lowcut` | 20 to 400 Hz | 20 Hz |
| `cab_highcut` | 2000 to 20000 Hz | 20000 Hz |
| `cab_level` | -24 to 12 dB | 0 dB |

### `eq`: EQ

Post-cab EQ: low cut, low shelf, parametric mid (frequency, gain, Q), high shelf, high cut, output level.

| id | values | default |
|---|---|---|
| `eq_enabled` | 0 = off, 1 = on | 1 (on) |
| `eq_lowcut` | 20 to 600 Hz | 20 Hz |
| `eq_low_freq` | 50 to 500 Hz | 120 Hz |
| `eq_low_gain` | -12 to 12 dB | 0 dB |
| `eq_mid_freq` | 150 to 5000 Hz | 800 Hz |
| `eq_mid_gain` | -12 to 12 dB | 0 dB |
| `eq_mid_q` | 0.3 to 4 | 0.7 |
| `eq_high_freq` | 1500 to 12000 Hz | 4000 Hz |
| `eq_high_gain` | -12 to 12 dB | 0 dB |
| `eq_highcut` | 1500 to 20000 Hz | 20000 Hz |
| `eq_level` | -12 to 12 dB | 0 dB |

### `mod`: Mod

Modulation. Rotary = Leslie speaker (Speed Slow/Fast, Depth). Chorus = stereo chorus (Rate, Depth, Mix). Knobs the selected type does not use are ignored.

| id | values | default |
|---|---|---|
| `mod_enabled` | 0 = off, 1 = on | 1 (on) |
| `mod_type` | 0 = Rotary, 1 = Chorus | 0 (Rotary) |
| `mod_speed` | 0 = Slow, 1 = Fast | 0 (Slow) |
| `mod_rate` | 0.1 to 5 Hz | 0.8 Hz |
| `mod_depth` | 0 to 100 % | 80 % |
| `mod_mix` | 0 to 100 % | 50 % |

### `delay`: Delay

Stereo echo. Time in ms, or Sync on to follow the tempo with Division (BPM knob when the host gives no tempo). Feedback = repeats; Low/High Cut darken the repeats; Ping-Pong bounces left/right; Trails keeps echoes ringing when switched off.

| id | values | default |
|---|---|---|
| `delay_enabled` | 0 = off, 1 = on | 1 (on) |
| `delay_time` | 20 to 2000 ms | 400 ms |
| `delay_sync` | 0 = off, 1 = on | 0 (off) |
| `delay_division` | 0 = 1/2, 1 = 1/4., 2 = 1/4, 3 = 1/4T, 4 = 1/8., 5 = 1/8, 6 = 1/8T, 7 = 1/16., 8 = 1/16 | 2 (1/4) |
| `delay_bpm` | 40 to 240 BPM | 120 BPM |
| `delay_feedback` | 0 to 95 % | 35 % |
| `delay_mix` | 0 to 100 % | 25 % |
| `delay_lowcut` | 20 to 1000 Hz | 100 Hz |
| `delay_highcut` | 1000 to 20000 Hz | 6000 Hz |
| `delay_pingpong` | 0 = off, 1 = on | 0 (off) |
| `delay_trails` | 0 = off, 1 = on | 1 (on) |

### `reverb`: Reverb

Reverb. Room, Hall, or Vintage (plate-like). Decay in seconds, Pre-Delay before the reverb starts, Tone = high-frequency damping, Low Cut, Mix.

| id | values | default |
|---|---|---|
| `reverb_enabled` | 0 = off, 1 = on | 1 (on) |
| `reverb_type` | 0 = Room, 1 = Hall, 2 = Vintage | 1 (Hall) |
| `reverb_decay` | 0.2 to 20 s | 2.5 s |
| `reverb_predelay` | 0 to 250 ms | 20 ms |
| `reverb_tone` | 1000 to 16000 Hz | 6000 Hz |
| `reverb_lowcut` | 20 to 600 Hz | 150 Hz |
| `reverb_mix` | 0 to 100 % | 25 % |
| `reverb_trails` | 0 = off, 1 = on | 1 (on) |

<!-- END GENERATED: parameter reference -->

My request: (describe the sound you want here)
