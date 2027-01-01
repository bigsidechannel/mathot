# Mathot 2.0 RC · Windows Testleri ve Son Kabul Kılavuzu (`#96`)

2.0 kapsamındaki geliştirme ve otomatik kontroller tamamlandığında aday commit sabitlenir. Sanal makine sonuçları, eski fiziksel donanım ölçümleri ve ilk kullanıcı gözlemleri ayrı kaydedilir. Hatalar giderildikten sonra etkilenen kontroller yeni adayda tekrarlanır. Sürüm yayını ayrı bir karardır.

## 1 Ocak 2027 · D14.1 Windows DLL testi

`fa4086f` için LLVM MinGW x64 ve SDL 3.4.22 ile [yükleyici testi](../tests/studio/reload_library.c) ve dört [DLL](../tests/studio/reload_fixture.c) derlendi. Windows 10 IoT Enterprise LTSC 2021 sanal makinesinde eski v1 tablosu, geçersiz v2 adayından sonra çalışmaya devam etme, alan sırası değişimi ve varsayılan değerler geçti (`MATHOT_DLL_TEST_EXIT=0`). Bu hedefli deney GPU, ses ve fiziksel kumanda ölçmez.

## 31 Aralık 2026 · Windows sanal makinesi

Güncel Windows denemeleri sanal makinede yapılır. Sanal aygıt ve gerçek donanım sonuçları farklı ölçümlerdir. Donanım gözlemleri geliştirme için bekleme koşulu değildir.

