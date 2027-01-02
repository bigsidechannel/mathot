# Bağımsız C23 tüketicisi

Arşivi aç. Kökünde `include`, `lib` ve `share` dizinlerini bulacaksın.
Aşağıdaki komutlarda `SDK` yerine açılan kökün mutlak yolunu yaz.

```sh
cmake -S "SDK/share/mathot/consumer" -B build-client -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang "-Dmathot_DIR=SDK/lib/cmake/mathot"
cmake --build build-client
ctest --test-dir build-client --output-on-failure
```

Linux GCC arşivinde `clang` yerine `gcc` kullan. Windows x64 için Windows
SDK ve Visual Studio C++ araçları bulunan Clang ortamında çalıştır.
Örnek yalnız genel başlığı kullanır. Bir [iş kuyruğu](../../src/jobs/README.md)
oluşturur ve kuyruğu yok ederken bekleyen işin tamamlandığını denetler.
Kamera dönüşümünü, `MtKey` ve çoklu aygıt eylem bağlamayı, özel/gömülü font
API'sini ve grafikli derlemede `MtWindowConfig`/`MtEvent` sözleşmesini sınar.
Tam sürüm eşleşmezse yapılandırma veya çalışma testi başarısız olur. Dosya
desteğiyle isteğe bağlı tek argüman olarak test paketini alır. Paket içinde
`images/red.png` ve ses açıksa `audio/tone.flac` bulunmalı. Kaynak ağacına
ve GPU'ya ihtiyaç duymaz.
