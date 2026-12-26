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
geçti) ve `#148` (`a1cf303`, CI `52020243940` `8/8` geçti) uzak depoda
kapatıldı. `#96` ve
[`#149`](https://github.com/bigsidechannel/mathot/issues/149) açıktır;
`#149` Adım 2 (ince menü, tek araç çubuğu, viewport yüzer kapsülü,
Outliner ağacı, açılır kapanır kartlı Inspector ve `File`/`Tools`
menülerine taşınan dışa aktarım,
[UI_TASARIM_SISTEMI.md](UI_TASARIM_SISTEMI.md)) yerel uygulaması
tamamlandı, geniş kabul doğrulaması şef tarafından yapılacaktır. `#138`,
`#141–#144`, `#146–#148` ve `#149` Adım 2 birikimi `CHANGELOG.md`
içinde **Yayımlanmamış** altındadır. **Sürüm gerekçesi:** her değişiklik
ayrı sürüm gerektirmediği, `#149` henüz tamamlanıp CI'dan geçmediği ve
1.x C23 sözleşmesini bozan hiçbir değişiklik olmadığı için bu adımda
`VERSION` `1.42.0` olarak korundu; birikim yayımlandığında en yüksek
etkili değişiklik geriye uyumlu yeni 2D editör/animasyon özellikleri
olduğundan 1.x politikasına göre orta sürüm (`1.43.0`) artışı gerekir.
Fiziksel Windows GPU/hoparlör sınanmadı; 1.x C23 API İngilizce, Doxygen
Türkçe korunur. 26 Aralık 2026 [vizyon kararı](VIZYON.md) (`c136794`, CI
`51976269777` `8/8`, senkron temiz),
[`#145`](https://github.com/bigsidechannel/mathot/issues/145) Seçenek 3
onayı / `#146`–`#147` faz ayrımı ile 27 Aralık 2026 `#148`–`#149`
Obsidian Dark tasarım sistemi ve kabuk kararları belgelenmiştir.
