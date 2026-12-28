<p align="center">
  <img src="assets/tanitim.svg" alt="LovellDPI: Türkiye'de Discord ve Roblox'a erişim" width="100%">
</p>

<p align="center">
  <a href="https://github.com/b7xr/LovellDPI/releases/latest"><img alt="Sürüm" src="https://img.shields.io/github/v/release/b7xr/LovellDPI?style=for-the-badge&label=S%C3%9CR%C3%9CM&labelColor=1a1a1a&color=ff5a2a"></a>
  <a href="https://github.com/b7xr/LovellDPI/releases"><img alt="İndirme" src="https://img.shields.io/github/downloads/b7xr/LovellDPI/total?style=for-the-badge&label=%C4%B0ND%C4%B0RME&labelColor=1a1a1a&color=2b2b2b"></a>
  <a href="https://github.com/b7xr/LovellDPI/stargazers"><img alt="Yıldız" src="https://img.shields.io/github/stars/b7xr/LovellDPI?style=for-the-badge&label=YILDIZ&labelColor=1a1a1a&color=2b2b2b"></a>
  <a href="LICENSE"><img alt="Lisans" src="https://img.shields.io/badge/L%C4%B0SANS-Apache%202.0-2b2b2b?style=for-the-badge&labelColor=1a1a1a"></a>
</p>

**LovellDPI**, Türkiye'de Discord ve Roblox'a bağlanmanı kolaylaştıran ücretsiz ve açık kaynaklı bir Windows uygulamasıdır. Uzak bir VPN sunucusu kullanmaz. Bağlantıyı kendi bilgisayarında hazırlar ve doğrudan Discord ya da Roblox sunucularına gönderir. Bu yüzden ping'in yükselmez, oyun ve sesli sohbet trafiğin olduğu gibi gider.

## İndir

