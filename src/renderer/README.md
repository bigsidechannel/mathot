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
[Aygıt testi](../../tests/device.c) seçilen Vulkan aygıtını, sürücü
bilgisini ve SDL video sürücüsünü Release profilinde de bildirir.
`ctest --test-dir build-gfx -R '^renderer[.]device$' -V` yazılımsal
çizime izin verir. `./build-gfx/mathot_device_test --hardware` bir
kare sunup bekler ve yalnız ayrık veya tümleşik GPU'yu kabul eder.
[Donanım kayıtları](../../docs/GRAFIK.md) · [Windows testi](../../docs/WINDOWS_GPU.md)

## Doku ömrü ve geri okuma

[Değişen RGBA8 deneyi](../../docs/GRAFIK.md) için Release
`mathot_texture_test --measure` kullanılır. Deneysel yol, gönderilmiş
karenin tamamlanmasını bekler ve kuyruktaki komutların tuttuğu dokuyu
değiştirmez. Uygulamalar `mt_texture_create` ve `mt_texture_release`
çağrılarını kullanmaya devam eder.

[GPU bellek yöneticisi](../../third_party/README.md) C++17 derleyicisi
gerektirir. C23'te `mathot::mathot` hedefine bağlan. [Örnek ve test](../../tests/texture.c)
aynı kuyruğu kullanır. `ctest --test-dir build-gfx -R renderer.texture -V`
için aktarım destekli sRGB yüzey gerekir.

```c
uint8_t red[] = {255, 0, 0, 255};
MtTexture texture;
if (mt_texture_create(renderer, (MtImage){1, 1, red}, &texture) == MT_SUCCESS) {
  mt_renderer_background(renderer, texture);
  mt_texture_release(renderer, texture);
  mt_renderer_present(renderer, (MtColor){0, 0, 0, 1});
}
```

- Yükleme eşzamanlıdır. CPU piksel belleğinin sahibi çağırandır.
  Kimlik sıfırdan farklıdır ve tekrar dağıtılmaz. Başarılı bırakma
  sonrasında yeni istekler MT_ERROR_INVALID_ARGUMENT alır.
- Son arka plan isteği kare için dokuyu tutar. İptalde veya kare atlanırsa
  gönderilmemiş başvurular bırakılır. Gönderilen kareye ait başvurular
  çit tamamlanana kadar korunur. `mt_renderer_wait`, yeni kare, yeni
  yükleme veya kapanış beklemeyi tamamlar.
- `mt_renderer_capture` eşzamanlı sunar ve son görüntüyü sıkı RGBA8
  biçiminde verir. Atlanan karede görüntü boştur. Çıktının sahibi
  `mt_image_free` çağırır. Sürekli çizimde geri okuma gerekmez.

## GLSL ve tam ekran efekti

[Derleme kuralı](../../cmake/Shaders.cmake) glslc ile Vulkan 1.3 için
SPIR-V üretir ve statik kütüphaneye gömer. `mt_renderer_effect(r, true)`
[örnek efekti](../../shaders/effect.frag) arka plandan sonra çalıştırır.
Release çalışırken kaynak dosyası ve derleyici gerekmez.

Debug ve Development için `MATHOT_DEVELOPER` tanımlıdır. Aşağıdaki
çağrı etkin efektin fragment kaynağını izler.

```c
mt_renderer_watch_fragment(renderer, "shaders/effect.frag");
```

Güvenilen yerel dosyalar içindir. Tek bir GLSL fragment dosyası,
`main` giriş noktası ve konum 0'da tek vec4 çıkış kullan. Ek bağlayıcı
ve push constant tanımlama. İçerik her etkin karede karşılaştırılır.
Değişiklikte derleme eşzamanlıdır. Başarısız aday günlüğe yazılır,
geçerli işlem hattı korunur. Derleyici veya kaynak eksikse dosya değişimi
ya da yeniden izleme çağrısıyla tekrar denenir. NULL yol izlemeyi durdurur.

