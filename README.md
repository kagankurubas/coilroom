# Coilroom

**Free guitar amps and effects for your computer.** Plug your guitar into your audio interface,
open Coilroom and play: amps, pedals, cabinets, chorus, delay, reverb and a tuner, all in one
window. No subscription, no ads, no account. Free forever.

[Türkçe](README.tr.md) · [Ask an AI for a tone](docs/PRESET_PROMPT.md) ·
[Shared sounds](presets/README.md) · [For developers](CONTRIBUTING.md)

> Coilroom is young (version 0.1) and runs on Windows. It already sounds good and is carefully
> tested, and it keeps getting better.

## A look inside

<p align="center"><img src="docs/screenshots/amp.jpg" alt="Amp panel with the pedal chain" width="820"></p>

<table>
  <tr>
    <td align="center" width="50%"><img src="docs/screenshots/ai.jpg" alt="Describe a tone, let an AI write the preset"><br><sub>Describe a tone, let an AI write the preset</sub></td>
    <td align="center" width="50%"><img src="docs/screenshots/eq.jpg" alt="EQ with a live response curve"><br><sub>EQ with a live response curve</sub></td>
  </tr>
  <tr>
    <td align="center" width="50%"><img src="docs/screenshots/reverb.jpg" alt="Room, Hall and Vintage reverb"><br><sub>Room, Hall and Vintage reverb</sub></td>
    <td align="center" width="50%"><img src="docs/screenshots/delay.jpg" alt="Delay with tap tempo"><br><sub>Delay with tap tempo</sub></td>
  </tr>
</table>

<p align="center"><img src="docs/screenshots/tuner.jpg" alt="Built-in tuner" width="410"><br><sub>Built-in tuner</sub></p>

## What's inside

