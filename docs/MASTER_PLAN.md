# Mathot · Ana plan

[Görev haritası](MODUL_HARITASI.md) · [Bağımlılıklar](BAGIMLILIKLAR.md) · [Teknik borçlar](TEKNIK_BORCLAR.md)

**Başarı ölçüsü** İlk kez kullanan biri boş projede kendi görselini ve sesini
içe aktarır, iki sahne kurar, hareket ve teması bağlar, hatayı bulur,
kaydedip yeniden açar. Linux ve Windows için paket oluşturur. Başka bir
makinede editör olmadan aynı davranışı görür. C23 kullanan geliştirici
aynı verilerle çalışabilir. [Ürün ilkeleri](VIZYON.md)

## Yeni oturum

1. [Çalışma kurallarını](../AGENTS.md) ve [sıradaki işi](DURUM.md) oku.
   İlk bölüm güncel devirdir. Altındaki geçmiş kayıtlar yeni görev değildir.
2. Yerel değişiklikleri, dalı, son commit'leri ve canlı iş kaydını karşılaştır.
   Fark varsa hangi kanıtın hangi sürüme ait olduğunu yaz. Kapanmış işi
   tekrarlama. Erişemediğin sonucu doğrulanmamış bırak.
3. Kullanıcıya tek bir sonuç öner. Dosya sınırını, kabul deneyini ve
   bağımlılıkları açıkla. [Komutlar](../komutlar/README.md) ile devam edilebilir.

## Geliştirme sırası

Aşağıdaki özet [13 hedefin](2D_MOTOR_YOL_HARITASI.md) kullanıcıya nasıl
yansıyacağını gösterir. Uygulama sırasını [yol haritası](YOL_HARITASI.md),
işin ayrıntılarını [editör hedefleri](EDITOR_HEDEFLERI.md) belirler.
Bir modülün varlığı görsel iş akışının bittiği anlamına gelmez.

| Alan | Kullanıcının yapabilmesi gereken işlem | Kanıt |
|---|---|---|
| Güvenilir düzenleme | Seç, grupla, hizala, sırala ve geri al | Yeniden açınca sıra ve konum korunur, player aynı sonucu çizer |
| Çarpışma ve tekrar kullanım | Şekli sahnede düzenle, prefab örneğini değiştir ve sıfırla, sahne değiştir | Temas eşliği, tek geri alma, kaydedilmemiş değişiklik koruması |
| Görsel dünya ve fizik | Katman, kamera, ışık ve harita düzenle, çarpışmayı izle | Piksel, kare süresi ve sabit adım deneyleri |
| Hareket, ses ve girdi | Zaman çizelgesinde klip kur, olaya ses bağla, oyun menüsünü yönet | Kaydetme, zaman eşliği, klavye ve gamepad deneyi |
| Varlıklar ve davranış | Kaynağı taşı, tekrar içe aktar, kurala bağla, hatadan nesneye git | Kimlikler ve bağlantılar korunur, tanı doğru nesneye gider |
| Teslim | Performansı incele ve bağımsız paket çıkar | Temiz makinede iki platformda editörsüz çalıştırma |

Çok tür kanıt sonuçları [kanıt oyunları](KANIT_OYUNLARI.md) belgesindedir. Paketleme ve uyumluluk matrisi [paket ve uyumluluk](PAKET_UYUMLULUK.md) belgesindedir.

Her alanda [mimari](MIMARI.md), [görsel kurallar](UI_TASARIM_SISTEMI.md)
ve [kabul listesi](KABUL_KRITERLERI.md) geçerli. Yeni 3B araçlar kapsam
dışında. [Uzun vadeli seçenekler](UZUN_VADELI_PLAN.md) onaylı görev sayılmaz.

## Oturum kapanışı

[DURUM.md](DURUM.md) içinde tek bir güncel iş tut. İlk satır bağlantı veya
`Beklemede — gerekçe` olmalı. Hemen altına tarih, yerel değişiklikler,
son kanıt, doğrulanamayan noktalar, bekleyen izin ve sıradaki somut işlemi
yaz. Eski sonucu yeni derlemeye mal etme. Değişen kararı kendi belgesinde
güncelle. İş numarasını, sürümü ve test sayılarını komutlara kopyalama.
