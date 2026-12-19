#include <mathot/mathot.h>
#include "check.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static uint64_t now_ns(void) {
  struct timespec ts = {0};
  (void)timespec_get(&ts, TIME_UTC);
  return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
}

static void put_u32_le(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8u) & 0xFFu);
  p[2] = (uint8_t)((v >> 16u) & 0xFFu);
  p[3] = (uint8_t)((v >> 24u) & 0xFFu);
}

static void put_u64_le(uint8_t *p, uint64_t v) {
  put_u32_le(p, (uint32_t)(v & 0xFFFFFFFFu));
  put_u32_le(p + 4, (uint32_t)(v >> 32u));
}

static void write_ktx2_image(const char *path, const MtImage *img) {
  const size_t prefix = 80u + 24u;
  const size_t payload = (size_t)img->width * (size_t)img->height * 4u;
  uint8_t *buf = calloc(1, prefix + payload);
  CHECK(buf);
  static const uint8_t magic[12] = {0xABu, 0x4Bu, 0x54u, 0x58u, 0x20u, 0x32u,
                                    0x30u, 0xBBu, 0x0Du, 0x0Au, 0x1Au, 0x0Au};
  for (size_t i = 0; i < 12u; ++i)
    buf[i] = magic[i];
  put_u32_le(buf + 12, 43u);
  put_u32_le(buf + 16, 1u);
  put_u32_le(buf + 20, img->width);
  put_u32_le(buf + 24, img->height);
  put_u32_le(buf + 36, 1u);
  put_u32_le(buf + 40, 1u);
  put_u64_le(buf + 80, (uint64_t)prefix);
  put_u64_le(buf + 88, (uint64_t)payload);
  put_u64_le(buf + 96, (uint64_t)payload);
  for (size_t i = 0; i < payload; ++i)
    buf[prefix + i] = img->rgba[i];
  FILE *f = fopen(path, "wb");
  CHECK(f);
  CHECK(fwrite(buf, 1, prefix + payload, f) == prefix + payload);
  CHECK(fclose(f) == 0);
  free(buf);
}

static void write_bad_ktx2(const char *path) {
  const uint8_t bad[16] = {0xABu, 0x4Bu, 0x54u, 0x58u, 0x20u, 0x32u,
                           0x30u, 0xBBu, 0x0Du, 0x0Au, 0x1Au, 0x0Au};
  FILE *f = fopen(path, "wb");
  CHECK(f);
  CHECK(fwrite(bad, 1, sizeof(bad), f) == sizeof(bad));
  CHECK(fclose(f) == 0);
}