- **Amps:** Clean, Blues, Crunch and Metal.
- **Pedals:** Fuzz (Face and Muff), Overdrive, Distortion and Boost.
- **Cabinet:** four built-in speaker cabinets, three of them a real, miked 1x12 (impulse
  responses by Zach Weeks and Darwin's Cat, see [CREDITS.md](CREDITS.md)), or load your own.
- **EQ** to shape your tone, with a curve that shows what you are doing.
- **Chorus** and **Rotary** (the swirling organ-speaker sound).
- **Delay** that can follow your song's tempo, with a **TAP** button.
- **Reverb:** Room, Hall and Vintage.
- **Tuner**, and a limiter that softens sudden peaks so they do not crackle. (It is not a volume
  limit: keep your headphones at a sensible level.)
- **Presets:** ready-made sounds, your own sounds, and sounds you describe to an AI in plain
  words.

Put the effects in any order by dragging them, and switch each one on or off with a click.

## What you need

- A Windows 10 or 11 computer (64-bit).
- An **audio interface** (a small box that your guitar plugs into, connected by USB), ideally with
  an ASIO driver. Most interfaces have one: look on the manufacturer's website. No ASIO driver?
  Choose **Windows Audio (Low Latency Mode)** or **Windows Audio (Exclusive Mode)** in the audio
  settings instead; you may hear a little more delay.
- Headphones or speakers connected to the interface.

## Install

1. Open the [Releases page](https://github.com/kagankurubas/coilroom/releases/latest) and
   download **Coilroom-Setup-x.y.z.exe**.
2. Run it. Windows may say it does not recognise the app (Coilroom is not code-signed yet);
   click **More info** > **Run anyway**.
3. Follow the steps. The installer puts:
   - the **Coilroom** app in the Start menu (and on your Desktop, if you tick that box);
   - the **VST3 plug-in** for recording software (Cubase, Reaper, Studio One, ...) in
     `C:\Program Files\Common Files\VST3`. Let your recording software scan for new plug-ins.

To remove it: Windows Settings > Apps > Coilroom > Uninstall. Your own presets stay in
`%APPDATA%\Coilroom`.

Prefer no installer? The same page has **Coilroom-x.y.z-VST3.zip** with only the plug-in.

## Your first sound (5 minutes)

1. Turn your speakers or headphones **down** before you start.
2. Open **Coilroom.exe**. Click **Options** (top left) > **Audio/MIDI Settings**:
   - Audio device type: **ASIO**, then choose your interface.
   - Turn on its inputs and outputs. Buffer size: **128** is a good start.
3. Close the settings. If you see a bar saying the input is muted, switch **Mute audio input**
   off. (This protects you from feedback when using a microphone and speakers.)
4. Top left, **Gitar girişi** (guitar input): choose the input your guitar is plugged into.
5. Top right, pick a sound from the preset list, for example **Crunch - Classic Rock**, and play.
   Bring the volume up slowly.

Each effect is a pedal. Click a pedal to open its panel below; drag it to change the order. The
tick box or the round footswitch turns it on and off, and the two small knobs on the pedal are
shortcuts for its most used settings.

## Sounds and presets

- **Choose:** use the preset list or the **<** and **>** buttons.
- **Save your own:** turn the knobs until you like it and press **Kaydet** (save). An orange
  **\*** next to the name means you changed something and have not saved yet.
- **Ask an AI:** describe a sound in your own words ("warm bluesy lead like the 70s", "the intro of
  my favourite song") and an AI assistant such as Claude or ChatGPT writes the preset for you:
  1. Click the gold **AI ile ton** (AI tone) button at the top. A short guide opens.
  2. Press **Prompt'u kopyala** (copy prompt), paste it into the AI chat (the guide has links to
     Claude and ChatGPT) and write the sound you want at the very end.
  3. Copy the AI's whole answer, press **Panodan içe aktar** (import from clipboard) in the guide
     and give the preset a name. Done.

  If Coilroom finds a mistake in the AI's preset, it tells you and offers a **Kopyala** (copy)
  button: paste that back to the AI and ask it to fix it. More tips:
  [docs/PRESET_PROMPT.md](docs/PRESET_PROMPT.md).
- **Share** your best sounds with others, or try theirs: [shared sounds](presets/README.md).
- **Foot controller:** Coilroom switches presets when it receives MIDI Program Change messages
  (program 0 is the first preset in the list).

The menus are in Turkish for now; English names are shown in brackets in this guide. An English
version is planned.

## Recording with Coilroom in Cubase, Reaper and others

1. Close the Coilroom app first: only one program can use the ASIO driver at a time.
2. Create an **audio track** that records your guitar input (a **mono** track is easiest).
3. Add **Coilroom** as an insert effect on that track.
4. Turn on the track's **monitor** button to hear yourself, and **record** to record.

Good to know:

- Your recording software records the **clean** guitar and Coilroom adds the sound on playback.
  That is a feature: you can change the sound after recording. To give different parts different
  sounds, put each part on its own track with its own Coilroom.
- When you play back a recording, switch the track's **monitor** button off, or you will hear
  the live input instead of the recording.
- Using a **stereo** track? Set **Gitar girişi** in Coilroom to the input your guitar is on.

## Something wrong?

| Problem | Try this |
|---|---|
| No sound at all | Check the input meter (left edge) moves when you play. If not: is **Mute audio input** off, and is the right input chosen in **Gitar girişi**? If the meters move but you hear nothing: check the outputs in **Audio/MIDI Settings**. |
| The window is too big or too small | Drag its edge or corner: everything scales together. Coilroom remembers the size. |
| I hear a clean guitar along with the effects | Your audio interface's **direct monitoring** is on. Turn it off (a knob or button on the interface, or in its control software). |
| Crackles, clicks or dropouts | Does the output meter (right edge) glow red? Turn **OUTPUT** down. Otherwise raise the buffer size (128, then 256) and close other programs. |
| There is a delay between playing and hearing | Lower the buffer size (64 or 128), and use the ASIO driver rather than "Windows Audio". |
| My recording sounds clean in Cubase/Reaper | Coilroom must be on the track as an insert; see the recording section above. |
| Windows says the app is unrecognised | Coilroom is not code-signed yet: **More info** > **Run anyway**. |

Still stuck? [Open an issue](https://github.com/kagankurubas/coilroom/issues) and
tell us your interface, buffer size and what you see. Questions are welcome too.

## About this project

Coilroom is a passion project, made by a guitarist for guitarists: an easy, good-sounding guitar
rig that costs nothing. It will always be free and open source.

Coming next: a website, a lighter mode for less powerful computers, more
speaker cabinets, a talkbox that uses your voice, describing sounds to an AI right inside
Coilroom, an English interface, and Mac and Linux versions.

Want to help? Sharing presets, reporting problems and suggesting ideas all count, no
programming needed. Developers: see [CONTRIBUTING.md](CONTRIBUTING.md) and
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md).

## License

Coilroom is free software under the [GNU AGPL v3](LICENSE). You can use it for anything, including
your music and your gigs. If you share a changed version of the program, share its source code
too. The built-in cabinet sounds are by other people, under their own Creative Commons licences:
see [CREDITS.md](CREDITS.md). Third-party parts and trademarks: see
[CONTRIBUTING.md](CONTRIBUTING.md#license-and-third-party-components).
