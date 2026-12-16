# Coilroom

**Bilgisayarınız için ücretsiz gitar amfisi ve efektleri.** Gitarınızı ses kartına takın,
Coilroom'u açın ve çalın: amfiler, pedallar, kabinler, chorus, delay, reverb ve tuner tek bir
pencerede. Abonelik yok, reklam yok, hesap açmak yok. Sonsuza kadar ücretsiz.

[English](README.md) · [Yapay zekâdan ton isteyin](docs/PRESET_PROMPT.md) ·
[Paylaşılan sesler](presets/README.md) · [Geliştiriciler için](CONTRIBUTING.md)

> Coilroom henüz genç (sürüm 0.1) ve Windows'ta çalışıyor. Şimdiden iyi çalıyor, özenle test
> ediliyor ve gelişmeye devam ediyor.

## İçinden görüntüler

<p align="center"><img src="docs/screenshots/amp.jpg" alt="Amfi paneli ve pedal zinciri" width="820"></p>

<table>
  <tr>
    <td align="center" width="50%"><img src="docs/screenshots/ai.jpg" alt="Sesi tarif et, preset’i yapay zekâ yazsın"><br><sub>Sesi tarif et, preset’i yapay zekâ yazsın</sub></td>
    <td align="center" width="50%"><img src="docs/screenshots/eq.jpg" alt="Canlı frekans eğrisiyle EQ"><br><sub>Canlı frekans eğrisiyle EQ</sub></td>
  </tr>
  <tr>
    <td align="center" width="50%"><img src="docs/screenshots/reverb.jpg" alt="Room, Hall ve Vintage reverb"><br><sub>Room, Hall ve Vintage reverb</sub></td>
    <td align="center" width="50%"><img src="docs/screenshots/delay.jpg" alt="Tap tempo’lu delay"><br><sub>Tap tempo’lu delay</sub></td>
  </tr>
</table>

<p align="center"><img src="docs/screenshots/tuner.jpg" alt="Dahili tuner" width="410"><br><sub>Dahili tuner</sub></p>

## İçinde neler var