int main(int argc, char **argv) {
  CHECK(argc == 2);
  const char *ktx_path = "mathot-async-same.ktx2";
  const char *bad_path = "mathot-async-bad.ktx2";

  // 1. Fixture PNG'yi okuyup birebir aynı piksel verisiyle KTX2 üret.
  MtVfs *fixtures = NULL, *local = NULL;
  MtResources *ref = NULL;
  CHECK(mt_vfs_open(argv[1], &fixtures) == MT_SUCCESS);
  CHECK(mt_vfs_open(".", &local) == MT_SUCCESS);
  CHECK(mt_resources_create(fixtures, &ref) == MT_SUCCESS);

  MtAsset ref_png = {0};
  const uint64_t t_png_start = now_ns();
  CHECK(mt_asset_acquire(ref, "images/red.png", MT_ASSET_IMAGE, &ref_png) ==
        MT_SUCCESS);
  const uint64_t png_sync_ns = now_ns() - t_png_start;
  const MtImage *png_img = mt_asset_image(ref, ref_png);
  CHECK(png_img && png_img->width > 0 && png_img->height > 0);
  const MtResourceStats png_stats = mt_resources_stats(ref);
  CHECK(png_stats.current_bytes > 0 &&
        png_stats.peak_bytes >= png_stats.current_bytes);

  write_ktx2_image(ktx_path, png_img);
  write_bad_ktx2(bad_path);

  // 2. Aynı piksel verisiyle KTX2 senkron ve asenkron yükleme + poll/wait.
  MtResources *res = NULL;
  CHECK(mt_resources_create(local, &res) == MT_SUCCESS);

  MtAssetJob job = {0};
  const uint64_t t_ktx_start = now_ns();
  CHECK(mt_asset_acquire_async(res, ktx_path, MT_ASSET_IMAGE, &job) ==
        MT_SUCCESS);
  MtAsset ktx_asset = {0};
  MtJobState state = MT_JOB_PENDING;
  while (state == MT_JOB_PENDING) {
    CHECK(mt_asset_job_poll(res, job, &state, &ktx_asset) == MT_SUCCESS);
  }
  const uint64_t ktx_async_ns = now_ns() - t_ktx_start;
  CHECK(state == MT_JOB_READY && ktx_asset.id != 0);
  // Kapanan iş kimliği tekrar kullanılamaz.
  CHECK(mt_asset_job_poll(res, job, &state, &ktx_asset) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_asset_job_cancel(res, job) == MT_ERROR_INVALID_ARGUMENT);

  const MtImage *ktx_img = mt_asset_image(res, ktx_asset);
  CHECK(ktx_img && ktx_img->width == png_img->width &&
        ktx_img->height == png_img->height);
  const size_t pixel_bytes =
      (size_t)png_img->width * (size_t)png_img->height * 4u;
  CHECK(memcmp(ktx_img->rgba, png_img->rgba, pixel_bytes) == 0);
  const MtResourceStats ktx_stats = mt_resources_stats(res);
  CHECK(ktx_stats.loaded == 1 && ktx_stats.peak_bytes > 0);

  // 3. Aynı yolun ikinci asenkron isteği mevcut kaynağı paylaşır.
  MtAssetJob job_dup = {0};
  MtAsset ktx_dup = {0};
  CHECK(mt_asset_acquire_async(res, ktx_path, MT_ASSET_IMAGE, &job_dup) ==
        MT_SUCCESS);
  CHECK(mt_asset_job_wait(res, job_dup, &ktx_dup) == MT_SUCCESS);
  CHECK(ktx_dup.id != 0 && ktx_dup.id != ktx_asset.id);
  CHECK(mt_resources_stats(res).loaded == 1);

  // 4. Hatalı içerik ve eksik dosya asenkron reddi.
  MtAssetJob job_missing = {0}, job_bad = {0};
  MtAsset unused = {0};
  CHECK(mt_asset_acquire_async(res, "missing.ktx2", MT_ASSET_IMAGE,
                               &job_missing) == MT_SUCCESS);
  CHECK(mt_asset_job_wait(res, job_missing, &unused) == MT_ERROR_IO);
  CHECK(mt_asset_acquire_async(res, bad_path, MT_ASSET_IMAGE, &job_bad) ==
        MT_SUCCESS);
  CHECK(mt_asset_job_wait(res, job_bad, &unused) == MT_ERROR_IO);
  CHECK(unused.id == 0 && mt_resources_stats(res).loaded == 1);

  CHECK(mt_asset_release(res, ktx_asset) == MT_SUCCESS);
  CHECK(mt_asset_release(res, ktx_dup) == MT_SUCCESS);
  CHECK(mt_resources_stats(res).current_bytes == 0);
  CHECK(mt_resources_stats(res).released == 1);

  // 5. İptal davranışı: iptal edilen iş depoya varlık eklemez.
  MtResources *cancel_store = NULL;
  CHECK(mt_resources_create(local, &cancel_store) == MT_SUCCESS);
  MtAssetJob job_cancel = {0};
  CHECK(mt_asset_acquire_async(cancel_store, ktx_path, MT_ASSET_IMAGE,
                               &job_cancel) == MT_SUCCESS);
  CHECK(mt_asset_job_cancel(cancel_store, job_cancel) == MT_SUCCESS);
  CHECK(mt_resources_stats(cancel_store).loaded == 0 &&
        mt_resources_stats(cancel_store).current_bytes == 0);

  // Açık iş varken depo kapanışı sızıntısız temizlemeli.
  MtAssetJob job_dangling = {0};
  CHECK(mt_asset_acquire_async(cancel_store, ktx_path, MT_ASSET_IMAGE,
                               &job_dangling) == MT_SUCCESS);
  mt_resources_destroy(cancel_store);

  // 6. Aynı PNG verisinin asenkron yükleme süresi ve tepe bellek
  // karşılaştırması.
  MtResources *png_async_store = NULL;
  CHECK(mt_resources_create(fixtures, &png_async_store) == MT_SUCCESS);
  MtAssetJob job_png = {0};
  MtAsset png_async = {0};
  const uint64_t t_pa = now_ns();
  CHECK(mt_asset_acquire_async(png_async_store, "images/red.png",
                               MT_ASSET_IMAGE, &job_png) == MT_SUCCESS);
  CHECK(mt_asset_job_wait(png_async_store, job_png, &png_async) == MT_SUCCESS);
  const uint64_t png_async_ns = now_ns() - t_pa;
  const MtResourceStats png_async_stats = mt_resources_stats(png_async_store);
  CHECK(png_async_stats.peak_bytes == png_stats.peak_bytes);
  CHECK(mt_asset_release(png_async_store, png_async) == MT_SUCCESS);
  CHECK(mt_resources_stats(png_async_store).current_bytes == 0);

  printf("png_sync_ns=%llu png_peak=%zu | png_async_ns=%llu | "
         "ktx2_async_ns=%llu ktx2_peak=%zu\n",
         (unsigned long long)png_sync_ns, png_stats.peak_bytes,
         (unsigned long long)png_async_ns, (unsigned long long)ktx_async_ns,
         ktx_stats.peak_bytes);

  CHECK(mt_asset_release(ref, ref_png) == MT_SUCCESS);
  CHECK(mt_resources_stats(ref).current_bytes == 0);
  mt_resources_destroy(png_async_store);
  mt_resources_destroy(res);
  mt_resources_destroy(ref);
  mt_vfs_close(local);
  mt_vfs_close(fixtures);
  remove(ktx_path);
  remove(bad_path);
  return 0;
}
