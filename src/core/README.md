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
çalıştır.

## Hata ve günlük

[Genel günlük başlığı](../../include/mathot/log.h) ana başlıktan gelir.
Başarı MT_SUCCESS değeridir. Geçersiz argüman, yetersiz bellek, G/Ç, destek ve iç
hatalar için ayrı kodlar vardır. `mt_result_name` statik metin döndürür.

```c
MtLogger logger = mt_logger_default();
logger.minimum = MT_LOG_INFO;
MT_LOG(&logger, MT_LOG_INFO, "app", "start", "Uygulama hazır.");
```

Hatayı ilk belirleyen işlev `return MT_FAIL(...);` kullanır. Çağıran
aynı sonucu doğrudan döndürür. Aynı mesajla oluşan bağımsız hatalar
ayrı kaydedilir. MT_SUCCESS ile MT_FAIL çağrısı çıktı üretmez. Eşik
veya alıcı değişse de hata kodu korunur.

Önem sırası TRACE, DEBUG, INFO, WARN, ERROR, FATAL şeklindedir. NDEBUG
tanımlı derlemede varsayılan eşik WARN, diğerlerinde TRACE olur. FATAL
uygulamayı kendiliğinden sonlandırmaz. Varsayılan alıcı stderr'e modül,
işlem, dosya adı, satır ve mesajı yazar. Mesaj düz metindir.

Günlük işaretçisi NULL ise varsayılan yapılandırma kullanılır. Yapıdaki
sink alanı NULL ise çıktı kapanır. Özel alıcı çağıranın iş parçacığında
çalışır. Olayı saklamak için gerekli metinleri çağrı bitmeden kopyala.
user verisini çağıran yönetir. Paylaşılan alıcının eşzamanlamasını sağla.

[Örnek](../../examples/log.c) ses donanımı kullanmadan değer denetler.
[Test](../../tests/log.c) iki katmandan geçen hatayı, filtreleri, altı
seviyeyi ve tekrarlanan bağımsız hataları sınar. Çalıştırmak için
`ctest --test-dir build -R log --output-on-failure` kullan.

## 0.1.0 doğrulaması

Linux GCC ve Windows Clang ile Debug ve Release derlemelerinde core.version,
core.log, example.version ve example.log testleri geçti. Linux'ta ASan
ve UBSan ayrı çalıştırıldı. [Profil komutları](../../docs/KALITE.md)
ve [CI sonuçları](https://github.com/bigsidechannel/mathot/actions/workflows/check.yml)
üzerinden aynı testler izlenebilir.

## Kurulu kütüphane

[Dağıtım denetimi](../../docs/DAGITIM.md) CMake'in seçtiği tam sürümle
`mt_version()` sonucunu ayrı bir C23 projesinde karşılaştırır.
[Örnek](../../examples/consumer/main.c) genel başlığı ve kurulu hedefi
kullanır. Sürüm değiştiğinde [örneğin sabitlediği değeri](../../examples/consumer/CMakeLists.txt)
ve [VERSION](../../VERSION) dosyasını birlikte güncelle.