[GPU testi](../../tests/shader.c) için `ctest --test-dir build-gfx -R
renderer.shader -V` çalıştır. Debug testinde kasıtlı bir sözdizimi
hatası ve eksik dosya tanısı beklenir.

## 2D kuyruk ve kamera

[Bağımsız örnek](../../examples/sprites.c) için `./build-gfx/mathot_sprites`
çalıştır. Tüm nesneler aynı disk dokusunu kullanır. Yörünge, yıldızlar
ve iki gökcismi tek Vulkan çizim çağrısında sunulur.

![Örneğin X11 üzerinde yakalanmış karesi](../../docs/sprites.png)

```c
MtCamera2 camera = {.zoom = 1};
MtSprite sprite = {.texture = texture, .size = {80, 64},
                   .tint = {1, 1, 1, 0.8f}};
mt_renderer_sprites(renderer, camera, &sprite, 1);
mt_renderer_present(renderer, (MtColor){0, 0, 0, 1});
```

Kamera merkezi ekranın ortasına gelir. Zoom dünya birimi başına piksel
sayısıdır. [Dünya eksenleri](../math/README.md) X sağa ve Y yukarıdır.
`screen_space` açıksa sol üstten itibaren sağa ve aşağı piksel kullanılır,
kamera uygulanmaz. Sonlu dönüşümler ve ara sonuçlar float aralığında olmalı.
`mt_renderer_stats` ile aldığın yüzey boyutlarını [kamera dönüşümüne](../math/README.md)
ver. Yatay ve dikey yüzeylerde test, çizilen işaretin piksel merkezlerinin
ortalamasını hesaplanan konumla her eksende yarım piksel toleransla karşılaştırır.

Kuyruk diziyi kopyalar. Geçersiz dizinin hiçbir komutu kabul edilmez.
Renkler doğrusal, alfa önceden çarpılmamıştır. Aynı dokunun ardışık
kullanımları örneklemeli tek çizimde birleşir. Doku sırası değiştirilmez.
`mt_renderer_batching(renderer, false)` her sprite için ayrı çağrı yaptırır.
[Karşılaştırma testi](../../tests/sprites.c) için
`ctest --test-dir build-gfx -R sprites -V` çalıştır.

## 2D çizgiler

`mt_renderer_lines` iki nokta arasında pozitif kalınlıklı 2D çizgileri aynı
çizim kuyruğuna kopyalar. Çizgiler dahili 1 × 1 beyaz dokuyla örneklemeli
dörtgen olarak sunulur; bu yüzden `wideLines` cihaz özelliği gerekmez, ardışık
çizgiler tek çizim çağrısında birleşir ve sprite'larla çağrı sırası korunur.

```c
MtCamera2 camera = {.zoom = 1};
MtLine2 line = {.start = {-100, 0},
                .end = {100, 0},
                .color = {1, 0, 0, 1},
                .thickness = 4};
mt_renderer_lines(renderer, camera, &line, 1);
mt_renderer_present(renderer, (MtColor){0, 0, 0, 1});
```

`screen_space` açıksa uç noktalar ve kalınlık sol üstten sağa ve aşağı piksel
cinsindendir; aksi halde dünya birimindedir ve kamera dönüşümü uygulanır.
Başlangıç ile bitiş aynıysa kalınlık boyutunda eksen hizalı nokta çizilir.
Dahili beyaz doku kullanıcı doku sayaçlarını etkilemez.
[Piksel doğrulama testi](../../tests/lines.c) için
`ctest --test-dir build-gfx -R renderer.lines -V` çalıştır.

## 2D çoklu doğru ve eğriler

`mt_renderer_polyline` en az iki noktayı birleştiren açık veya kapalı
(`closed = true`, `count >= 3`) çoklu doğruları tek çizim çağrısında toplu
çizer. `mt_renderer_curve` kuadratik Bézier eğrisini (`start`, `control`,
`end`) `[1, 4096]` aralığındaki parça sayısına bölüp aynı kuyruğa kopyalar.
Her iki işlev de geçersiz girdide önceki kuyruğu korur ve hem dünya hem ekran
koordinatlarını destekler. [Eğri doğrulama testi](../../tests/curves.c) için
`ctest --test-dir build-gfx -R renderer.curves -V` çalıştır.

