# filesystem · Mantıksal dosya yolları ve ayarlar

`-DMATHOT_FILES=ON` ile [VFS ve ayar arayüzünü](../../include/mathot/files.h)
derle. [tomlc17](../../third_party/README.md) yalnızca modülün içinde kullanılır.

```c
MtVfs *files = NULL;
MtSettings *settings = NULL;
if (mt_vfs_open("tests/fixtures", &files) == MT_SUCCESS) {
  if (mt_settings_load(files, "config/app.toml", &settings) == MT_SUCCESS) {
    MtValue width;
    mt_settings_get(settings, "window.width", MT_INTEGER, &width);
    mt_settings_destroy(settings);
  }
  mt_vfs_close(files);
}
```

Kök uygulamanın seçtiği güvenilir yerel klasördür. Mantıksal yollar
UTF-8 ve `/` kullanır. Boş bileşen, nokta dizinleri, ters bölü, iki nokta
ve denetim karakterleri reddedilir. Büyük ve küçük harfleri dosyayla
aynı yaz. Sembolik bağlantılar işletim sistemi tarafından izlenir.
Kök, güvenilmeyen dosyalar için bir erişim sınırı sağlamaz.

`mt_vfs_read` içeriği çağırana kopyalar. Sonuna eklenen sıfır boyuta
dahil değildir. `mt_blob_free` ile bırak. Ayarlar bağımsız yaşar.
TOML metni ayar nesnesindeki ödünç bellektedir. Eksik dosyada yol,
sözdizimi hatasında dosya ve ayrıştırıcı tanısı, alan hatasında dosya
ve anahtar günlükte yer alır. Başarısız işlemler çıktıyı değiştirmez.

[Test](../../tests/files.c) için depo kökünde çalıştır.

```sh
cmake --preset debug -B build-files -DMATHOT_FILES=ON
cmake --build build-files
ctest --test-dir build-files -R filesystem -V
```

## Paketten okuma

Klasör açma satırında `mt_vfs_open_package("media.pak", &files)`
kullanmak yeterlidir. Aynı kökle ayarlar ve varlık deposu çalışır.
Paketi kapatmadan önce depoyu bırak. [Paket biçimi](../../docs/PAK.md)
ve [üretim komutları](../../tools/README.md) belgelendi.
[Test](../../tests/package.c) boş dosyayı, UTF-8 yolu, eksik paket
tanısını, bozuk kayıtları ve iki kaynağın bayt eşitliğini denetler.
