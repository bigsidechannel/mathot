# mathot .pak v1

[Klasör](../src/filesystem/README.md) ve paket aynı mantıksal yolları
kullanır. Geliştirmede dosya yenileme için klasörü seç. Dağıtımda
[üreticinin](../tools/README.md) hazırladığı tek dosyayı aç.

## Disk düzeni

İşaretsiz 32 bit sayılarda en düşük anlamlı bayt önce gelir (little-endian).
Ek hizalama veya sıkıştırma yoktur. Dosya en fazla 2.147.483.647 bayttır.

| Konum | Uzunluk | İçerik |
|---|---|---|
| 0 | 8 | Onaltılık `4d 54 48 50 41 4b 00 01` (MTHPAK, sıfır ve sürüm) |
| 8 | 4 | Kayıt sayısı, sıfır olabilir |
| 12 ve sonrası | Değişken | Aşağıdaki kayıtlardan belirtilen sayı kadar |

| Her kayıtta sıra | Bayt | İçerik |
|---|---|---|
| 1 | 4 | Yol uzunluğu N, sonlandırıcı hariç, N > 0 |
| 2 | 4 | Veri uzunluğu M, M ≥ 0 |
| 3 | N | UTF-8 mantıksal yol, içinde sıfır yok |
| 4 | 1 | Sıfır |
| 5 | M | Dosyanın değişmemiş içeriği |

Yollar UTF-8 baytlarına göre kesin artan sıradadır. Harf büyüklüğü
önemlidir, Unicode normalleştirmesi yapılmaz. Ayraç `/` karakteridir.
Boş bileşenler, `.`, `..`, ters bölü, iki nokta, ASCII denetim karakterleri,
yinelenen yollar, kesilmiş kayıtlar ve son kayıttan sonra ek veri geçersizdir.

## Okuma ve ömür

`mt_vfs_open_package` paketi belleğe alıp bir kez doğrular ve dizin kurar.
`mt_vfs_read` ikili arama yapar ve bağımsız kopya döndürür. Özgün dosya
değişse de açık kök aynı içeriği sunar. Yeni paketi görmek için depoyu
ve kökü bırakıp yeniden aç. Yalnız güvenilen paketleri kullan. Bellek
bütçesine dosyanın tamamını, dizini ve çözülmüş varlıkları dahil et.
Eksik veya geçersiz paket `MT_ERROR_IO` ve dosya yoluyla bildirilir.
Biçim sürümü içerik bütünlüğü garantisi sağlamaz.

## #14 · Doğrulama

[Test](../tests/package.py) aynı klasörden üretilen iki arşivi, sekiz
mantıksal dosyayı ve 16 bozuk paket örneğini denetler. Eksik paketin
adı ve açma hatası günlükte aranır. Linux GCC Debug ve Clang ASan,
UBSan derlemelerinde dosya ve ses testleri 11/11 geçti.

Fedora 45 X11 üzerinde [örnek](../examples/media.c) hem RTX 5070 Laptop
(Debug ve Release) hem llvmpipe (Debug) ile 320×200 RGBA ve 2.400 stereo
PCM karesini eşit buldu. Her yapılandırmada 26/26 test geçti. Vulkan
doğrulama ve eşzamanlama denetiminde uyarı veya hata görülmedi.