## Atlas UV alt bölgesi, piksel filtresi ve toplamsal karışım

`mt_renderer_sprite_regions` aynı 2D çizim kuyruğuna `MtSpriteRegion` dizisi
kopyalar; her öğe için bağımsız normalize UV dikdörtgeni (`uv_min`, `uv_max` ∈
`[0, 1]`), örnekleme filtresi (`MtFilterMode`: `MT_FILTER_LINEAR` veya piksel
sanatı için `MT_FILTER_NEAREST`) ve karışım kipi (`MtBlendMode`:
`MT_BLEND_ALPHA` veya parçacık/parlama için `MT_BLEND_ADDITIVE`) seçilir.
`texture` sıfırsa dahili 1 × 1 beyaz doku kullanılır. Ardışık öğeler aynı
`(descriptor, additive)` çiftini paylaştığında tek Vulkan çizim çağrısında
birleşir. [Karşılaştırma testi](../../tests/sprites.c) 2 × 2 atlas bölgesi,
nearest keskinliği, toplamsal parlaklık ve 1.024 öğelik tek çizim yığınını
sınar (`ctest --test-dir build-gfx -R sprites -V`).

## Ekran dışı 2D hedef, karışım kipleri ve GPU post-process

- `MtBlendMode` artık `MT_BLEND_ALPHA`, `MT_BLEND_ADDITIVE`,
  `MT_BLEND_MULTIPLY` (2D ışık haritası/gölge çarpımı) ve
  `MT_BLEND_PREMULTIPLIED` kiplerini destekler.
- `mt_render_target_create`, `mt_render_target_texture`,
  `mt_renderer_begin_target`, `mt_renderer_end_target` ve
  `mt_render_target_release` ana sahne kuyruğunu bozmadan ekran dışı sRGB
  RGBA8 hedeflere 2D çizim yapılmasını sağlar.
- `mt_renderer_post_process` gömülü `post2d.frag` gölgelendiricisiyle
  `Vignette`, `Sunset`, `Night`, `Sepia`, `Noir`, `Bloom` ve `CRT`
  efektlerini tam ekrana veya seçili `region` dikdörtgenine uygular.
- `mt_renderer_post_shader` özel Vulkan 1.3 fragment SPIR-V yükler
  (`NULL, 0` gömülü gölgelendiriciyi geri yükler).
- Doğrulama testi: `ctest --test-dir build-night-normal -R renderer.render_target -V`.

## Çizim çağrısı bütçesi, tam piksel kamera ve en-boy oranı eşliği (D8.11–D8.13)

- `mt_renderer_draw_budget(renderer, max_draw_calls)` kare başına azami
  çizim çağrısı sınırını ayarlar (`0` denetimi kapatır). Sunulan bir karede
  sınır aşılırsa `mt_renderer_draw_budget_exceeded` artar ve `MT_LOG_WARN`
  kaydı yazılır; kare yine de çizilir. Atlanan kareler (`minimized`,
  `VK_TIMEOUT`, `VK_ERROR_OUT_OF_DATE_KHR`) sayılmaz.
- `mt_renderer_draw_budget_limit` etkin sınırı döndürür;
  `mt_renderer_draw_budget_reset` sınırı değiştirmeden aşım sayacını sıfırlar.
- `tests/sprites.c` (`renderer.sprites`, `eae7850` Colab Xvfb llvmpipe 0,97 sn)
  çizim bütçesi, 32 karelik tam piksel kamera hareketi (2×2 doğrusal filtre
  negatif kontrolüyle) ve dört pencere oranında (`320x180`, `320x240`,
  `240x240`, `180x320`) saydam katman/karışım eşliğini doğrular.

