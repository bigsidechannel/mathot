# mathot 1.x genel API sözleşmesi

1.0.0 ile C23 kaynak uyumluluğu taahhüdü başlar. Aynı modüller ve
desteklenen derleme ayarlarıyla çalışan bir 1.x tüketicisi daha yeni
bir 1.x sürümünde kaynak değişikliği gerektirmeden derlenebilmelidir.

## Kapsam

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

## Geçiş ve doğrulama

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
reddedilmelidir. 0.5.0, 0.7.0, 0.8.0, 0.9.0 ve 1.0.0 örneklerinin her birinde
eski EXACT isteği reddedilir. Yalnızca CMake sürüm sabitlemesi güncellenir.
Aynı C kaynağı yeniden derlenir, sürüm testi ve paketli PNG ile FLAC
okumaları çalıştırılır. Beş eski örnek aynı C kodunu paylaşır. Bu test
genel API'nin tüm çağrılarını veya fiziksel Windows GPU'sunu doğrulamaz.
