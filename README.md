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

### VST3'u DAW'a baglamak (tek seferlik)

Build ciktisi kopyalanmaz (`COPY_PLUGIN_AFTER_BUILD` kapali: admin ister, build'i kirar). Onun yerine
`scripts/link-vst3.ps1` bir kez calistirilir ve `C:\Program Files\Common Files\VST3\MultiFX.vst3`
yolunu build ciktisina **symlink** ile baglar; sonraki her build DAW'in gordugu yere yazilmis olur.

```powershell
# PowerShell'i "Yonetici olarak calistir" ile acin, repo kokunde:
.\scripts\link-vst3.ps1                     # Release ciktisini bagla
.\scripts\link-vst3.ps1 -Configuration Debug
.\scripts\link-vst3.ps1 -Remove             # link'i kaldir (build ciktisina dokunmaz)
```

- Dogru bagliysa hicbir sey yapmaz; baska build'e bagliysa sadece link'i degistirir.
- Orada elle kopyalanmis gercek bir `MultiFX.vst3` klasoru varsa durur; `-Force` ile o klasor
  silinmez, `MultiFX.vst3.backup-<tarih>` adiyla kenara alinir.
- Script calisma izni vermiyorsa: `powershell -ExecutionPolicy Bypass -File .\scripts\link-vst3.ps1`
- DAW acikken build alinirsa DLL kilitli olabilir: DAW'i kapatip build alin, sonra plugin'leri yeniden tarayin.

## Standalone + ASIO

Options > Audio/MIDI Settings: Audio device type = **ASIO**, cihaz = Komplete Audio 6,
gitarin bagli oldugu input'u secin. JUCE Standalone feedback korumasi icin input'u
varsayilan olarak **mute** eder: pencerenin ustundeki uyari cubugundan veya ayarlardaki
"Mute audio input" kutusundan kapatin.

## Test

```powershell
ctest --preset debug
```

Ayrintili rapor (seviye, CPU, aliasing tablolari) icin exe'yi dogrudan calistirin; tek kategori
icin adini verin (bos/yanlis ad verilirse kategoriler listelenir):

```powershell
.\build\vs2026\MultiFXTests_artefacts\Release\MultiFXTests.exe
.\build\vs2026\MultiFXTests_artefacts\Release\MultiFXTests.exe Robustness
```

**CI:** `.github/workflows/ci.yml` her push/pull request'te GitHub'in Windows runner'inda Release
build alir ve tum test'leri calistirir. Basarili run'larin sayfasinda build edilen VST3 + Standalone
"artifact" olarak indirilebilir (14 gun saklanir). CI, Ninja + sccache kullanir: derlenmis dosyalar
run'lar arasinda onbellekte tutulur, sadece degisen kaynaklar yeniden derlenir.

`RobustnessTests` tum zinciri 44.1-192 kHz ve 32-2048 buffer'da calistirir: cikis sonlu/sinirli,
her cagrida farkli buffer boyutu ayni sonucu verir, sample rate degisince ton (amp/drive/EQ),
delay suresi (ms) ve reverb sonumu ayni kalir, calisirken yeniden prepare eski state birakmaz.

## Sinyal akisi

```
mono in -> Input Gain -> [ Effect Chain ] -> Output Gain -> stereo out
                          Gate -> Drive -> Amp -> Cab -> EQ -> Mod -> Delay -> Reverb   (varsayilan sira)
```

- Blok seti sabit; sira surukle-birak ile degisir ve plugin state'inde (`chainOrder`) saklanir.
- Her blogun `<id>_enabled` parametresi var (host automation'a acik), on/off ~10 ms crossfade ile.
- Zincir mono baslar; `producesStereo()` donen ilk bloktan itibaren stereo isler.
- `handlesOwnBypass()` donen bloklar (Delay) kapaliyken de islenir ve on/off'u kendileri
  yonetir: boylece kapatilinca kuyruk ("trails") dogal sonebilir.

## Amp

`AmpBlock` modelleri `AmpModel` interface'i uzerinden kullanir (`Source/amp/`). Mevcut
modeller (Clean, Blues, Crunch, Metal) ayni waveshaper DSP'sinin farkli voicing'leridir
(`Source/amp/AmpModels.cpp`). Yeni model: `AmpModel`'den turet ya da yeni bir `AmpVoicing`
ekle, `createAmpModels()` listesinin SONUNA koy (model parametresi index olarak saklanir).
Clipping 4x oversampling + ADAA (antiderivative anti-aliasing) ile hesaplanir; cok stage'li
modellerde stage'ler arasi low-pass "fizz"i azaltir. `AmpQualityTests` aliasing'i olcer
(armonik olmayan enerji, armoniklerin en az 60 dB altinda olmali).

## Drive

`DriveBlock` pedal tipi secer (`Source/drive/DrivePedal.*`); amp'ten once durur. Tipler ayni
DSP'nin voicing'leri (4x oversampling + ADAA clipper, `dsp/AdaaClipper.h`, amp ile ortak):

- **Overdrive** (Tube Screamer tipi): clipping oncesi ~720 Hz HPF ve temiz sinyalin geri
  eklenmesi; baslar temiz kalir, orta one cikar. Yuksek gain amp'i "sikilastirir".
- **Distortion** (RAT tipi): yogun ve sert clipping; clipping oncesi ~450 Hz bas kesimi (akorlar camurlasmasin).
- **Boost**: genis headroom, neredeyse temiz; amp'i daha sert surer.

Kontroller: Type, Gain, Tone, Level (0-10). Level 5 = bypass seviyesi (`DriveTests` olcer).

## Kayitli state'ler ve yeni bloklar

`StateMigration::prepareForLoad` (`Source/chain/`) state yuklenmeden once calisir:
kayitta olmayan parametreler varsayilana doner (JUCE bunlari oldugu degerde birakir) ve kayit
aninda henuz yazilmamis bloklar (sadece `_enabled` parametresi kayitli, ya da hic yok) kapali
gelir. Boylece eski bir kaydin sesi, sonradan eklenen bir efekt yuzunden degismez.
Bugun olmayan parametreler de agactan atilir: APVTS bilinmeyen `PARAM`'lari tasiyip sonraki kayda
geri yazar; ayni ID ileride yeniden eklenirse eski deger varsayilanin yerine gecerdi.

## Offline render (MultiFXRender)

Bir DI kaydini (gitarin islenmemis sesi) her amp modelinden **varsayilan ayarlarla** gecirir:
plugin ile ayni `AmpBlock` + `CabBlock` kodu, ayni 64 orneklik block'lar. Ses kartsiz, gercek
zamandan hizli; modelleri kulakla ve sayilarla karsilastirmak icin.

```powershell
cmake --build --preset release --target MultiFXRender
.\build\vs2026\MultiFXRender_artefacts\Release\MultiFXRender.exe di.wav            # -> .\Renders\
.\build\vs2026\MultiFXRender_artefacts\Release\MultiFXRender.exe di.wav --out X --ir cab.wav
.\build\vs2026\MultiFXRender_artefacts\Release\MultiFXRender.exe di.wav --no-cab   # sadece amp
```

Cikti (`Renders/` git'e girmez):
- `<di>_<Model>.wav`: 32-bit float mono (0 dBFS ustu kirpilmaz; plugin'de output limiter olurdu),
  sonuna 0.3 sn kuyruk eklenir.
- `<di>_<Model>.txt`: RMS, peak, crest factor, spektral merkez ("parlaklik") ve 7 bantta enerji dagilimi.
- `<di>_ozet.txt`: hepsi tek tabloda (konsola da yazilir). Stereo DI'de sadece 1. kanal kullanilir.

Kod `Tools/OfflineRender/` altinda; `RenderCore` testlerde de derlenir (`OfflineRenderTests`).
Hedefi kapatmak: `-DMULTIFX_BUILD_TOOLS=OFF`.

## Preset'ler

Editorun sag ustundeki secici: **Factory** (kodda tanimli, salt okunur; `Source/preset/FactoryPresets.cpp`,
her amp modeli icin en az bir tane) ve **Kullanici** preset'leri. Secmek yukler; **Kaydet** ad sorar
(ayni ad varsa uzerine yazmayi onaylatir); **Sil** sadece kullanici preset'inde, dosyayi Geri Donusum
Kutusu'na tasir.

- **< >**: onceki/sonraki preset (listenin sonundan basa doner).
- **\*** (turuncu): gecerli preset yuklendikten/kaydedildikten sonra degistirildi. Knob eski degerine
  donerse kaybolur. Global ayarlar (input/output gain) saymaz. DAW projesine de yazilir.
- **MIDI Program Change**: program N = listedeki N+1. preset (0 = ilk factory; once factory'ler, sonra
  kullanici preset'leri alfabetik). Tum MIDI kanallari dinlenir; listede olmayan numara yok sayilir.
  Standalone'da Options > Audio/MIDI Settings'ten MIDI girisini (or. pedal board) acin. VST3'te DAW
  program change'i plugin'in program listesine (128 yuva, adlar = preset adlari) yollar.
  Audio thread sadece numarayi bir atomic'e yazar; yukleme message thread'de (~50 ms icinde) olur.

- Kullanici preset'leri: `%APPDATA%\MultiFX\Presets\<ad>.mfxpreset` (her biri ayri XML dosyasi;
  dosya adi = preset adi, Explorer'dan kopyalanip paylasilabilir).
- Preset'e girenler: tum blok parametreleri, blok on/off'lari, zincir sirasi, blok ayarlari (cab IR yolu).
  Girmeyenler: Input/Output gain ve giris kanali (kurulum ayari; preset degisince korunur).
- Host proje kaydi ve preset'ler ayni kodu kullanir (`Source/preset/ChainState.*`); ikisi de
  yuklenirken `StateMigration`'dan gecer: eski bir preset'te olmayan blok kapali gelir.
- Yeni factory preset: `FactoryPresets.cpp`'deki listeye ekle; acik bloklari ve varsayilandan farkli
  degerleri (gercek birimlerle) yaz. `PresetTests` tum ID'leri ve araliklari dogrular.

## Tuner

Ust satirdaki **Tuner** dugmesi blok panelinin yerinde akort ekranini acar (bir blok secmek kapatir).
Nota + oktav, -50..+50 cent ibresi (+-3 cent yesil = akortta), frekans ve hedef frekans (A4 = 440 Hz).
**Cikisi sustur (Mute)**: akort ederken cikis ~10 ms'de tiksiz kisilir; tuner kapaninca (ya da editor
kapaninca) ses geri gelir.

- Zincirin parcasi degil: girisi (secilen kanal, input gain'den once) dinler, zincir sirasindan ve
  drive'dan etkilenmez.
- Audio thread sadece tuner acikken ornekleri sabit boyutlu, lock-free bir halkaya kopyalar
  (`tuner/TunerInput.h`); perde bulma (YIN, `tuner/PitchDetector`) message thread'de 25 Hz'de, analiz
  basina ~1 ms.
- `TunerTests` olcer: 41 Hz (bas E1) - 330 Hz arasi en fazla 0.1 cent hata, 1.3 kHz'de en fazla
  ~1.5 cent (44.1-192 kHz); zayif temel frekansta oktav hatasi yok; gurultude yanlis okuma yok.

## Gate

`GateBlock` (`Source/dsp/NoiseGate.h`): envelope detektor, 4 dB hysteresis, hold, 0.5 ms attack,
ayarlanabilir release ve range. Paneldeki gosterge detektorun gordugu seviyeyi ve threshold'u
gosterir: esigi, calmazken cubugun hemen ustune ayarlayin.

## Delay

`DelayBlock` (`Source/dsp/EchoDelay.*`): stereo echo; Time (20-2000 ms), Feedback (en fazla
%95, feedback yolunda tanh ile sinirli), Mix, Low/High Cut (her tekrar biraz daha koyulasir),
Ping-Pong ve Trails. Sure degisince okuma noktasi hiz sinirli kayar (tape benzeri pitch
kaymasi, tik yok). Kapali ve kuyrugu sonmus delay CPU harcamaz.

**Tempo senkronu:** Sync kapaliyken sure Time knob'u (ms). Sync acikken sure = Division
(1/2, 1/4., 1/4, 1/4T, 1/8., 1/8, 1/8T, 1/16., 1/16) x tempo. Tempo DAW'dan gelir
(`AudioPlayHead`, processBlock'ta okunur); DAW tempo vermiyorsa (Standalone) BPM knob'u
kullanilir. Kullanilmayan knob'lar soluk gorunur. Paneldeki **TAP** dugmesi (en az iki vurus,
son 4 araligin ortalamasi; 2 sn ara ya da %35'ten buyuk degisim yeni seri baslatir) BPM'i,
Sync kapaliysa Time'i da ayarlar. Altindaki yazi kullanilan sureyi ve tempo kaynagini gosterir.
DAW'da tempo degisince sure, knob cevrilmis gibi kayarak yeni degere gider. `TempoTests`.

## EQ

`EqBlock` (`Source/eq/GuitarEq.*`), varsayilan yeri cab'in arkasi. 5 bant, RBJ biquad'lar:
Low Cut (HPF, 20 Hz = pratikte kapali), Low (shelf), Mid (peak, Q ayarli), High (shelf),
High Cut (LPF, 20 kHz = kapali) ve Level. Varsayilan ayar duz. Panelde frekans yaniti egrisi
(`ui/EqCurveView`) DSP ile ayni katsayilardan (`GuitarEq::responseDb`) cizilir; `EqTests`
islenen sesin egriyle ayni oldugunu olcer. Knob'lar 30 ms'de kaymadan yeni ayara gecer.

## Mod (Modulation)

`ModulationBlock` tip secer (`Source/mod/`, `ModulationEffect` interface'i). Secili tipte
kullanilmayan knob'lar panelde soluk ve devre disi gorunur (`EffectBlock::isParameterRelevant`).

**Rotary** (Leslie tipi donen hoparlor): 800 Hz crossover, horn ve drum rotorlari icin Doppler
(kesirli delay) + yon bagli seviye dalgalanmasi, iki mikrofonla stereo, Slow/Fast arasi
ivmelenme (horn hizli, drum agir). Kontroller: Speed, Depth. Rotary'de bilerek Mix yok: dry ile
Doppler'li sesi karistirmak chorus benzeri sondurmeler uretir.

**Chorus** (`ChorusEffect`): sinyalin 4-10 ms arasinda gezen gecikmeli kopyasi dry ile karisir.
Base 7 ms, Depth %100'de +-3 ms; LFO sinus, Rate 0.1-5 Hz. Sol ve sag ayni tampondan, LFO fazlari
90 derece farkli okunur (stereo genislik, mono'da kayip yok). Mix esit guc (equal-power):
%0 dry, %50 klasik chorus, %100 sadece wet (vibrato). Depth ve Mix yumusatilir (tik yok).
`ChorusTests` gecikme egrisini (4.00-10.00 ms, 44.1/48/96 kHz), Rate periyodunu, seviyeyi
(+-1.5 dB) ve tiksiz ayar degisimini olcer. Factory preset: "Clean - Chorus".

Yeni tip: `createModulationEffects()` listesinin SONUNA (tip index'i state'e girer).

## Reverb

`ReverbBlock` tip secer (`Source/reverb/`, `ReverbAlgorithm` interface'i; algoritma sadece wet
uretir, dry/wet, pre-delay, low cut ve trails blokta ortak):

- **Room / Hall:** 8 hatli FDN (Householder geri besleme, hat basina damping ve yavas
  modulasyon) + erken yansimalar. Iki tip ayni algoritmanin farkli boyut/diffusion voicing'i.
- **Vintage:** Dattorro plate tanki (JAES 1997); dar giris bandi ve derin modulasyonla koyu,
  chorus'lu 80'ler donanim reverb karakteri.

Kontroller: Type, Decay (RT60, 0.2-20 sn), Pre-Delay, Tone (kuyrugun tizi), Low Cut, Mix, Trails.
`ReverbTests` RT60'i (Schroeder integrasyonu), stereo korelasyonu ve tipler arasi seviyeyi olcer.

## Cab

`CabBlock` impulse response (IR) ile convolution yapar (`juce::dsp::Convolution`, sifir gecikme).
Varsayilan IR filtrelerden uretilmis basit bir 4x12 taklididir; gercekci ses icin panelden
**IR Yukle...** ile mono bir cab IR'i (WAV/AIFF/FLAC, en fazla 1 sn) secin. Dosya yolu proje
state'ine kaydedilir; dosya tasinirsa dahili IR'a dusulur.
IR'lar yuklenirken kendi sample rate'lerinde normalize edilir (enerji sabit): ayni IR 44.1 ve
96 kHz'de ayni seviyede ve tonda calar.

## Yeni blok eklemek

1. `EffectBlock`'tan turet (`Source/chain/EffectBlock.h`), parametrelerini `addParameters` /
   `attachParameters` ile tanimla.
2. `PluginProcessor.cpp` icindeki `createDefaultBlocks()` listesine ekle. Blok ID'leri state'e
   ve preset'lere girer: yayinlandiktan sonra degistirme. Eski kayit ve preset'lerde yeni blok
   kapali gelir (`StateMigration`).
