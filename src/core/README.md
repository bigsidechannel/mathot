# core · Sürüm bilgisi

[Genel başlıktaki](../../include/mathot/mathot.h) `mt_version()` işlevi
bağlanan statik kütüphanenin tam sürümünü döndürür. Başlatmaya, pencereye
veya GPU'ya ihtiyaç duymaz. Dönen metin program ömrü boyunca geçerlidir.
Çağıran metni değiştirmez veya serbest bırakmaz. Hata dönüşü yoktur.

CMake [VERSION](../../VERSION) değiştiğinde yapılandırmayı yeniler. Sürüm
yalnızca mathot_core hedefinin derlemesine girer. Tüketiciye özel bir
derleme tanımı aktarılmaz.

[Kullanım örneği](../../examples/version.c) sürümü terminale yazar.
[CTest testi](../../tests/version.c) dönen metni sürüm kaydıyla karşılaştırır.
Derlemeden sonra depo kökünde `ctest --test-dir build -R version --output-on-failure`
çalıştır. Hata kodları ve günlük sistemi ayrı bir işte ele alınacak.
