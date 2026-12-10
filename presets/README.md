# Community presets

Presets made by MultiFX users. Each `.mfxpreset` file is one preset; the file name is the
preset name.

## Using them

Download a file, then in MultiFX open the **...** menu next to the preset list >
**Dosyadan ice aktar** [import from file] and choose it. It is checked, copied into your preset
folder and loaded. (Or copy the files by hand into `%APPDATA%\MultiFX\Presets`.)

## Sharing yours

1. In MultiFX, set up the sound and use **...** > **Disa aktar** [export] (or take the file
   from your preset folder: **...** > **Preset klasorunu ac** [open preset folder]).
2. Name it `<Style> - <Name>.mfxpreset`, for example `Crunch - Garage Rock.mfxpreset`.
   The style prefix keeps the list sorted: Clean, Blues, Crunch, Lead, Metal, Ambient, ...
3. Open a pull request that adds the file to this folder. In the description, say what it is
   for (song, genre, guitar and pickups you used).

Every preset here is checked automatically (CI runs the same validator the app uses when importing): unknown
parameters, out-of-range values and blocks that would load switched off fail the check. You can
also write presets by hand or with an AI assistant: see
[docs/PRESET_PROMPT.md](../docs/PRESET_PROMPT.md).

Please do not include a custom cab IR path: it points to a file on your computer that others
do not have.
