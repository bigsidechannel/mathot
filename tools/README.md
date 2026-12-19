# Paketleme aracı

[pack.py](pack.py) Python 3.9 veya üstünün standart kütüphanesiyle
bir klasörü [mathot .pak v1](../docs/PAK.md) dosyasına dönüştürür.
Motorun çalışma zamanında Python gerekmez.

Depo kökünde geçerli bir derleme diziniyle

```sh
python3 tools/pack.py tests/fixtures build/media.pak
./build/mathot_media tests/fixtures build/media.pak
```

Çıktı kaynak ağacının dışında, mevcut bir dizinde yeni bir dosya olmalı.
Kaynak altında sembolik bağlantı kullanma. Araç alt dizinlerdeki normal
dosyaları, gizli olanlar dahil, olduğu gibi alır. Yalnız dağıtacağın
dosyaları seç ve paketleme sırasında değiştirme. Zaman damgaları ve
boş klasörler saklanmaz. Geçersiz girdide hata koduyla çıkar.

[Örnek](../examples/media.c) için `MATHOT_GRAPHICS`, `MATHOT_FILES`,
`MATHOT_AUDIO` ve `MATHOT_BUILD_EXAMPLES` açık olmalı. Aynı görsel
iki sahip arasında paylaşılır. İki kökten alınan Vulkan çıktısı ve
aygıtsız FLAC karışımı karşılaştırılır. Otomatik test için
`MATHOT_GPU_TESTS=ON` ile `ctest --test-dir build -R example.media -V`
çalıştır. [Üretici ve okuyucu testi](../tests/package.py) grafik olmadan
`ctest --test-dir build -R filesystem.package -V` ile çalışır.
