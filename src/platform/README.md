# platform · SDL3 denemeleri

[Sürüm](sdl_version.c) ve [pencere](sdl_window.c) örnekleri SDL3'e
doğrudan bağlanır. Çekirdek ve genel motor başlıkları SDL3 gerektirmez.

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

## Pencere ömrü

Masaüstünde `./build-sdl/mathot_sdl_window` çalıştır. Örnek 640 × 480
pencere oluşturur, olayları bir kez toplar ve hemen pencereyi yok eder.
Pencere ekranda fark edilmeyecek kadar kısa süre açık kalabilir.
Sürekli olay döngüsü ve boyut değiştirme henüz yok.

Örnek SDL'nin sahibidir. Video başlatılamazsa veya pencere oluşturulamazsa
SDL hata metnini yazıp başarısız döner. Her yolda `SDL_Quit` çağırır ve
`SDL_WasInit(0)` ile etkin alt sistem kalmadığını doğrular.

- `platform.sdl_window` ekransız ortamda `dummy` sürücüsünü kullanır.
- `platform.sdl_init_failure` bulunmayan bir video sürücüsü seçer.
  Başlatma hatasını, kapanış mesajını ve 1 çıkış kodunu birlikte denetler.
