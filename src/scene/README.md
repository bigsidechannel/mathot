# scene · Tek etkin sahne

[Genel API](../../include/mathot/scene.h) için `MATHOT_FILES=ON` gerekir.
Yönetici, uygulamanın tanım tablosunu ve [varlık deposunu](../resources/README.md)
ödünç alır. Sahne içeriğini veya tuşların anlamını belirlemez. Çiziciye
bağımlılığı yoktur. Yönetici, tablo ve depo aynı ana iş parçacığında kullanılır.

## Kullanım

Tablo, adlar ve her sahnenin ayrı kullanıcı verisi yöneticiden uzun yaşar.
Aşağıdaki örnekte `on_step` imzası `void (void *, const MtStep *)` biçimindedir.

```c
const MtScene table[] = {
    {.name = "dusk", .step = on_step},
    {.name = "night", .step = on_step}
};
MtScenes *scenes = NULL;
if (mt_scenes_create(resources, table, 2, &scenes) == MT_SUCCESS) {
  if (mt_scenes_switch(scenes, "dusk") == MT_SUCCESS)
    mt_scenes_step(scenes, &(MtStep){.end_ns = 10000000});
  mt_scenes_destroy(scenes);
}
```

Gerçek döngüde her [sabit adımı](../input/README.md) bir kez ilet. Geçişi
geri çağrı bitiminde ve sonraki adımdan önce yap. Aynı zamanlı veya eski
bir adım, iç içe geçiş ve bilinmeyen sahne reddedilir. Aynı adı yeniden
seçmek kaynakları baştan yüklemez. Basılı tuşun durumu eşleyicide kalır.

## Geçiş ve kaynak ömrü

1. Yeni sahnenin `enter` işlevi çalışır. `mt_scene_acquire` yalnız bu
   çağrıda kullanılır. Dönen kimlik sahneden ödünçtür. Başka bir sistemin
   daha uzun yaşaması gerekiyorsa `mt_asset_retain` ile ayrı sahip edinir.
2. Hazırlık başarısız olursa yeni sahnenin `leave` işlevi kısmi durumu
   temizler. Yönetici edindiği varlıkları bırakır. Önceki sahne çalışır.
3. Başarıda önceki sahnenin `leave` işlevi, ardından varlık bırakma çalışır.
   Yeni sahne etkin olur. Böylece ortak varlık bir kez yüklenir.
4. Yönetici kapanırken son sahneden de çıkılır. Uygulama GPU dokularını
   `leave` içinde bırakabilir. Gönderilmeyi bekleyen kare kendi başvurusunu
   korur. Önce yöneticiyi, sonra çiziciyi ve varlık deposunu bırak.

## Deneme

[Etkileşimli örnek](../../examples/scenes.c) için SDL3, Vulkan ve glslc
[gereksinimlerini](../renderer/README.md) kur. Oklarla seç, Enter veya
boşlukla uygula. İsteğe bağlı klasör argümanıyla kendi `dusk.png` ve
`night.png` dosyalarını kullanabilirsin. Varsayılan manzaraları örnek
kendi üretir.

[![mathot sahne örneği](../../docs/scenes.png)](../../examples/scenes.c)

```sh
cmake --preset debug -B build-scenes -DMATHOT_FILES=ON -DMATHOT_GRAPHICS=ON -DMATHOT_GPU_TESTS=ON
cmake --build build-scenes
ctest --test-dir build-scenes -R 'scene|menu' --output-on-failure
./build-scenes/mathot_scenes
```

[Test](../../tests/scene.c) grafik kapalıyken geçişi, başarısız hazırlığı,
tek yükleme ve tek bırakmayı sınar. Grafik açıkken `scene.pixels`
bekleyen karede geçiş yapıp [arayüzün](../ui/README.md) sabit kaldığını
ve iki dokunun da kullanımları bitince bırakıldığını doğrular.

Fedora 45 X11, RTX 5070 Laptop (Clang Debug ve GCC Release) ve llvmpipe
(Clang Debug) ile SDL, dosya ve ses dahil 30/30 test geçti. Khronos
doğrulama ve eşzamanlama denetimi temizdi. Örnek gece sahnesinde
iki çizim çağrısı kullandı. X11 pencere olaylarıyla sağ ok ve Enter
ayrıca sınandı. Linux Clang ASan ve UBSan dosya ve ses profilleri 13/13 geçti.
