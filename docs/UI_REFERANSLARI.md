# Mathot · Görsel inceleme

[Tasarım sistemi](UI_TASARIM_SISTEMI.md) ölçü ve renk kaynağıdır.
Aşağıdaki görseller 27 Aralık 2026 yerel düzenini gösterir. Yeni bir
tasarımın hedefini değerlendirirken eski hataları korumak gerekmez.

## Referansların Mathot'a uygulanması

| İlham | Alınacak ilke | Mathot'ta kontrol |
|---|---|---|
| Unreal Engine | Sahneye alan bırak, içeriği gerektiğinde göster | Alt çekmece kapalı başlar, açılınca tuval ve giriş alanları birlikte güncellenir |
| Godot | Düzenleme araçlarını sahneye yakın tut | Seçim, taşıma, döndürme ve ölçekleme tek grupta anlaşılır, kısayollar korunur |
| PlayCanvas | Nesne ağacı ile özellikler arasındaki ilişkiyi görünür kıl | Sol seçim sağdaki başlık ve değerlerle eşleşir, dar alanda etiketler okunur |

Bunlar tasarım ilkeleri. Üçüncü taraf görselleri ve ikonları depoya dahil
edilmedi. Mevcut görünüm için gerçek Mathot çıktıları aşağıda.

### 1360 × 824

![Geniş pencerede seçim ve hizalama](ui/align-zorder-1360x824.png)

### 960 × 660

![Dar pencerede seçim ve hizalama](ui/align-zorder-960x660.png)

## Değişiklikte karşılaştır

- Aynı sahneyi iki boyutta aç. Üst sıra, tuval, ayırıcılar ve alt şeridi
  karşılaştır. Çekmece açık ve kapalıyken en küçük panel genişliğini dene.
- Normal araçlar çerçevesiz kalır. Üzerine gelme, klavye odağı, etkin,
  devre dışı ve seçili durumlarını ayrı incele. Dekoratif kutu ekleme.
- Bölüm başlıklarını etiketlerden ayır. Sayısal alanları hizala, çizgi
  ikonlarını aynı ölçekte tut. Ok simgesi yerine ASCII harf kullanma.
- Çizim sırasını Inspector açıkken orada, kapalıyken Outliner altında
  kontrol et. Bir eylemi aynı anda iki yerde gösterme.
- Metin taşması, yanlış tıklama bölgesi, gizlenen odak veya eksik varlık
  görürsen konumu ve tekrar adımını yaz. Görseli incelemeden geçti deme.
- [Test komutuyla](KABUL_KRITERLERI.md) yeni bir geçici dizine çıktı al.
  Kalıcı örnekleri yalnız incelenmiş bir tasarım değişikliğinde yenile.
