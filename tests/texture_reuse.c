/** @file texture_reuse.c
 * @brief #26 için aynı çizicide oluşturma ve tam görsel yenileme denemesi.
 */
#include "../src/renderer/vulkan/internal.h"
#include "check.h"
#include <string.h>

static const MtColor clear = {0, 0, 0, 1};

static MtResult replace(MtRenderer *r, MtTexture texture, MtImage image) {
  MtGpuTexture *item = mt_vk_texture(r, texture);
  if (!item)
    return MT_ERROR_INVALID_ARGUMENT;
  return mt_vk_upload_image(r, image, item);
}

static MtImage pattern(MtFrameStats stats, uint8_t phase) {
  const unsigned width = stats.width, height = stats.height;
  MtImage img = {width, height, malloc((size_t)width * height * 4)};
  CHECK(img.rgba);
  for (unsigned y = 0; y < height; ++y)
    for (unsigned x = 0; x < width; ++x) {
      uint8_t *p = img.rgba + ((size_t)y * width + x) * 4;
      p[0] = (uint8_t)(x ^ phase);
      p[1] = (uint8_t)(y + phase);
      p[2] = (uint8_t)(x + y);
      p[3] = 255;
    }
  return img;
}

static MtImage capture(MtRenderer *r, MtTexture texture) {
  MtImage result = {0};
  CHECK(mt_renderer_background(r, texture) == MT_SUCCESS);
  CHECK(mt_renderer_capture(r, clear, &result) == MT_SUCCESS && result.rgba);
  return result;
}

static void check_lifetime(MtRenderer *r, MtImage a, MtImage b) {
  const uint64_t initial = mt_renderer_stats(r).textures_destroyed;
  MtTexture reusable, fresh;
  CHECK(mt_texture_create(r, a, &reusable) == MT_SUCCESS);
  MtImage original = capture(r, reusable);
  CHECK(replace(r, reusable, (MtImage){a.width, a.height, NULL}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(replace(r, reusable, (MtImage){a.width - 1, a.height, a.rgba}) ==
        MT_ERROR_INVALID_ARGUMENT);

  // Gönderilmemiş arka plan ve sprite eski içeriği korumalı.
  CHECK(mt_renderer_background(r, reusable) == MT_SUCCESS);
  CHECK(replace(r, reusable, b) == MT_ERROR_INVALID_ARGUMENT);
  MtImage queued = {0};
  CHECK(mt_renderer_capture(r, clear, &queued) == MT_SUCCESS && queued.rgba);
  const size_t bytes = (size_t)original.width * original.height * 4;
  CHECK(queued.width == original.width && queued.height == original.height);
  CHECK(memcmp(original.rgba, queued.rgba, bytes) == 0);
  mt_image_free(&queued);
  const MtSprite sprite = {
      .texture = reusable, .size = {24, 24}, .tint = {1, 1, 1, 1}};
  CHECK(mt_renderer_sprites(r, (MtCamera2){.zoom = 1}, &sprite, 1) ==
        MT_SUCCESS);
  CHECK(replace(r, reusable, b) == MT_ERROR_INVALID_ARGUMENT);
  mt_renderer_cancel(r);

  // Yenileme son gönderilen kareyi kendi bekler. Kimlik ve VkImage korunur.
  const VkImage handle = mt_vk_texture(r, reusable)->image;
  CHECK(mt_renderer_background(r, reusable) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, clear) == MT_SUCCESS);
  CHECK(replace(r, reusable, b) == MT_SUCCESS);
  CHECK(mt_vk_texture(r, reusable)->image == handle);
  MtImage updated = capture(r, reusable);
  CHECK(mt_texture_create(r, b, &fresh) == MT_SUCCESS);
  MtImage reference = capture(r, fresh);
  CHECK(updated.width == original.width && updated.height == original.height);
  CHECK(reference.width == original.width &&
        reference.height == original.height);
  CHECK(memcmp(original.rgba, updated.rgba, bytes) != 0);
  CHECK(memcmp(reference.rgba, updated.rgba, bytes) == 0);
  mt_image_free(&original);
  mt_image_free(&reference);
  mt_image_free(&updated);
  CHECK(mt_texture_release(r, fresh) == MT_SUCCESS);
  CHECK(mt_renderer_background(r, reusable) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, clear) == MT_SUCCESS);
  CHECK(mt_texture_release(r, reusable) == MT_SUCCESS);
  CHECK(replace(r, reusable, a) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_stats(r).textures_destroyed == initial + 1);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == initial + 2);
}

