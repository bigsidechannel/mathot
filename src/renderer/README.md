# renderer · Vulkan 1.3

Tek pencere ve tek bekleyen kare için [genel C23 arayüzü](../../include/mathot/renderer.h).
[Örnek](../../examples/clear.c) yalnızca mathot başlığını kullanır.
[SDL3](../../third_party/README.md), Vulkan 1.3 başlıkları ve yükleyicisi
gerekir. SDL ve Vulkan türleri genel arayüze çıkmaz.

```sh
cmake --preset debug -B build-gfx -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON -DMATHOT_CHECK_SDL=ON
cmake --build build-gfx
SDL_VIDEO_DRIVER=x11 VK_INSTANCE_LAYERS=VK_LAYER_KHRONOS_validation VK_LAYER_VALIDATE_SYNC=1 ctest --test-dir build-gfx -V
./build-gfx/mathot_clear
```

## Ömür ve hata yolları

Ana iş parçacığında önce pencereyi sonra çiziciyi oluştur. Olayları
`mt_window_poll` ile işle. `mt_renderer_present` doğrusal RGBA renk alır.
Küçültmede, sıfır boyutta veya görüntü hazır olmadığında sayaç ilerlemez.
Geri açmada ve piksel boyutu değişiminde GPU boşaldıktan sonra sunum
zinciri yeniden kurulur. Görüntü başına bir sunum semaforu ayrılır.
Çizici GPU işini bekleyip kendi kaynaklarını bırakır. En son pencereyi bırak.

Vulkan 1.3, dynamicRendering, synchronization2, VK_KHR_swapchain,
grafik ve sunumu birlikte destekleyen kuyruk ve sRGB RGBA8 veya BGRA8
yüzey gerekir. Destek yetersizse MT_ERROR_UNSUPPORTED ve tanı verilir.
Sürücü hatasından sonra çiziciyi kapat. [Yetenek testi](../../tests/capabilities.c)
sürüm ve özellik eksikliklerini donanım gerektirmeden sınar.

## Masaüstü doğrulaması

`renderer.present` tam masaüstü ve pencere yöneticisi gerektirir.
`mathot_clear --test` 640 × 480'den 800 × 600'e geçer, küçültmede
sayacın durduğunu ve geri açınca en az üç kare ilerlediğini sınar.
`--resize` programla geri açmayı desteklemeyen ortamlarda yalnızca
boyut değişimini sınar. CTest zaman sınırı 30 saniyedir.
[Donanım kayıtları](../../docs/GRAFIK.md)