## Tam Vulkan Mip Zinciri, Bariyer Geçişleri ve Görünüm Aralığı (D16.2)

- Dahili `src/renderer/mipmap.h` / `mipmap.c` modülü (yığın tahsissiz,
  SDL3/Vulkan bağımsız) `mt_mipmap_calc_levels`, `mt_mipmap_level_extent`,
  `mt_mipmap_chain_bytes`, `mt_mipmap_choose_path` ve sürekli kutu örtüşmeli
  renk uzayı (`sRGB`/`Linear`) + alfa (`Straight`/`Premultiplied`) duyarlı
  RGBA8 küçültmeyi sağlar.
- `mt_texture_create_ex` (ve Studio/Player `library.c` / `library_assets.c`
  üzerinden `MtAssetImportMeta`) `mip_mode == OFF` veya `1×1` için tek seviye
  (`mipLevels = 1`), `mip_mode == ON` için tam `floor(log2(max(w, h))) + 1`
  zinciri üretir ve `VkImageView` görünüm aralığını `subresourceRange.levelCount
  = mipLevels` olarak bağlar.
- Opak veya önceden çarpılmış dokularda aygıt `vkGetPhysicalDeviceFormatProperties`
  doğrusal blit destekliyorsa her seviye için `TRANSFER_DST_OPTIMAL` →
  `TRANSFER_SRC_OPTIMAL` → `SHADER_READ_ONLY_OPTIMAL` bariyerleriyle GPU
  `vkCmdBlitImage` zinciri yürütülür. Saydam kenarlı `Straight` alfa dokularda
  koyu haleyi önlemek ve doğrusal blit desteklemeyen biçimlerde güvenli yedek
  sağlamak için CPU doğrusal-ışık/alfa-ağırlıklı mip zinciri tek bir paketli
  aktarımla yüklenir; desteklenmeyen biçimler `VkImage`/`VkDeviceMemory`
  sızdırmadan `MT_ERROR_UNSUPPORTED` döndürür.
- Doğrulama: başsız CPU `renderer.mipmap` (`tests/mipmap.c`) ve Vulkan GPU
  `renderer.texture` (`tests/texture.c`, `tests/texture_mipmaps.c`).

## Trilinear Örnekleme ve Gerçek `maxLod` Bağlaması (D16.3)

- `mt_mipmap_sampler_spec` (yığın tahsissiz, SDL3/Vulkan bağımsız) her doku
  için gerçek `mipLevels` ve `VkImageView` `levelCount` alt sınırına göre
  örnekleyici kipi ve LOD aralığını hesaplar.
- Smooth 2D çok seviyeli dokular (`mipLevels > 1` ve doğrusal filtre)
  trilinear örnekleyici (`VK_FILTER_LINEAR` + `VK_SAMPLER_MIPMAP_MODE_LINEAR`,
  `minLod = 0.0f`, `maxLod = (float)(effective_levels - 1)`) kullanır; sabit
  `VK_LOD_CLAMP_NONE` veya seviye dışı örnekleme yapılmaz.
- Tek seviyeli dokular (`mipLevels == 1`: eski/legacy, `mip_mode == OFF`,
  `1×1`, ekran dışı hedef, `post_scene`) ile Pixel Art (`MT_FILTER_NEAREST` /
  `VK_SAMPLER_MIPMAP_MODE_NEAREST`) her zaman `minLod = 0.0f`, `maxLod = 0.0f`
  sınırında kalır. Örnekleyiciler `MtRenderer` içinde en fazla 32 doğrusal LOD
  yuvası + 1 en-yakın yuvasında tembel önbelleklenir ve kapanışta serbest
  bırakılır.
- Doğrulama: başsız CPU `renderer.mipmap` (`tests/mipmap.c`) ve gerçek Vulkan
  çiziminde renk kodlu mip seviyeleri + küçültülmüş yüksek frekanslı dama
  karşılaştırması (`tests/texture_mipmaps.c`, `renderer.texture`).

