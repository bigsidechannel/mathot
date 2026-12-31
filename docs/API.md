# Mathot C23 API rehberi

Bağımsız bir C uygulamasında [motor kitaplığını](../include/mathot/mathot.h) kullanın. Studio’nun yüklediği oyun modülleri için [C23 oyun SDK’sı](C23_SDK_VSCODE_TR.md) yeterlidir. İki arayüzün başlangıç noktaları farklıdır.

## Mathot 2.0 ile bir CMake projesi bağlama

SDK’yı bir Release derlemesinden kurun. Uygulamanızın `CMAKE_PREFIX_PATH` değerine bu kurulumun dizinini verin. `my_game` hedefini tanımladıktan sonra şu satırları ekleyin.

```cmake
find_package(mathot 2.0 CONFIG REQUIRED)
target_link_libraries(my_game PRIVATE mathot::mathot)
```

[Örnek uygulama](../examples/consumer/README.md) kurulu paketin nasıl kullanıldığını gösterir. Bağlanan sürümü `mt_version()` ile öğrenebilirsiniz. Mathot 2.0, 2D oyunlara odaklanır. 1.x projesinden geçiyorsanız [sürüm notlarında](../CHANGELOG.md) kaldırılan 3B işlevleri ve birleştirilen başlıkları inceleyin.

## 1.x kaynak uyumluluğu

1.0.0 ile C23 kaynak uyumluluğu taahhüdü başlar. Aynı modüller ve
desteklenen derleme ayarlarıyla çalışan bir 1.x tüketicisi daha yeni
bir 1.x sürümünde kaynak değişikliği gerektirmeden derlenebilmelidir.

### Kapsam

- `include/mathot` altındaki belgelenmiş işlevler, türler, sabitler,
  yapı alanları ve `mathot::mathot` CMake hedefi kapsamdadır. İsteğe bağlı
  modülleri hedefin sunduğu `MATHOT_HAS_*` tanımlarıyla denetle.
- 1.x içinde mevcut adlar kaldırılmaz. İmzalar, alan türleri, enum
  değerleri, belgelenmiş sonuç ve hata anlamları, sahiplik ve nesne
  ömrü kuralları korunur. Geriye uyumlu eklemeler orta sürümü, sözleşmeye
  uygun hata düzeltmeleri yama sürümünü artırır. Uyumsuz değişiklik yeni
  ana sürüm ve geçiş açıklaması gerektirir.
- Statik kitaplık için ikili uyumluluk (ABI) garanti edilmez. Başlıkları
  ve kitaplığı aynı paketten alıp tüm tüketicileri yeniden derle.
  İç başlıklar, SDL ve Vulkan uygulama ayrıntıları kapsam dışındadır.
  `.pak` biçiminin kendi sürümü vardır.

### Geçiş ve doğrulama

Belirli bir sürüm için `find_package(mathot 1.0.0 EXACT CONFIG REQUIRED)`,
uyumlu 1.x güncellemelerini kabul etmek için
`find_package(mathot 1.0 CONFIG REQUIRED)` kullan. İkinci durumda
`mt_version()` kurulu gerçek sürümü verir. Eski derleme önbelleğini
kullanma. 0.x için genel bir uyumluluk garantisi yoktur.

Git geçmişini içeren depoda dosya ve ses açık Release derlemesinden
sonra aşağıdaki komutu çalıştır. Windows'ta `python` ve `--cc clang` kullan.

```sh
python3 scripts/tuketici-kontrol.py build-release --cc gcc --migration
```

Denetim arşivi ayrı bir köke açar. Asgari sürüm 1.0 kabul edilmeli, 0.9
reddedilmelidir. 0.5.0, 0.7.0, 0.8.0, 0.9.0 ve 1.0.0–1.42.0 örneklerinde
eski EXACT isteği reddedilir. Yalnızca CMake sürüm sabitlemesi güncellenir.
Aynı C kaynağı yeniden derlenir, sürüm testi ve paketli PNG ile FLAC
okumaları çalıştırılır. Aynı C kodunu paylaşan örnekler vardır. Bu test
genel API'nin tüm çağrılarını veya fiziksel Windows GPU'sunu doğrulamaz.


## 1.0.0 sonuç kodu karşılaştırması

`--migration` seçeneği 1.0.0 kaydından (`242722f`) günlük, matematik ve
girdi kaynaklarını ve başlıklarını geçici bir dizine alır. Aynı
[C23 tüketicisini](../tests/compat/results.c) önce o kaynaklarla, sonra
CPack arşivinden çıkarılan güncel başlık ve kütüphaneyle derler.
Eski sürümün özgün `tests/log.c` dosyasını da güncel paketle çalıştırır.

İki çalışmanın 19 satırlık çıktıları eşleşmelidir. Altı sonuç sabiti ve
bilinmeyen kodun adı, geçersiz vektör ve giriş değerleri, dolu bağ ve
olay tabloları, zaman sırası, aynı tuşu tekrar bağlama ve hatadan sonra
işleme devam etme sınanır. İşlem, sayısal değer ve ad ayrı kaydedilir.
Tanı iletisinin dosya ve satır numarası karşılaştırmaya girmez.
Geçmiş eksikse veya çıktılar farklıysa önceki teslim arşivi korunur.
Yalnız geçerli ağacın davranışı için `core.results` CTest testi yeterlidir.
