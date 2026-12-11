# Community presets

Presets made by Coilroom users. Each `.coilpreset` file is one preset; the file name is the
preset name.

## Using them

Download a file, then in Coilroom open the **...** menu next to the preset list >
**Dosyadan içe aktar** [import from file] and choose it. It is checked, copied into your preset
folder and loaded. (Or copy the files by hand into `%APPDATA%\Coilroom\Presets`.) Older
`.mfxpreset` files, from when Coilroom was called MultiFX, open the same way.

## Sharing yours

1. In Coilroom, set up the sound and use **...** > **Dışa aktar** [export] (or take the file
   from your preset folder: **...** > **Preset klasörünü aç** [open preset folder]).
2. Name it `<Style> - <Name>.coilpreset`, for example `Crunch - Garage Rock.coilpreset`.
   The style prefix keeps the list sorted: Clean, Blues, Crunch, Lead, Metal, Ambient, ...
3. Open a pull request that adds the file to this folder. In the description, say what it is
   for (song, genre, guitar and pickups you used).

Every preset here is checked automatically (CI runs the same validator the app uses when importing): unknown
parameters, out-of-range values and blocks that would load switched off fail the check. You can
also write presets by hand or with an AI assistant: see
[docs/PRESET_PROMPT.md](../docs/PRESET_PROMPT.md).

Please do not include a custom cab IR path: it points to a file on your computer that others
do not have.
