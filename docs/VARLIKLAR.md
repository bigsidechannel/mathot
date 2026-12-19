# Ses, dosyalar ve varlık yönetimi

Bu belge onaylanan tasarımı ve ileride sınanacak davranışları tanımlar.
[Görsel yükleme](../src/resources/README.md) ve klasör desteği hazır. [Ses](../src/audio/README.md) hazır. [Paketleme aracı](../tools/README.md) aynı kaynakları dağıtım için saklar.

## Ses ve görsel biçimleri

Ses katmanı miniaudio kullanır. Oyun, ses efekti ve müzik oynatma
ile ses seviyesini mathot arayüzünden yönetecek. miniaudio türleri
motorun genel C başlıklarına taşınmayacak.

| Kullanım | Biçim | Aşama |
|---|---|---|
| Kısa ses efektleri | WAV | İlk ses desteği |
| Kayıpsız müzik | FLAC | İlk ses desteği |
| Sıkıştırılmış müzik | MP3 | İlk ses desteği |
| Sprite ve arayüz görselleri | PNG | İlk görsel desteği |
| Arka planlar | JPEG | İlk görsel desteği |
| GPU için hazırlanmış dokular | KTX2 | Sıkıştırılmamış 2D RGBA8 uygulandı (#21) |

Biçim seçimi bir içerik talebi değildir. Her oyunun hangi görsel ve
seslere ihtiyaç duyduğu kendi deposunda belirlenir.

## Sanal dosya sistemi ve dağıtım

[Klasör ve TOML desteği](../src/filesystem/README.md) Linux ve Windows
testlerinde aynı mantıksal yolu kullanır. Klasörden okuma eşzamanlıdır.

Oyun bir varlığı örneğin `audio/launch.wav` mantıksal yoluyla ister.
Sanal dosya sistemi (VFS) bu yolu geliştirmede açık klasörlerden,
dağıtımda .pak paketlerinden okur. Oyun, işletim sistemine veya paketin
diskteki yerine göre farklı yollar üretmez. [.pak v1](PAK.md) küçük dosyaları sıkıştırmadan saklar.

## Merkezi varlık yöneticisi

1. Bir istekte varlığın kimliğini bul. Aynı içeriği aynı yükleme ayarlarıyla
   isteyen kullanıcılar çözülmüş kaynağı paylaşır. Bir sesin her oynatımı
   kendi oynatma konumunu korur.
2. Her sahip için referans sayısını artır. Bir sahip kaynağı bıraktığında
   diğer sahipler kaynağı kullanmaya devam edebilir.
3. Son sahip bıraktığında otomatik temizliği başlat. Devam eden ses
   oynatımı veya [çizim kuyruğu ve GPU](GRAFIK.md) kullanımı bitmeden
   ilgili veriyi silme.
4. Geliştirmede değişen dosyayı yeniden yükle. Yeni içerik doğrulanırsa
   kullanıma al. Hata halinde son çalışan içeriği koru ve yolu günlüğe yaz.

Asenkron yükleme ileride ele alınacak. İlk uygulama için iş parçacığı
modeli veya zamanlama stratejisi seçilmedi.

## Kabul örnekleri

- Aynı görseli iki sahne istesin. Tek yükleme yapılsın. İlk sahne kapanınca
  ikincisi çizmeye devam etsin. Son kullanım bitince tek temizleme yapılsın.
- Aynı sesi iki kez başlat. İlkini durdurmak ikincinin konumunu değiştirmesin.
- Bir PNG dosyasını hatalı içerikle değiştir, sonra düzelt. Çalışan görüntü
  hata sırasında korunsun ve düzeltmeden sonra yeniden başlatmadan yenilensin.
- Aynı mantıksal yolu Linux ve Windows'ta klasörden ve paketten aç.
  Dört durumda da aynı varlık okunmalı. Eksik dosyada ilgili yol bildirilmeli.

## #12 · Görsel doğrulaması

Linux Clang ASan ve UBSan ile sahiplik ve yenileme testleri geçti.
Fedora 45 X11 üzerinde RTX 5070 Laptop ve llvmpipe ile mavi, kırmızı,
yeşil kanal denetimleri yapıldı. Geçersiz içerik önceki piksel adresini
korudu ve düzeltme yalnız bir yenileme sayıldı.

## #13 · Ses doğrulaması

Linux GCC Debug aygıtsız 2400 karede doğrusal kazanç 1'den 0,5'e
indirildiğinde RMS değerleri WAV ve FLAC için 0,0884 → 0,0442, MP3
için 0,0839 → 0,0420 oldu. Sistem aygıtı yolunda ses düzeyi 0 iken üç
biçim de başlatılıp doğal olarak bitti. İşitsel değerlendirme yapılmadı.

## #21 · KTX2, asenkron yükleme ve bellek doğrulaması

20 Aralık 2026, Fedora 45 GCC Debug, Clang ASan ve Clang UBSan üzerinde
[KTX2 testi](../tests/ktx2.c) ve [asenkron yükleme testi](../tests/async_load.c)
17/17 geçti. `VK_FORMAT_R8G8B8A8_SRGB` (2 mip seviyeli) ve
`VK_FORMAT_R8G8B8A8_UNORM` 2D KTX2 yükleme, kesilmiş başlık, desteklenmeyen
biçim/süpersıkıştırma, geçersiz derinlik, taşan ofset reddi ve bozuk
yenilemede önceki görüntünün korunması doğrulandı.

Asenkron yolda `mt_asset_acquire_async`, `mt_asset_job_poll`,
`mt_asset_job_wait`, `mt_asset_job_cancel`, hatalı/eksik dosya reddi ve
açık iş varken depo kapanışı ASan/UBSan altında sızıntısız geçti.
Aynı 16 × 12 `images/red.png` piksel verisi üzerinde Fedora 45 GCC Debug
ölçümünde PNG senkron 50 µs / tepe 867 B, PNG asenkron 31 µs / tepe 867 B,
sıkıştırmasız KTX2 asenkron 145 µs (iş parçacığı başlatma dahil) / tepe
1640 B (sıkıştırmasız 872 B kaynak + 768 B RGBA8) ölçüldü; tüm sahipler
bırakılınca `current_bytes` sıfırlandı.
