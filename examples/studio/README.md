# mathot 2D editörü

[1.36.0 sürümünden](https://github.com/bigsidechannel/mathot/releases/tag/v1.36.0)
`mathot-1.36.0-Apps-Linux-x86_64.tar.gz` arşivini yazılabilir bir dizine
aç. Fedora x86-64 üzerinde SDL3 3.4.22 ve Vulkan 1.3 ile sınandı.
`editor-data` dizinini ikilinin yanında tut. `./editor.sh` aynı dizinde
çalışır. Küçük ekran için `./editor.sh --compact` kullan.

![Gün batımı sahnesi](../../docs/editor.png)

[960 × 660 görünümü](../../docs/editor-compact.png) · [1.35.0 görünümü](../../docs/editor-before.png)

## İlk sahnen

1. Gezgin'i tuvalde sürükle. Ağacın göz simgesi nesneyi gizler.
   Özelliklerde ada tıklayıp düzenle ve Enter'a bas. Sayıları yatay
   sürükle. Shift daha küçük adımlara geçer.
2. Dosya yöneticisinden bir PNG veya WAV bırak. Editör dosyayı
   `assets/` altına kopyalar. Aynı adlı dosyayı korur. Alt rafta
   Görsel veya Ses'i seç. WAV kartına tıklayınca ses çalar.
3. Görseli tuvale sürükleyerek yeni bir nesne oluştur. Mevcut bir
   nesnenin görselini değiştirmek için kartı sağ panele bırak.
   Eksik görseller pembe kutuyla, bozuk dosyalar kırmızıyla gösterilir.
   Dışarıda taşınan dosyalar için uygulamayı yeniden aç, L ile yükle,
   görseli yeniden bağla ve S ile kaydet.
4. Oynat'a bas. Oklarla robotları hareket ettir. Durdurunca tasarım
   geri gelir. Bu örnek hareket ve puan önizlemesi fizik içermez.

| Tuş | İşlem |
|---|---|
| Sağ sürükleme, tekerlek, F | Kaydır, imleçte yakınlaş, kamerayı sıfırla |
| 1, 2, 3 ve G | Seç, karo çiz, çarpışma alanı çiz ve hizalamayı değiştir |
| N, Delete, Z, Y | Nesne ekle, sil, geri al, yinele |
| Boşluk, B | Oynat veya durdur, puan kuralı ekle |
| S, L, E | Kaydet, diskten aç, varlık listesini yaz |

## Kayıt ve sınırlar

Her açılışta örnek sahne gelir. Var olan kaydı değiştirmeden önce L ile
aç. Çıkışta otomatik kayıt yoktur. `editor_scene.mtscene` yalnız nesneleri
saklar. Dosyayı taşırken `assets/` dizinini de taşı. Karo ve kurallar
oturuma özeldir. E bağımsız bir oyun üretmez. Raf altı hazır görsel
dahil 64 öğe alır. WAV önizlenebilir. Sahneye ses bağlama henüz yoktur.

[Uygulama](../editor.c) SDL olaylarını işler. [Çizim](view.c) Vulkan
üzerinde panel ve tuvali oluşturur. [Kütüphane](library.c) açılışta
çalışma dizinindeki dosyaları tarar. Proje kökünü seçmek için o dizinde
`mathot-editor` ikilisini doğrudan çalıştır. Bu sürüm `.mtproj` seçmez.

Grafik etkin derlemede aşağıdaki kontroller seçim, sürükleme, geri alma,
önizleme ve geçici projede gerçek dosya çözme, filtre, sanal ses aygıtı,
eksik bağlantıyı düzeltme ve kayıt turunu sınar.

```sh
build-gpu/mathot-editor --test
python3 scripts/studyo-kontrol.py build-gpu/mathot-editor
```
