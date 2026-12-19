# resources · Paylaşılan varlıklar

`MATHOT_FILES=ON` ile [depo](../../include/mathot/resources.h) etkinleşir.
[VFS](../filesystem/README.md) depodan uzun yaşar. Uygulama aynı iş
parçacığında her sahip için ayrı kimlik alır. Aynı yol ve türde ikinci
istek mevcut içeriği paylaşır. Kimlik kopyalamak yeni sahip oluşturmaz.

```c
MtAsset asset;
if (mt_asset_acquire(resources, "images/red.png", MT_ASSET_IMAGE, &asset)
    == MT_SUCCESS) {
  const MtImage *image = mt_asset_image(resources, asset);
  /* image ve pikseller ödünçtür. */
  mt_asset_release(resources, asset);
}
```

İkili içerik sahip yaşadığı sürece değişmez. Görsellerin kaynağı ve
çözülmüş RGBA8 verisi depoda tutulur. PNG, JPEG ve sıkıştırılmamış RGBA8
(`VK_FORMAT_R8G8B8A8_UNORM` / `VK_FORMAT_R8G8B8A8_SRGB`) 2D KTX2 dosyaları
`MT_ASSET_IMAGE` ile tek arayüzden yüklenir. Desteklenmeyen KTX2 biçimi veya
süpersıkıştırma `MT_ERROR_UNSUPPORTED`, bozuk/kesilmiş başlık ve sınır dışı
veriler `MT_ERROR_IO` döndürür. Geliştirmede uygulama
`mt_resources_refresh` çağırarak açık görselleri yeniden okur.
Yalnız değişen içerik çözülür. Bozuk veya eksik dosyada yol günlüğe
yazılır ve önceki pikseller korunur. Başarılı değişimden sonra görünümü
yeniden al. Arka planda çalışan dosya izleyici yoktur.

Son sahip bırakılınca CPU verisi silinir. [GPU dokusu](../renderer/README.md)
oluşturma sırasında ayrı kopya alır. Çizimdeki kopya GPU çitiyle korunur.
Yenilemede yeni dokuyu başarıyla oluşturduktan sonra eskisini bırak.
Yalnızca uygulamaya ait güvenilen varlıkları kullan.

[Otomatik test](../../tests/resources.c) için `ctest --test-dir build-files
-R resources -V`. [KTX2 testi](../../tests/ktx2.c) `resources.ktx2` geçerli
sRGB/UNORM KTX2 yüklemeyi, hatalı içerik reddini ve bozuk yenilemede önceki
görüntünün korunmasını doğrular. Grafik ve GPU testleri de açıksa
`resources.pixels` mavi JPEG, bozuk yenilemeden sonra kırmızı PNG ve
onarımdan sonra yeşil PNG renklerini GPU'dan okur.