[Windows paketleri](https://github.com/melihbaha/mathot/actions/runs/53000793566) içindeki `COMMIT` dosyaları `408a808e094461ab00ecb6bc023b6b6e053f6bf0` ile eşleşti. Windows 10.0.19044.7943, Mesa llvmpipe 26.3.2 ve Vulkan 1.4.363 ile yapılan denemede şu sonuçlar alındı.

| Deneme | Sonuç |
|---|---|
| `gpu-test.cmd --batch` | 14/15 geçti. `renderer.device --hardware` yazılım aygıtını reddetti. CTest çıkış kodu 8. |
| `studyo-windows.cmd` | `WINDOWS_PROJECT_OK`, dört kare karşılaştırması, iki sahne, yeniden açma ve taşınan oyun paketi geçti. Sanal ses kullanıldı. |
| `--test-script-palette`, `--test-hub`, `--test-map-import` | 1360×824 ve 960×660 boyutlarında geçti. |
| `--test-map-reopen` ve Player | Kaynak harita taşındıktan sonra iki boyutta Studio, proje ve `.pak` durum dosyaları aynıydı. Player’ın iki PNG çıktısı bayt bayt eşleşti. |

Günlüklerin SHA-256 değerleri

- `gpu-result.txt` — `7135f9c0692f7cd2489619247a3a471d91ac88a55d61bffd2d2c249e2be91099`
- `gpu-details.txt` — `14dea4ccfd80551949884fbd4918251eaf5ac922cb722cc388283e06175cead7`

## 30 Aralık 2026 · Fiziksel GPU kabulü

`13.09` geçti. [Windows x64 paketinin](https://github.com/melihbaha/mathot/actions/runs/52796189768)
`083c850a8120ebfa245958b62ed616c9bf0bb6c7` sürümü, Windows 10.0.26300.10251
üzerinde tümleşik Intel Graphics ile çalıştı. Vulkan 1.4.323, Intel 101.7092,
Clang 23.1.8 UCRT. İki rapordaki 15 test adı, süreleri ve sonuçları eşleşti.
CTest çıkış kodu 0, toplam süre 12,37 saniye. `renderer.render_target`
ortam ışığı ve kare hedefte dairesel ışık kontrollerini geçti. Geçersiz girdi,
eksik veya bozuk dosya ve çizim bütçesi günlükleri olumsuz testlerden geliyor.

Raporların SHA-256 özetleri

- `gpu-result.txt` — `42a5be188aa759c913d6d86650f879f8833cf08cfbf1ae7b6ffef5225b3ac07a`
- `gpu-details.txt` — `ea6e871fce23e53cbc7361512a4301390edd0c9f67ef50186ce20370b3802607`

Aynı adayda yalnızca B, C ve D bölümleri kaldı. `example.media` fiziksel ses
duyulduğunu kanıtlamaz. İlk kullanıcı deneyi öncesinde katılımcıya örnek
projeleri göstermeyin. Yeni adayda etkilenen kontrolleri yineleyin.

## 1. İndirilecek Paketler (GitHub Actions)

Aday commit için başarılı **Windows x64 Vulkan test paketi** koşusundan iki arşivi ayrı boş klasörlere açın. İki COMMIT dosyası aday kimliğiyle aynı olmalıdır.

1. `mathot-windows-gpu.zip` (fiziksel Vulkan GPU + 2D ışık shader + bellek ayırıcı doğrulama paketi)
2. `mathot-windows-studio.zip` (`mathot-editor.exe`, `mathot-player.exe`, fikstürler ve `studyo-windows.cmd`)

## 2. Adım Adım Test Akışı

### A. Fiziksel Windows GPU Doğrulaması (`13.09`)
1. `mathot-windows-gpu` klasöründe `gpu-test.cmd` dosyasını çalıştırın.
2. Oluşan `gpu-result.txt` dosyasında:
   - Gerçek GPU adının (`NVIDIA`, `AMD` veya `Intel`, `llvmpipe` değil) göründüğünü,
   - Tüm GPU testlerinin hatasız geçtiğini doğrulayın.
3. `gpu-result.txt` dosyasını saklayın.

### B. Fiziksel Windows Hoparlörü ve Canlı Ses Aygıtı Değişimi (`08.07`, `08.08`)
1. `mathot-windows-studio` klasöründe `mathot-editor.exe` uygulamasını açın.
2. Bir ses dosyası (`.wav`) ekleyip **Play** kipinde sesi fiziksel hoparlörden duyduğunuzu doğrulayın (`08.07`).
3. Oyun çalışırken Windows ses çıkışını başka bir aygıta (ör. hoparlör ↔ kulaklık) geçirin; sesin çökmeden yeni aygıttan devam ettiğini doğrulayın (`08.08`).

### C. Fiziksel Oyun Kumandası ile Menü (`09.07`)
1. Windows makineye fiziksel bir oyun kumandası (Xbox / DualSense / XInput) bağlayın.
2. Studio klasöründe `kumanda-test.cmd` çalıştırın. Geçici klasörde örnek menü projesi oluşturulur ve Player açılır.
3. Yön tuşlarıyla yukarı ve aşağı ilerleyin. Odak değişimini izleyin, Ayarlar seçeneğini alttaki yüz düğmesiyle (Xbox A) onaylayın. Sonucu kaydedin. Onay etkisi gözlenemiyorsa geçti saymayın.
4. `studyo-windows.cmd` otomatik kontrollerde sanal ses kullanır. Fiziksel ses ve kumanda için yukarıdaki adımları ayrı uygulayın.

### D. İlk Kullanıcı İki Sahneli Oyun Akışı ve Taşınan Paket (`12.09`, `12.10`, `13.10`)
1. Projeyi daha önce kullanmamış bir katılımcı:
   - Kendi PNG görseli ve WAV sesiyle 2 sahneli küçük bir oyun oluşturur (`12.09`).
   - İlk takıldığı/tereddüt ettiği adımı not alır (`12.10`).
   - Oyunu dışa aktarıp oluşan paketi başka bir bilgisayarda paketteki `oyna.bat` ile çalıştırır (`13.10`).

## 3. Geri Gönderilecek Kanıtlar

Raporu aday commit kimliğiyle birlikte saklayın. Paylaşmadan önce kişisel bilgileri çıkarın.

1. `gpu-result.txt` (hata varsa `gpu-details.txt`)
2. 7 kriter için kısa `OK / HATA / DENENMEDİ` notu (varsa ekran görüntüsü veya hata mesajı)
3. `12.10` ilk takılan adım notu
