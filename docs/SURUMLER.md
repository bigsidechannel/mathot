# mathot sürümleri

Sürüm kaynağı [VERSION](../VERSION), geçmiş [CHANGELOG.md](../CHANGELOG.md)
dosyasıdır. Motorun sürümü oyun sürümünden bağımsızdır.

| Örnek | Ne zaman? |
|---|---|
| 0.1.0-design.1 | İlk belgelenmiş tasarım. Kütüphane yok. |
| 0.1.0-design.2 | Uygulama öncesi önemli yeni tasarım aşaması gerekirse |
| 0.1.0-dev.1 | İlk derlenebilir çekirdek ve bağımsız sürüm örneği |
| 0.1.0 | İlk kilometre taşı, hata yönetimi ve iki platformun doğrulaması tamamlandığında |
| 0.1.1 | Mevcut sözleşmeyi koruyan hata düzeltmesi |
| 0.2.0 | Yeni işlev veya 0.x döneminde uyumsuz arayüz değişikliği |
| 1.0.0 | Belgelenmiş genel API için geriye uyumluluk taahhüdü |

[1.x sözleşmesine](API.md) göre uyumsuz API değişikliği ana sayıyı, geriye uyumlu özellik
orta sayıyı, düzeltme son sayıyı artırır. En yüksek etkili değişiklik
belirleyicidir. Uyumsuzluk varsa geçiş örneği ver. Her commit, yazım
düzeltmesi veya biçim değişikliği ayrı sürüm gerektirmez.

## Sürüm çıkarma

1. Değişiklikleri Yayımlanmamış altında biriktir. Kilometre taşında VERSION,
   [tüketici sürümü](../examples/consumer/CMakeLists.txt) ve günlük
   başlığını birlikte güncelle. Neden bu artışın seçildiğini,
   hangi ortamların doğrulandığını ve açık sınırlamaları yaz.
2. Aday etiketi denetle. Örneğin `python3 scripts/belge-kontrol.py v0.1.0-design.1`.
3. Main üzerindeki ilgili commit'in kontrolleri geçince aynı commit'e
   açıklamalı v etiketi oluştur. Yalnız bu etiketi gönder. Uzak hedefini
   doğrula, yayımlanmış etiketleri taşıma. Tasarım etiketini çalıştırılabilir
   sürüm olarak tanıtma.

## Güncel durum

[`VERSION`](../VERSION) ve [bağımsız tüketicinin istediği sürüm](../examples/consumer/CMakeLists.txt)
`2.0.0` değerindedir. [Dalga 10](DALGA_KUYRUGU.md) geriye uyumlu
eklemeleri 2.1 için toplar. D10.5'in `MtProcGen2D` arayüzü mevcut
işlevleri değiştirmez. `.mtmap` isteğe bağlı bir sahne ekidir. Sürüm
etiketi ve yayın için ayrıca kullanıcı onayı gerekir.

## 1.x döneminden kayıtlar

`VERSION` ve [tüketici sürümü](../examples/consumer/CMakeLists.txt)
`1.43.0` olarak kalır. `#159` Aşama 1 (Etkileşimli 2D Gizmo ve Camera
Bounds), `#160` (Panel ayırıcıları ve temiz Content Drawer), `#161`
(çoklu seçim ve çizim sırası), Obsidian Dark yenilemesi ve temel mimari düzenlemesi `1.44.0`
orta sürüm adayı olarak `Yayımlanmamış` altında birikmektedir (geriye
uyumlu yeni 2D editör özelliği, 1.x C23 genel API ve dosya biçimleri
korundu).