## Atlas Kenar Genişletme ve Alfa Duyarlı Filtreleme (D16.4)

- Dahili `src/renderer/atlas_pad.h` / `atlas_pad.c` modülü (yığın tahsissiz,
  SDL3/Vulkan bağımsız) `mt_atlas_bleed_alpha_subrect_rgba8`,
  `mt_atlas_bleed_alpha_rgba8`, `mt_atlas_pad_plan` ve
  `mt_atlas_pad_build_rgba8` işlevlerini sağlar.
- `Smooth 2D` / `mip_mode == ON` sprite atlasları ve dış harita karo sayfaları
  her kare için mip sınırına hizalı (`pad=4`, `align=8`) kenar/köşe genişletmesi
  ve komşu kareden yalıtılmış doğrusal-ışık `Straight` alfa renk yayılımı ile
  yüklenir; %58/%50/%25 küçültmede komşu kare rengi sızması oluşmaz.
- `mt_mipmap_build_chain_rgba8` seviye 0 ve tüm alt mip seviyelerinde yerinde
  8-komşulu `Straight` alfa renk yayılımı uygular (`alpha == 0` korunur,
  `alpha > 0` piksellere dokunulmaz); saydam kenarlarda koyu hale (`dark halo`)
  oluşmaz.
- Doğrulama: başsız CPU `renderer.mipmap` (`tests/mipmap.c`) ve gerçek Vulkan
  GPU `renderer.texture` (`tests/texture_mipmaps.c`,
  `VULKAN_ATLAS_PAD_D164_OK`).

## Profil Tabanlı Piksel Hizalama ve Oyun/Düzenleme Ölçeği (D16.6)

- Dahili `src/renderer/pixel_snap.h` / `pixel_snap.c` modülü (yığın tahsissiz,
  SDL3/Vulkan bağımsız) Studio Düzenleme (`MT_VIEW_SCALE_EDIT`) ve Oyun
  (`MT_VIEW_SCALE_GAME`) ölçeklerini ayırır (`mt_view_resolve_scale`,
  `mt_view_texture_scale_ratio`) ve `mt_pixel_align_origin`,
  `mt_pixel_align_sprite`, `mt_pixel_align_tile_rect` ile
  `mt_pixel_align_parallax_pos` üzerinden kesirli zoom ve kamera kaydırmasında
  profil tabanlı hizalama sağlar.
- `Pixel Art` varlıklar tam piksel ızgarasına hizalanır (0 genişlik titreşimi,
  0 karo dikişi); `Smooth 2D` varlıklar oyun `pixel_perfect` bayrağı açık olsa
  dahi sürekli alt-piksel hareketini korur; `Legacy` varlıklar mevcut
  `pixel_perfect` davranışını izler.
- Doğrulama: başsız CPU `renderer.mipmap` (`tests/mipmap.c`) ve Vulkan Studio
  `studyo-cizim2d.py` (`RENDER2D_SCALE_SNAP_D166_OK`).

## Swapchain SyncVal Düzeltmesi ve D16.7 VRAM / Kare Süresi Ölçümü (D16.7)

- `src/renderer/vulkan/present.c` içindeki `PRESENT_SRC_KHR` düzen geçişi
  `VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT` hedef aşamasıyla sunum semaforuna
  zincirlenir (`VK_LAYER_VALIDATE_SYNC=1` altında `0`
  `SYNC-HAZARD-PRESENT-AFTER-WRITE`).
- `MtTextureMipInfo.vram_bytes` canlı `VkDeviceMemory` bayt boyutunu raporlar;
  `mathot_texture_test --d167-report <dizin>` VRAM, `p50`/`p95` kare süresi
  ve 7 yakınlaştırma referans yakalamalarını üretir. Sonuçlar
  [GRAFIK.md](../../docs/GRAFIK.md) ve [PERFORMANS.md](../../docs/PERFORMANS.md)
  içinde yazılım (`soft2d`/`llvmpipe`) ve fiziksel GPU ayrılarak kaydedilir.