| Cihazın | İndir | Nasıl kurulur? |
| :---: | :---: | :--- |
| **Windows 10 / 11** (x64) | [**LovellDPI-2.7.0-x64.msi**](https://github.com/b7xr/LovellDPI/releases/latest/download/LovellDPI-2.7.0-x64.msi) | İndir, çift tıkla, **Kur**'a bas. Masaüstündeki LovellDPI'yi aç ve güç düğmesine bas. |

Adım adım anlatım: [Kullanim.txt](Kullanim.txt) · Takıldıysan: [Sorun çözme](#sorun-çözme)

> [!WARNING]
> LovellDPI'yi yalnızca bu sayfadan ([Releases](https://github.com/b7xr/LovellDPI/releases)) indir. Yorumlarda, videolarda veya özel mesajlarda gönderilen dosyaları ve komutları çalıştırma.

> [!NOTE]
> Kurulum dosyası imzasız olduğu için Windows SmartScreen uyarı gösterebilir: **Ek bilgi → Yine de çalıştır**. İndirdiğin dosyanın SHA-256 değerini sürüm notlarındakiyle karşılaştırabilirsin.

<p align="center">
  <img src="assets/ekran.png" alt="LovellDPI paneli" width="85%">
</p>

## Hangi sorunu çözer?

Türkiye'de Roblox'a **Ağustos 2024**'ten, Discord'a **Ekim 2024**'ten beri erişim engeli uygulanıyor. İnternet sağlayıcıları bu engeli, bağlantının ilk paketinde görünen site adını (SNI) okuyan **DPI** (derin paket incelemesi) cihazlarıyla uyguluyor. Sonuçta şunları yaşarsın:

- Discord uygulaması **"Bağlanılıyor…"** ya da güncelleme ekranında takılı kalır, açılmaz.
- discord.com tarayıcıda yüklenmez veya bağlantı sıfırlandı hatası verir.
- Discord'da resimler, videolar ve ekler yüklenmez; sesli kanala girilemez.
- Roblox sitesi açılmaz, **Roblox başlatıcısı** güncelleme indiremez veya oyuna girerken hata verir.
- Roblox'ta giriş doğrulaması (bulmaca) yüklenmez.

LovellDPI bu ilk paketi DPI cihazının okuyamayacağı biçimde böler ve sahte paketlerle şaşırtır. Bağlantının geri kalanı değişmeden, şifreli olarak doğrudan sunucuya gider.

## Özellikler

- **Tek tıkla aç / kapat:** güç düğmesine bas, hizmet arka planda çalışsın. İstersen Windows ile birlikte başlar.
- **En hızlıyı bul:** sekiz bağlantı profilini sırayla dener, senin ağında çalışanlar arasından en düşük ms'yi vereni seçer. İlk kurulumda bunu kendisi yapar.
- **Sadece seçtiğin trafik:** yalnızca Discord, Roblox ve senin eklediğin uygulama ya da siteler etkilenir. Diğer internet trafiğine dokunulmaz.
- **Bağlantı testi ve ping:** Discord ve Roblox sunucularını tek tuşla test eder. Gecikme, jitter ve paket kaybını gösterir.
- **Uygulama ve site ekleme:** başka bir oyunun EXE dosyasını ya da bir siteyi listeye ekleyebilirsin.
- **DNS seçimi:** Windows varsayılanı, Yandex veya Quad9. Ağ kartının ayarları değiştirilmez.
- **Hafif:** hizmet yaklaşık 5 MB bellek kullanır. Panel kapalıyken de çalışır, sistem tepsisine küçülür.

## Sorun çözme

| Sorun | Çözüm |
| :--- | :--- |
| Hizmet açık ama Discord hâlâ açılmıyor | Profiller → **En hızlıyı bul**'a bas. Sonra Discord'u tamamen kapatıp (tepsiden **Çık**) yeniden aç. |
| Discord açılıyor ama resimler veya sesli kanal yüklenmiyor | Uygulamalar ekranında Discord anahtarı açık olsun. Discord'u tepsiden tamamen kapatıp yeniden aç, olmazsa başka bir profil seç. |
| Roblox başlatıcısı açılmıyor | Uygulamalar ekranında **Roblox** anahtarının açık olduğundan emin ol, ardından profili değiştir. |
| Başka bir DPI aracı da kurulu | GoodbyeDPI, zapret veya benzerleri aynı anda çalışırsa çakışır. Hizmetler ekranından onları durdur. |
| Hiçbir profil çalışmıyor | Bağlantı testi → **Raporu kopyala** ile raporu alıp bir [Issue](https://github.com/b7xr/LovellDPI/issues) aç. İnternet sağlayıcını da yaz. |

## Sık sorulanlar

**VPN mi?** Hayır. Trafiğin başka bir ülkeye ya da sunucuya gitmez. IP adresin değişmez.

**Güvenli mi?** Kaynak kodun tamamı bu depoda. Paket kendi bilgisayarında işlenir, hiçbir yere veri gönderilmez. Sürücü olarak imzalı [WinDivert](https://github.com/basil00/WinDivert) kullanılır.

**Nasıl kaldırırım?** Ayarlar → Uygulamalar → **LovellDPI** → Kaldır. Hizmet ve sürücü de silinir.

**Her ağda çalışır mı?** Hayır, garantisi yok. İnternet sağlayıcıları yöntemlerini değiştirebilir. Bu yüzden sekiz farklı profil bulunur.

<details>
<summary><b>Kaynaktan derleme</b></summary>

### Klasör yapısı

| Yol | İçerik |
| --- | --- |
| `src/panel` | Win32 + GDI+ paneli, hizmet denetleyicisi, bağlantı testi ve ping |
| `src/engine` | GoodbyeDPI 0.2.3rc3 tabanlı LovellEngine; Lovell eklemeleri `discord_scope.h`, `lovell_apps.h`, `fake_clienthello.h` |
| `src/tests` | Çevrimdışı testler: denetleyici, kapsam, uygulama eşleştirme, sahte ClientHello |
| `lists` | Discord, Roblox ve birleşik alan listeleri |
| `assets` | Logo, simge, kurulum görselleri |
| `vendor` | WinDivert 2.2 x64 sürücüsü |
| `tools` | Logo üretici (`make_logo.py`) |

### Windows (MSVC + WiX)

Gerekenler: Visual Studio 2022 Build Tools, Windows SDK, MinGW-w64 GCC, WiX 5.0.2 ve WixToolset.UI.wixext 5.0.2.

~~~powershell
.\motor.cmd      # build\LovellEngine.exe
.\build.cmd      # build\LovellDPI.exe
.\build.cmd ctl  # denetleyici testleri
.\Paketle.ps1 -WixExe <wix.exe> -WixUI <WixToolset.UI.wixext.dll>
~~~

`Paketle.ps1` tüm adımları çalıştırır ve `out\LovellDPI-2.7.0-x64.msi` dosyasını üretir.

### Linux veya MinGW

~~~bash
sudo apt-get install mingw-w64
./mingw-build.sh
~~~

Motor, panel ve testler `build/` klasörüne derlenir. Her gönderimde GitHub Actions aynı derlemeyi çalıştırır.

</details>

## Lisans ve teşekkür

LovellDPI, [Apache 2.0](LICENSE) lisansıyla yayımlanır.

- [GoodbyeDPI](https://github.com/ValdikSS/GoodbyeDPI) (Apache 2.0): motorun temeli.
- [WinDivert](https://github.com/basil00/WinDivert) (LGPLv3): paket yakalama sürücüsü.
- [SplitWire-Turkey](https://github.com/cagritaskn/SplitWire-Turkey) (MIT): Türkiye ISS profilleri ve Roblox alan adları için referans.

Özgün lisans metinleri [`licenses`](licenses) klasöründedir. Bu bağımsız araç Discord Inc. veya Roblox Corporation ile ilişkili değildir, onlar tarafından yayımlanmamıştır. Kullanım sorumluluğu kullanıcıya aittir.
