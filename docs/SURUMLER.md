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

Sürüm `1.42.0` yayımlanmamış birikim olarak kalır: `#141` (`fd526ec`,
CI `51975432038` `8/8` geçti — ASan HTTP indirme hatası sonrası tekrar),
`#145` (`feddf3e`), `#146` (uygulama `2b5ac66`, biçim `7b1bd57`, son CI
`51980151076` `8/8` geçti), `#147` (`81d5e08`, CI `52016720604` `8/8`
geçti), `#148` (`a1cf303`, CI `52020243940` `8/8` geçti), `#149`
(`33c1e70`, CI `52023362263` `8/8` geçti) ve `#150` (`2c97667`, CI
`52025466484` `8/8` geçti) uzak depoda kapatıldı. `#96` açıktır;
[`#151`](https://github.com/bigsidechannel/mathot/issues/151) kapalıdır;
`#151` (editör seçme/çoğaltma/silme, katman/düğüm/oynatma korumaları,
negatif/off-grid Snap ve çoklu göreli düzen ergonomisi ile
[ergonomy_test.c](../examples/studio/ergonomy_test.c) /
[studyo-ergonomi.py](../scripts/studyo-ergonomi.py) testleri) yerel şef kabul doğrulaması ve `2f1d63c` CI `52027680445` `8/8` geçti.
[`#152`](https://github.com/bigsidechannel/mathot/issues/152) (temiz 2D
projeden PNG + Atlas animasyon, WAV ve kuralla bağımsız oyun teslimi
otomatik zinciri: [delivery_test.c](../examples/studio/delivery_test.c),
[player.c](../examples/player.c) birleşik argüman/ses kanıtı ve
[studyo-teslim.py](../scripts/studyo-teslim.py)) `ac1ed45` ile CI
`52080512115` `8/8` geçti ve uzak depoda kapatıldı.
[`#153`](https://github.com/bigsidechannel/mathot/issues/153) (Linux
ASan/UBSan/LSan 13 GPU testi kök neden kanıtı, dar
[cmake/lsan.supp](../cmake/lsan.supp) +
[tests/lsan_nodelete.c](../tests/lsan_nodelete.c) /
[cmake/Sanitizer.cmake](../cmake/Sanitizer.cmake) yapılandırması ve kalan
C23 derleyici uyarılarının temizlenmesi) `df37624` ile CI `52082119805`
`8/8` geçti ve uzak depoda kapatıldı.
[`#155`](https://github.com/bigsidechannel/mathot/issues/155) (çok nesneli
ve çok animasyonlu 2D sahnede editör/oyuncu kare başı tahsis, draw ve süre
ölçümü; kalıcı doku tanımlayıcı kümesi, O(1) doku tablosu, sürekli eşlenmiş
örnek arabelleği, toplu çizim gönderimi ve O(1) klip erişimi) yerel
doğrulamadan (`PAE=0`, NVIDIA + `llvmpipe`, ASan/UBSan/LSan `67/67`) geçti,
commit/push ve CI bekliyor.
`#138`, `#141–#144`, `#146–#153` ve `#155` birikimi `CHANGELOG.md` içinde
**Yayımlanmamış** altındadır. **Sürüm gerekçesi:** her değişiklik ayrı
sürüm gerektirmediği, kullanıcı onayı
olmadan `1.43.0` artışı yapılmayacağı ve 1.x C23 sözleşmesini bozan
hiçbir değişiklik olmadığı için bu adımda `VERSION` `1.42.0` olarak
korundu; birikim yayımlandığında en yüksek etkili değişiklik geriye
uyumlu yeni 2D editör/animasyon özellikleri olduğundan 1.x politikasına
göre orta sürüm (`1.43.0`) artışı gerekir. Fiziksel Windows GPU/hoparlör
sınanmadı; 1.x C23 API İngilizce, Doxygen Türkçe korunur. 26 Aralık 2026
[vizyon kararı](VIZYON.md) (`c136794`, CI `51976269777` `8/8`, senkron
temiz), [`#145`](https://github.com/bigsidechannel/mathot/issues/145)
Seçenek 3 onayı / `#146`–`#147` faz ayrımı ile 27 Aralık 2026
`#148`–`#151` Obsidian Dark tasarım sistemi ve profesyonel 2D editör
arayüz/ergonomi kararları belgelenmiştir.