enum { PAIRS = 4, WARMUP = 12, COUNT = 60, SAMPLES = PAIRS * COUNT };
typedef struct {
  uint64_t previous[SAMPLES], upload[SAMPLES], idle[SAMPLES];
  uint64_t present[SAMPLES], total[SAMPLES];
} Times;

static int compare_time(const void *lhs, const void *rhs) {
  const uint64_t x = *(const uint64_t *)lhs, y = *(const uint64_t *)rhs;
  return (x > y) - (x < y);
}

static void report(const char *name, uint64_t *values) {
  enum { MEDIAN = SAMPLES / 2 - 1, P95 = (SAMPLES * 95 + 99) / 100 - 1 };
  qsort(values, SAMPLES, sizeof(*values), compare_time);
  printf("%s p50=%.3f p95=%.3f ms\n", name, (double)values[MEDIAN] / 1e6,
         (double)values[P95] / 1e6);
}

static void measure_block(MtRenderer *r, const MtImage images[2], bool reuse,
                          Times *times, unsigned offset) {
  const MtFrameStats before = mt_renderer_stats(r);
  MtTexture texture = {0};
  if (reuse)
    CHECK(mt_texture_create(r, images[1], &texture) == MT_SUCCESS);
  for (unsigned i = 0; i < WARMUP + COUNT; ++i) {
    MtEvent event;
    while (mt_window_poll(r->window, &event))
      CHECK(event.type != MT_EVENT_CLOSE);
    const MtImage image = images[i % 2];
    const uint64_t start = mt_time_ns();
    CHECK(mt_renderer_wait(r) == MT_SUCCESS);
    const uint64_t ready = mt_time_ns();
    CHECK((reuse ? replace(r, texture, image)
                 : mt_texture_create(r, image, &texture)) == MT_SUCCESS);
    const uint64_t loaded = mt_time_ns();
    const uint64_t idle = r->upload_wait_ns;
    CHECK(mt_renderer_background(r, texture) == MT_SUCCESS);
    CHECK(mt_renderer_present(r, clear) == MT_SUCCESS);
    if (!reuse)
      CHECK(mt_texture_release(r, texture) == MT_SUCCESS);
    const uint64_t end = mt_time_ns();
    CHECK(mt_renderer_stats(r).frames == before.frames + i + 1);
    CHECK(r->extent.width == image.width && r->extent.height == image.height);
    if (i < WARMUP)
      continue;
    const unsigned k = offset + i - WARMUP;
    CHECK(loaded - ready >= idle);
    times->previous[k] = ready - start;
    times->upload[k] = loaded - ready - idle;
    times->idle[k] = idle;
    times->present[k] = end - loaded;
    times->total[k] = end - start;
  }
  if (reuse)
    CHECK(mt_texture_release(r, texture) == MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed ==
        before.textures_destroyed + (reuse ? 1 : WARMUP + COUNT));
}

void test_texture_reuse(MtRenderer *r, bool measure) {
  const MtFrameStats stats = mt_renderer_stats(r);
  const unsigned w = stats.width, h = stats.height;
  CHECK(w && h);
  MtImage images[] = {pattern(stats, 0), pattern(stats, 127)};
  check_lifetime(r, images[0], images[1]);
  if (measure) {
    CHECK(w == 1200 && h == 760);
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(r->physical, &props);
    printf("%s / %s / %ux%u / %d samples per method\n",
           SDL_GetCurrentVideoDriver(), props.deviceName, w, h, SAMPLES);
    Times times[2];
    // Sıralama etkisini azaltmak için her çiftte başlangıç yolunu ters çevir.
    for (unsigned pair = 0; pair < PAIRS; ++pair) {
      for (unsigned pass = 0; pass < 2; ++pass) {
        const unsigned id = (pair + pass) % 2;
        measure_block(r, images, id != 0, &times[id], pair * COUNT);
      }
    }
    for (unsigned i = 0; i < 2; ++i) {
      puts(i ? "reuse" : "create-release");
      report("previous", times[i].previous);
      report("upload", times[i].upload);
      report("idle", times[i].idle);
      report("present", times[i].present);
      report("total", times[i].total);
    }
  }
  mt_image_free(&images[0]);
  mt_image_free(&images[1]);
}
