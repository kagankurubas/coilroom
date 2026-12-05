# MultiFX

JUCE 9 (CMake) tabanli gitar multi-effect processor. Formatlar: VST3 + Standalone (ASIO destekli).

## Gereksinimler

- Visual Studio 2026 (veya 2022), "Desktop development with C++" workload
- CMake >= 3.22 (VS Build Tools 2026 icindeki CMake 4.3 de olur)
- Git

## Klonlama ve build

```powershell
git clone --recurse-submodules <repo-url>
# ya da sonradan: git submodule update --init --recursive

cmake --preset vs2026
cmake --build --preset debug      # veya: release
```

Ciktilar:

- `build/vs2026/MultiFX_artefacts/<Config>/Standalone/MultiFX.exe`
- `build/vs2026/MultiFX_artefacts/<Config>/VST3/MultiFX.vst3`

VST3'u DAW'da gormek icin klasoru `C:\Program Files\Common Files\VST3` altina kopyalayin (admin gerekir).

## Standalone + ASIO

Options > Audio/MIDI Settings: Audio device type = **ASIO**, cihaz = Komplete Audio 6,
gitarin bagli oldugu input'u secin. JUCE Standalone feedback korumasi icin input'u
varsayilan olarak **mute** eder: pencerenin ustundeki uyari cubugundan veya ayarlardaki
"Mute audio input" kutusundan kapatin.

## Sinyal akisi

```
mono in -> Input Gain (smoothed) -> [ileride: effect chain / amp] -> Output Gain (smoothed) -> stereo out
```