Onaylı `v1.43.0` sürümünün `VERSION` ve [tüketici
sürümü](../examples/consumer/CMakeLists.txt) `1.43.0` oldu. Yayın engeli
`#158` (Windows GPU CI `52088674565`: `--test-anim-save` adım 8)
`save_current` kayıt koruması korunarak
[studyo-windows.cmd](../scripts/studyo-windows.cmd) içinde `anim-save`
ve `anim-reload` adımlarının `%run%\anim` alt dizininde (loglar `%run%`
altında) çalıştırılmasıyla yerelde düzeltildi. Yayın engeli
`#157` (Windows GPU CI `52088355883`: `frame_perf_test.c` içinde
`<psapi.h>`/`<windows.h>` sırası) yerelde `<windows.h>` önce alınarak
düzeltildi (`CMakeLists.txt` gerekmedi); `bash scripts/windows-gpu.sh`
(`240/240`, `mathot-windows-gpu.zip` SHA256
`b711884d24c4b864ad128a18ae9bad19b4d6b69a0cca0075006f6f17b6a3cdbe`),
`build` `44/44` ve `build-gpu` `46/46` geçti. `VERSION` `1.43.0` korundu.
CI ve paket doğrulama sonuçları [GitHub Release](https://github.com/melihbaha/mathot/releases/tag/v1.43.0)
kaydında izlenir.
`#141` (`fd526ec`,
CI `51975432038` `8/8` geçti — ASan HTTP indirme hatası sonrası tekrar),
`#145` (`feddf3e`), `#146` (uygulama `2b5ac66`, biçim `7b1bd57`, son CI
`51980151076` `8/8` geçti), `#147` (`81d5e08`, CI `52016720604` `8/8`
geçti), `#148` (`a1cf303`, CI `52020243940` `8/8` geçti), `#149`
(`33c1e70`, CI `52023362263` `8/8` geçti) ve `#150` (`2c97667`, CI
`52025466484` `8/8` geçti) uzak depoda kapatıldı. `#96` açıktır;
[`#151`](https://github.com/melihbaha/mathot/issues/151) kapalıdır;
`#151` (editör seçme/çoğaltma/silme, katman/düğüm/oynatma korumaları,
negatif/off-grid Snap ve çoklu göreli düzen ergonomisi ile
[ergonomy_test.c](../tests/studio/ergonomy_test.c) /
[studyo-ergonomi.py](../tools/mathot_cli.py) testleri) yerel şef kabul doğrulaması ve `2f1d63c` CI `52027680445` `8/8` geçti.
[`#152`](https://github.com/melihbaha/mathot/issues/152) (temiz 2D
projeden PNG + Atlas animasyon, WAV ve kuralla bağımsız oyun teslimi
otomatik zinciri: [delivery_test.c](../tests/studio/delivery_test.c),
[player.c](../apps/player/player.c) birleşik argüman/ses kanıtı ve
[studyo-teslim.py](../scripts/studyo-teslim.py)) `ac1ed45` ile CI
`52080512115` `8/8` geçti (ilk Windows Release HTTP indirme hatası
retry ile geçti) ve uzak depoda kapatıldı.
[`#153`](https://github.com/melihbaha/mathot/issues/153) (Linux
ASan/UBSan/LSan 13 GPU testi kök neden kanıtı, dar
[cmake/lsan.supp](../cmake/lsan.supp) +
[tests/lsan_nodelete.c](../tests/lsan_nodelete.c) /
[cmake/Sanitizer.cmake](../cmake/Sanitizer.cmake) yapılandırması ve kalan
C23 derleyici uyarılarının temizlenmesi) `df37624` ile CI `52082119805`
`8/8` geçti ve uzak depoda kapatıldı.
[`#155`](https://github.com/melihbaha/mathot/issues/155) (çok nesneli
ve çok animasyonlu 2D sahnede editör/oyuncu kare başı tahsis, draw ve süre
ölçümü; kalıcı doku tanımlayıcı kümesi, O(1) doku tablosu, sürekli eşlenmiş
örnek arabelleği, toplu çizim gönderimi ve O(1) klip erişimi) `573e9a6`
ile CI `52084829257` `8/8` geçti ve uzak depoda kapatıldı (son şef
tekrarında `73/73` release X11, `44/44` çekirdek, NVIDIA ve Mesa
`llvmpipe` ASan/UBSan/LSan `67/67`, `PAE=0`; Wayland `minimize` timeout
ve bir geçici kodsuz açılış hatası X11 yeniden çalıştırmada geçti).
[`#156`](https://github.com/melihbaha/mathot/issues/156) (`097fc4b`,
CI `52085492457` `8/8`) ve
[`#154`](https://github.com/melihbaha/mathot/issues/154) (`ccaff60`,
CI `52087807994` `8/8`, `Rules` sekmesi `+10 Score` `1 px` kırpma; son
görseller: `/tmp/mathot-154-shots/rules-1360x824.png` ve
`/tmp/mathot-154-shots/rules-960x660.png`) uzak depoda kapatıldı;
`#96` (insan katılımcısı / fiziksel Windows GPU ve hoparlör sınanmadı)
açık kayıttır.
`#138`, `#141–#144` ve `#146–#155` birikimi `CHANGELOG.md` içinde
`1.43.0 — 2026-12-27` başlığına taşındı (`Yayımlanmamış` boş bırakıldı).
**Sürüm gerekçesi:** `#154` kapanışı ve yayın onayı sonrası en yüksek
etkili değişiklik geriye uyumlu yeni 2D editör/animasyon/tasarım
sistemi/teslim doğrulaması/performans işlevleri olduğundan 1.x
politikasına göre orta sürüm (`1.43.0`) artırıldı. Sıradaki iş:
Beklemede — yayın sonrası `#96` içinde iki sahneli temiz kurulumdan
ilk kez kullanan gerçek dış katılımcıyla üretim deneyine öncelik
önerisi, kullanıcı kararı.
Fiziksel Windows GPU/hoparlör sınanmadı; 1.x C23 API İngilizce, Doxygen
Türkçe korunur. 26 Aralık 2026 [vizyon kararı](ROADMAP.md) (`c136794`,
CI `51976269777` `8/8`, senkron temiz),
[`#145`](https://github.com/melihbaha/mathot/issues/145)
Seçenek 3 onayı / `#146`–`#147` faz ayrımı ile 27 Aralık 2026
`#148`–`#151` Obsidian Dark tasarım sistemi ve profesyonel 2D editör
arayüz/ergonomi kararları belgelenmiştir; eski tarihsel/koşullu 3B/ECS
önerilerinin onay durumu ve kanıtları korunur.
