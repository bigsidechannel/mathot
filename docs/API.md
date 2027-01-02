# Mathot C23 API rehberi

Bağımsız bir C uygulamasında [motor kitaplığını](../include/mathot/mathot.h) kullanın. Studio’nun yüklediği oyun modülleri için [C23 oyun SDK’sı](C23_SDK_VSCODE_TR.md) yeterlidir. İki arayüzün başlangıç noktaları farklıdır.

## Mathot 2.0 ile bir CMake projesi bağlama

SDK’yı bir Release derlemesinden kurun. Uygulamanızın `CMAKE_PREFIX_PATH` değerine bu kurulumun dizinini verin. `my_game` hedefini tanımladıktan sonra şu satırları ekleyin.

```cmake
find_package(mathot 2.0 CONFIG REQUIRED)
target_link_libraries(my_game PRIVATE mathot::mathot)
```

[Örnek uygulama](../examples/consumer/README.md) kurulu paketin nasıl kullanıldığını gösterir. Bağlanan sürümü `mt_version()` ile öğrenebilirsiniz. Mathot 2.0, 2D oyunlara odaklanır. 1.x projesinden geçiyorsanız [sürüm notlarında](../CHANGELOG.md) kaldırılan 3B işlevleri ve birleştirilen başlıkları inceleyin.

## Pencere, çoklu aygıt girdi ve özel font API'si (2.0+)

- **Pencere ve olaylar (`include/mathot/window.h`):** `MtWindowConfig` sıfırdan başlatılan eski kurulumu koruyarak `fullscreen`, `vsync` (`MtVsyncMode`: `MT_VSYNC_DEFAULT`, `ON`, `OFF`, `MAILBOX`, `ADAPTIVE`), `high_dpi`, `min_width`/`min_height` ve RGBA8 `icon` seçeneklerini destekler. `MtEvent` önceki olay değerlerini (`MT_EVENT_CLOSE`..`MT_EVENT_KEY_UP`, `0..5`) dondurarak fare hareketi/düğme/tekerlek, UTF-8 metin girişi (`mt_window_set_text_input`) ve gamepad bağlanma/çıkma/düğme/eksen olaylarını ekler; `mt_input_push_window_event()` olayları doğrudan `MtInput` eylem eşleyicisine aktarır.
- **Okunabilir tuşlar ve çoklu aygıt bağlama (`include/mathot/input.h`):** `MtKey` tüm SDL3/USB HID tarama kodlarıyla `mt_key_from_scancode()` / `mt_key_to_scancode()` üzerinden gidiş-dönüş eşleşir (ham `uint32_t` `mt_input_bind`/`push` işlevleri geriye uyumluluk için korunur ve `@deprecated` olarak belgelenir). `mt_input_bind_action()`, `mt_input_unbind_action()`, `mt_input_rebind_action()` ve `mt_input_list_bindings()` ile tek bir eyleme klavye (`mt_binding_key`), fare düğmesi (`mt_binding_mouse`), gamepad düğmesi (`mt_binding_gamepad_button`) ve eşikli/yönlü gamepad ekseni (`mt_binding_gamepad_axis`) birlikte bağlanabilir.
- **Özel TrueType font ve gömülü yedek (`include/mathot/ui.h`):** Grafikli (`MATHOT_HAS_GRAPHICS`) derlemelerde `mt_font_load_file()` ve `mt_font_load_memory()` (en fazla `MT_FONT_MAX_BYTES` = 32 MiB, `MT_FONT_MAX_PIXEL_HEIGHT` = 256 px) sıkı SFNT doğrulamasıyla `.ttf` yükler; `mt_font_metrics()`, `mt_font_measure()`, `mt_font_has_glyph()`, `mt_ui_draw_text()` ve `mt_ui_draw_text_wrapped()` raf-paketli glif önbelleğiyle çizer. `font == NULL` gömülü 5×11 fonta yedeklenir. Grafiksiz (`MATHOT_GRAPHICS=OFF`) derlemede tüm `mt_font_*` işlevleri çıktıyı değiştirmeden `MT_ERROR_UNSUPPORTED` (`mt_font_has_glyph` `false`) döner; başsız ölçüm için `mt_ui_text_measure()` / `mt_ui_text_wrap()` kullanılır.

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

Denetim arşivi ayrı bir köke açar. Asgari sürüm 2.0 kabul edilmeli, 0.9
reddedilmelidir. 0.5.0, 0.7.0, 0.8.0, 0.9.0 ve 1.0.0–1.42.0 örneklerinde
eski EXACT isteği reddedilir, yalnız CMake sürüm sabitlemesi güncellenerek
eski C kaynağı derlenir. Özgün 2.0.0 tüketicisi (`v2.0.0`) ise aynı sürümde
hem `CMakeLists.txt` hem `main.c` tek bayt değiştirilmeden derlenip çalışır.
Ayrıca `tests/compat/abi_compat.c` eski ve yeni pencere, girdi ile font API
sözleşmelerini kurulu paket üzerinde doğrular. Bu test genel API'nin tüm
çağrılarını veya fiziksel Windows GPU'sunu doğrulamaz.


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
