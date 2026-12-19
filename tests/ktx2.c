#include <mathot/mathot.h>
#include "check.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

typedef struct {
  uint32_t vk_format;
  uint32_t type_size;
  uint32_t width;
  uint32_t height;
  uint32_t depth;
  uint32_t layers;
  uint32_t faces;
  uint32_t levels;
  uint32_t supercompression;
  size_t declared_length;
  uint64_t extra_offset;
} Ktx2Header;

static void write_file(const char *path, const uint8_t *data, size_t size) {
  FILE *f = fopen(path, "wb");
  CHECK(f);
  CHECK(fwrite(data, 1, size, f) == size);
  CHECK(fclose(f) == 0);
}

static void write_ktx2(const char *path, Ktx2Header h, const uint8_t *pixels,
                       size_t pixel_bytes) {
  const uint32_t level_count = h.levels ? h.levels : 1u;
  const size_t prefix = 80u + (size_t)level_count * 24u;
  const size_t total = prefix + pixel_bytes;
  uint8_t *buf = calloc(1, total);
  CHECK(buf);
  static const uint8_t magic[12] = {0xABu, 0x4Bu, 0x54u, 0x58u, 0x20u, 0x32u,
                                    0x30u, 0xBBu, 0x0Du, 0x0Au, 0x1Au, 0x0Au};
  for (size_t i = 0; i < 12u; ++i)
    buf[i] = magic[i];
  put_u32_le(buf + 12, h.vk_format);
  put_u32_le(buf + 16, h.type_size);
  put_u32_le(buf + 20, h.width);
  put_u32_le(buf + 24, h.height);
  put_u32_le(buf + 28, h.depth);
  put_u32_le(buf + 32, h.layers);
  put_u32_le(buf + 36, h.faces);
  put_u32_le(buf + 40, h.levels);
  put_u32_le(buf + 44, h.supercompression);
  put_u64_le(buf + 80, (uint64_t)prefix + h.extra_offset);
  put_u64_le(buf + 88, (uint64_t)h.declared_length);
  put_u64_le(buf + 96, (uint64_t)h.declared_length);
  for (size_t i = 0; i < pixel_bytes; ++i)
    buf[prefix + i] = pixels[i];
  write_file(path, buf, total);
  free(buf);
}

int main(void) {
  const char *ok_srgb = "mathot-ktx2-srgb.ktx2";
  const char *ok_unorm = "mathot-ktx2-unorm.ktx2";
  const char *bad_file = "mathot-ktx2-bad.ktx2";

  const uint8_t rgba_2x2[16] = {255, 0, 0,   255, 0,   255, 0,  255,
                                0,   0, 255, 255, 128, 64,  32, 200};
  const Ktx2Header base = {.vk_format = 43,
                           .type_size = 1,
                           .width = 2,
                           .height = 2,
                           .depth = 0,
                           .layers = 0,
                           .faces = 1,
                           .levels = 2,
                           .supercompression = 0,
                           .declared_length = sizeof(rgba_2x2)};
  write_ktx2(ok_srgb, base, rgba_2x2, sizeof(rgba_2x2));

  Ktx2Header unorm = base;
  unorm.vk_format = 37;
  unorm.levels = 1;
  write_ktx2(ok_unorm, unorm, rgba_2x2, sizeof(rgba_2x2));

  MtVfs *vfs = NULL;
  MtResources *res = NULL;
  CHECK(mt_vfs_open(".", &vfs) == MT_SUCCESS);
  CHECK(mt_resources_create(vfs, &res) == MT_SUCCESS);

  // 1. Geçerli sRGB (2 mip seviyeli) ve UNORM KTX2 yükleme.
  MtAsset a_srgb = {0}, a_unorm = {0};
  CHECK(mt_asset_acquire(res, ok_srgb, MT_ASSET_IMAGE, &a_srgb) == MT_SUCCESS);
  CHECK(mt_asset_acquire(res, ok_unorm, MT_ASSET_IMAGE, &a_unorm) ==
        MT_SUCCESS);
  const MtImage *img_srgb = mt_asset_image(res, a_srgb);
  const MtImage *img_unorm = mt_asset_image(res, a_unorm);
  CHECK(img_srgb && img_srgb->width == 2 && img_srgb->height == 2);
  CHECK(img_unorm && img_unorm->width == 2 && img_unorm->height == 2);
  CHECK(memcmp(img_srgb->rgba, rgba_2x2, sizeof(rgba_2x2)) == 0);
  CHECK(memcmp(img_unorm->rgba, rgba_2x2, sizeof(rgba_2x2)) == 0);

  // 2. Hatalı içerik: kesilmiş başlık.
  const uint8_t truncated[20] = {0xABu, 0x4Bu, 0x54u, 0x58u, 0x20u, 0x32u,
                                 0x30u, 0xBBu, 0x0Du, 0x0Au, 0x1Au, 0x0Au};
  write_file(bad_file, truncated, sizeof(truncated));
  MtAsset bad = {0};
  CHECK(mt_asset_acquire(res, bad_file, MT_ASSET_IMAGE, &bad) == MT_ERROR_IO);

  // 3. Desteklenmeyen vkFormat.
  Ktx2Header bad_fmt = base;
  bad_fmt.vk_format = 99;
  write_ktx2(bad_file, bad_fmt, rgba_2x2, sizeof(rgba_2x2));
  CHECK(mt_asset_acquire(res, bad_file, MT_ASSET_IMAGE, &bad) ==
        MT_ERROR_UNSUPPORTED);

  // 4. Desteklenmeyen supercompressionScheme.
  Ktx2Header bad_comp = base;
  bad_comp.supercompression = 2;
  write_ktx2(bad_file, bad_comp, rgba_2x2, sizeof(rgba_2x2));
  CHECK(mt_asset_acquire(res, bad_file, MT_ASSET_IMAGE, &bad) ==
        MT_ERROR_UNSUPPORTED);

  // 5. Geçersiz 3D / taşan offset.
  Ktx2Header bad_depth = base;
  bad_depth.depth = 2;
  write_ktx2(bad_file, bad_depth, rgba_2x2, sizeof(rgba_2x2));
  CHECK(mt_asset_acquire(res, bad_file, MT_ASSET_IMAGE, &bad) == MT_ERROR_IO);

  Ktx2Header bad_off = base;
  bad_off.extra_offset = 8;
  write_ktx2(bad_file, bad_off, rgba_2x2, sizeof(rgba_2x2));
  CHECK(mt_asset_acquire(res, bad_file, MT_ASSET_IMAGE, &bad) == MT_ERROR_IO);

  // 6. Bozuk KTX2 yenilemesinde önceki görüntü korunmalı.
  write_file(ok_srgb, truncated, sizeof(truncated));
  CHECK(mt_resources_refresh(res) == MT_ERROR_IO);
  const MtImage *preserved = mt_asset_image(res, a_srgb);
  CHECK(preserved && preserved->width == 2 &&
        memcmp(preserved->rgba, rgba_2x2, sizeof(rgba_2x2)) == 0);

  CHECK(mt_asset_release(res, a_srgb) == MT_SUCCESS);
  CHECK(mt_asset_release(res, a_unorm) == MT_SUCCESS);
  CHECK(mt_resources_stats(res).loaded == 2 &&
        mt_resources_stats(res).released == 2);

  mt_resources_destroy(res);
  mt_vfs_close(vfs);
  remove(ok_srgb);
  remove(ok_unorm);
  remove(bad_file);
  return 0;
}
