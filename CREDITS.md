# Credits

## Cabinet impulse responses

Coilroom's built-in cabinets (Cab block, **Model**) are impulse responses made by others and
shared under Creative Commons licences. They are separate files in `assets/ir/`, each folder with
its licence, and they are **not** covered by Coilroom's AGPLv3 code licence.

| Model | Made by | Licence | Files |
|---|---|---|---|
| 1x12 SM57, 1x12 Ribbon, 1x12 Mix | **Zach Weeks**, God City Studio: Electro-Voice TL806 1x12 (EVM-12L), Crimson SM57 / AEA N22 ribbon / both summed. [Source](https://zachweeks.gumroad.com/l/tl806cabir) | [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/) | `assets/ir/zachweeks/` |
| 4x12 Grit | **IR: Darwin's Cat, darwinscat.com**: synthesized 4x12, half-open back (Rock set, "rock-02-4x12-grit"). [Source](https://darwinscat.com/felitronics/ir/guitar-cab-free-irs) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) | `assets/ir/darwinscat/` |

**Changes:** each file was scaled to a common level (energy normalisation) and written as 24-bit
mono WAV, so switching models does not change the volume. Length, sample rate and sound are
otherwise unchanged. The script is `assets/ir/prepare_irs.py`.

Thank you for sharing them.
