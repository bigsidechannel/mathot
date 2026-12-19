# platform · SDL3 bağlantı denemesi

Modül pencere, zaman ve olayları yönetecek. Şimdilik yalnızca
[sürüm örneği](sdl_version.c) var. Örnek SDL3'e doğrudan bağlanır.
Çekirdek ve genel motor başlıkları SDL3 gerektirmez.

[SDL 3.4.22](../../third_party/README.md) geliştirme paketinin CMake
yapılandırması kurulu olmalı. Depo kökünde çalıştır.

```sh
cmake --preset debug -B build-sdl -DMATHOT_CHECK_SDL=ON
cmake --build build-sdl
ctest --test-dir build-sdl --output-on-failure --no-tests=error
```

Paket bulunamazsa veya sürüm farklıysa yapılandırma durur. Özel kurulumda
ilk komuta `-DSDL3_DIR=...` ile SDL3Config.cmake dizinini ekle.
Paylaşımlı kütüphane çalışma anında erişilebilir olmalı.

`platform.sdl_version` başlık ve çalışma zamanı sürümlerini karşılaştırır.
Fark varsa iki sayısal değeri yazıp başarısız olur. SDL başlatılmaz,
pencere açılmaz ve bırakılacak kaynak oluşmaz.