- **Amfiler:** Clean, Blues, Crunch ve Metal.
- **Pedallar:** Fuzz (Face ve Muff), Overdrive, Distortion ve Boost.
- **Kabin:** dördü yerleşik hoparlör kabini; üçü gerçek, mikrofonla kaydedilmiş bir 1x12
  (impulse response'lar Zach Weeks ve Darwin's Cat'ten, bkz. [CREDITS.md](CREDITS.md)) ya da
  kendi kabin dosyalarınız.
- Tonunuzu şekillendiren **EQ**; ne yaptığınızı gösteren bir eğriyle.
- **Chorus** ve **Rotary** (orglardaki dönen hoparlörün dalgalanan sesi).
- Şarkının temposunu takip edebilen, **TAP** düğmeli **Delay**.
- **Reverb:** Room, Hall ve Vintage.
- **Tuner** ve ani tepe sesleri çıtırdamasın diye yumuşatan bir limiter. (Ses seviyesi sınırı
  değildir: kulaklığınızın sesini makul tutun.)
- **Preset'ler:** hazır sesler, kendi sesleriniz ve bir yapay zekâya kendi cümlelerinizle tarif
  ettiğiniz sesler.

Efektleri sürükleyerek istediğiniz sıraya koyun, her birini tek tıkla açıp kapatın.

## Neye ihtiyacınız var

- Windows 10 ya da 11 yüklü (64-bit) bir bilgisayar.
- Bir **ses kartı** (gitarınızı taktığınız, USB ile bağlanan küçük kutu); tercihen ASIO
  sürücüsüyle. Çoğu ses kartında vardır, üreticinin sitesine bakın. ASIO sürücüsü yoksa ses
  ayarlarında **Windows Audio (Low Latency Mode)** ya da **Windows Audio (Exclusive Mode)**
  seçin; gecikme biraz daha fazla olabilir.
- Ses kartına bağlı kulaklık ya da hoparlör.

## Kurulum

1. [Sürümler sayfasını](https://github.com/kagankurubas/coilroom/releases/latest) açın ve
   **Coilroom-Setup-x.y.z.exe** dosyasını indirin.
2. Çalıştırın. Windows uygulamayı tanımadığını söyleyebilir (Coilroom henüz dijital olarak
   imzalı değil): **Ek bilgi** > **Yine de çalıştır**.
3. Adımları izleyin. Kurulum şunları yapar:
   - **Coilroom** uygulamasını Başlat menüsüne ekler (kutuyu işaretlerseniz masaüstüne de);
   - kayıt programları (Cubase, Reaper, Studio One, ...) için **VST3 plugin**'ini
     `C:\Program Files\Common Files\VST3` içine koyar. Kayıt programınızda yeni plugin'leri
     taratın.

Kaldırmak için: Windows Ayarlar > Uygulamalar > Coilroom > Kaldır. Kendi preset'leriniz
`%APPDATA%\Coilroom` içinde kalır.

Kurulum dosyası istemiyor musunuz? Aynı sayfada sadece plugin'i içeren
**Coilroom-x.y.z-VST3.zip** de var.

## İlk sesiniz (5 dakika)

1. Başlamadan önce kulaklık ya da hoparlör sesini **kısın**.
2. **Coilroom.exe**'yi açın. Sol üstte **Options** > **Audio/MIDI Settings**:
   - Audio device type: **ASIO**, ardından ses kartınızı seçin.
   - Girişlerini ve çıkışlarını açın. Buffer size için **128** iyi bir başlangıç.
3. Ayarları kapatın. Girişin susturulduğunu söyleyen bir çubuk görürseniz **Mute audio input**'u
   kapatın. (Mikrofon ve hoparlör kullanırken feedback'e karşı koruma içindir.)
4. Sol üstte **Gitar girişi**: gitarın takılı olduğu girişi seçin.
5. Sağ üstteki listeden bir ses seçin, ör. **Crunch - Classic Rock**, ve çalın. Sesi yavaşça açın.

Her efekt bir pedal. Pedala tıklayınca ayarları alttaki panelde açılır; sırasını değiştirmek için
sürükleyin. Onay kutusu ya da alttaki yuvarlak basma anahtarı efekti açıp kapatır; pedalın
üzerindeki iki küçük knob en çok kullanılan iki ayarına kısayoldur.

## Sesler ve preset'ler

- **Seçmek:** preset listesini ya da **<** ve **>** düğmelerini kullanın.
- **Kendi sesinizi kaydetmek:** beğenene kadar knob'ları çevirin, **Kaydet**'e basın. Adın
  yanındaki turuncu **\***, bir şeyi değiştirdiğinizi ama henüz kaydetmediğinizi gösterir.
- **Yapay zekâya sormak:** bir sesi kendi cümlelerinizle tarif edin ("70'lerin sıcak blues lead
  sesi", "en sevdiğim şarkının girişi"); Claude ya da ChatGPT gibi bir asistan preset'i sizin
  için yazsın:
  1. Üstteki altın renkli **AI ile ton** düğmesine tıklayın. Kısa bir rehber açılır.
  2. **Prompt'u kopyala**'ya basın, yapay zekâ sohbetine yapıştırın (rehberde Claude ve ChatGPT
     bağlantıları var) ve en sona istediğiniz sesi yazın.
  3. Cevabın tamamını kopyalayın, rehberdeki **Panodan içe aktar**'a basın ve bir ad verin. Bu
     kadar.

  Coilroom yapay zekânın preset'inde bir hata bulursa size söyler ve bir **Kopyala** düğmesi
  sunar: bunu yapay zekâya yapıştırıp düzeltmesini isteyin. Daha fazla ipucu (İngilizce):
  [docs/PRESET_PROMPT.md](docs/PRESET_PROMPT.md).
- En iyi seslerinizi başkalarıyla **paylaşın** ya da onlarınkini deneyin:
  [paylaşılan sesler](presets/README.md).
- **Ayak kontrolcüsü:** Coilroom, MIDI Program Change mesajı aldığında preset değiştirir
  (program 0 listedeki ilk preset'tir).

## Cubase, Reaper ve diğer programlarda kayıt

1. Önce Coilroom uygulamasını kapatın: ASIO sürücüsünü aynı anda tek program kullanabilir.
2. Gitar girişinizi kaydeden bir **audio track** açın (**mono** track en kolayı).
3. O track'e insert efekti olarak **Coilroom**'u ekleyin.
4. Kendinizi duymak için track'in **monitor** düğmesini, kaydetmek için **record** düğmesini açın.

Bilmekte fayda var:

- Kayıt programınız gitarın **temiz** halini kaydeder, Coilroom sesi çalarken ekler. Bu bir
  avantaj: kayıttan sonra sesi değiştirebilirsiniz. Farklı bölümlere farklı ses vermek için her
  bölümü kendi Coilroom'u olan ayrı bir track'e koyun.
- Kaydı dinlerken track'in **monitor** düğmesini kapatın; yoksa kaydı değil canlı girişi
  duyarsınız.
- **Stereo** track mi kullanıyorsunuz? Coilroom'daki **Gitar girişi**'ni gitarın bağlı olduğu
  girişe ayarlayın.

## Bir sorun mu var?

| Sorun | Şunu deneyin |
|---|---|
| Hiç ses yok | Çalarken soldaki giriş göstergesi hareket ediyor mu? Etmiyorsa: **Mute audio input** kapalı mı, **Gitar girişi**'nde doğru giriş seçili mi? Göstergeler hareket ediyor ama ses yoksa: **Audio/MIDI Settings**'teki çıkışlara bakın. |
| Pencere çok büyük ya da çok küçük | Kenarından ya da köşesinden sürükleyin: her şey birlikte ölçeklenir. Coilroom boyutu hatırlar. |
| Efektlerle birlikte temiz gitar da duyuyorum | Ses kartınızın **direct monitoring** özelliği açık. Kapatın (ses kartındaki bir düğme ya da knob, veya kontrol yazılımı). |
| Çıtırtı, tık ya da kesilmeler | Sağdaki çıkış göstergesi kırmızı yanıyor mu? **OUTPUT**'u kısın. Çıkmıyorsa buffer size'ı yükseltin (128, sonra 256) ve diğer programları kapatın. |
| Çalmakla duymak arasında gecikme var | Buffer size'ı düşürün (64 ya da 128) ve "Windows Audio" yerine ASIO sürücüsünü kullanın. |
| Cubase/Reaper'daki kaydım temiz çıkıyor | Coilroom track'te insert olarak durmalı; yukarıdaki kayıt bölümüne bakın. |
| Windows uygulamayı tanımadığını söylüyor | Coilroom henüz dijital olarak imzalı değil: **Ek bilgi** > **Yine de çalıştır**. |

Hâlâ takıldınız mı? Bir [issue açın](https://github.com/kagankurubas/coilroom/issues);
ses kartınızı, buffer size'ı ve ne gördüğünüzü yazın. Sorularınızı da bekliyoruz.

## Bu proje hakkında

Coilroom bir tutku projesi: bir gitarist tarafından, gitaristler için yapılıyor. Amaç, hiçbir
ücreti olmayan, kullanımı kolay ve iyi sesli bir gitar sistemi. Hep ücretsiz ve açık kaynak
kalacak.

Sırada neler var: bir web sitesi, güçsüz bilgisayarlar için hafif bir
mod, daha fazla hoparlör kabini, sesinizle çalışan bir talkbox, yapay zekâya sesi doğrudan
Coilroom'un içinden tarif etmek, İngilizce arayüz ve Mac ve Linux sürümleri.

Yardım etmek ister misiniz? Preset paylaşmak, sorun bildirmek ve fikir önermek de katkıdır;
programlama bilmenize gerek yok. Geliştiriciler: [CONTRIBUTING.md](CONTRIBUTING.md) ve
[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) (İngilizce).

## Lisans

Coilroom, [GNU AGPL v3](LICENSE) lisanslı özgür bir yazılımdır. Müziğinizde ve sahnede dahil her
şey için kullanabilirsiniz. Programın değiştirilmiş bir sürümünü paylaşırsanız kaynak kodunu da
paylaşmanız gerekir. Yerleşik kabin sesleri başka kişilere ait ve kendi Creative Commons
lisanslarıyla geliyor: [CREDITS.md](CREDITS.md). Üçüncü taraf bileşenler ve markalar için:
[CONTRIBUTING.md](CONTRIBUTING.md#license-and-third-party-components).
