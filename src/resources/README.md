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

## Asenkron yükleme ve bellek sayaçları

`mt_asset_acquire_async` dosya okuma ve PNG/JPEG/KTX2 çözmeyi arka plan iş
parçacığında yürütür. `mt_asset_job_poll` beklemeden durumu denetler,
`mt_asset_job_wait` tamamlanmasını bekler ve sonucu ana iş parçacığında
depoya aktarır; aynı yol ve tür zaten yüklüyse mevcut kaynak paylaşılır.
`mt_asset_job_cancel` işi iptal edip geçici belleği bırakır ve depoya yeni
kayıt eklemez. `mt_resources_destroy` açık kalan işleri güvenle iptal edip
sonlandırır. `MtResourceStats` içindeki `current_bytes` ve `peak_bytes`
depodaki etkin ve tepe CPU bellek kullanımını izler. [Asenkron
test](../../tests/async_load.c) için `ctest --test-dir build-files -R
resources.async -V` çalıştır.

## Yeniden adlandırma ve önbellek sorgusu (1.44.0 adayı)

`MtAssetRelocate`, `mt_resources_relocate`, `mt_asset_path` ve
`mt_resources_is_cached` yüklü varlıkların mantıksal yolunu sahip kimliğini
ve piksel verisini bozmadan atomik biçimde taşır (`D8.29`, `10.06`). Çakışan
hedef, boş veya eksik kaynak `MT_ERROR_INVALID_ARGUMENT` ile mevcut yolları
korur. Bozuk yenilemede önceki pikseller korunur (`D8.30`, `10.07`); silinen
kaynağın son sahibi bırakıldığında önbellek girdisi ve bellek sayacı
sıfırlanır (`D8.31`, `10.08`).
