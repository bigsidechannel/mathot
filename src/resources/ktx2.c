#include "internal.h"
#include <stdlib.h>
#include <string.h>

// Khronos KTX 2.0 12 baytlık dosya imzası ve sabit başlık boyutu.
enum {
  KTX2_HEADER_BYTES = 80,
  KTX2_LEVEL_INDEX_BYTES = 24,
  KTX2_VK_FORMAT_R8G8B8A8_UNORM = 37,
  KTX2_VK_FORMAT_R8G8B8A8_SRGB = 43,
  KTX2_MAX_DIMENSION = 16384,
};

static const uint8_t ktx2_magic[12] = {0xABu, 0x4Bu, 0x54u, 0x58u,
                                       0x20u, 0x32u, 0x30u, 0xBBu,
                                       0x0Du, 0x0Au, 0x1Au, 0x0Au};

static uint32_t read_u32_le(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8u) | ((uint32_t)p[2] << 16u) |
         ((uint32_t)p[3] << 24u);
}

static uint64_t read_u64_le(const uint8_t *p) {
  return (uint64_t)read_u32_le(p) | ((uint64_t)read_u32_le(p + 4) << 32u);
}

bool mt_is_ktx2(const uint8_t *bytes, size_t size) {
  return bytes && size >= sizeof(ktx2_magic) &&
         memcmp(bytes, ktx2_magic, sizeof(ktx2_magic)) == 0;
}

MtResult mt_decode_ktx2(const uint8_t *bytes, size_t size, const char *path,
                        MtImage *out) {
  const char *op = path ? path : "ktx2";
  if (!bytes || !out || !mt_is_ktx2(bytes, size))
    return MT_FAIL(NULL, MT_ERROR_IO, "resources", op,
                   "Invalid KTX2 signature");
  if (size < KTX2_HEADER_BYTES + KTX2_LEVEL_INDEX_BYTES)
    return MT_FAIL(NULL, MT_ERROR_IO, "resources", op, "Truncated KTX2 header");

  const uint32_t vk_format = read_u32_le(bytes + 12);
  const uint32_t type_size = read_u32_le(bytes + 16);
  const uint32_t width = read_u32_le(bytes + 20);
  const uint32_t height = read_u32_le(bytes + 24);
  const uint32_t depth = read_u32_le(bytes + 28);
  const uint32_t layers = read_u32_le(bytes + 32);
  const uint32_t faces = read_u32_le(bytes + 36);
  const uint32_t levels = read_u32_le(bytes + 40);
  const uint32_t supercompression = read_u32_le(bytes + 44);

  if (vk_format != KTX2_VK_FORMAT_R8G8B8A8_UNORM &&
      vk_format != KTX2_VK_FORMAT_R8G8B8A8_SRGB)
    return MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "resources", op,
                   "Unsupported KTX2 format (RGBA8 required)");
  if (supercompression != 0)
    return MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "resources", op,
                   "Unsupported KTX2 supercompression");
  if (type_size != 1 || width == 0 || height == 0 ||
      width > KTX2_MAX_DIMENSION || height > KTX2_MAX_DIMENSION || depth != 0 ||
      layers > 1 || faces != 1)
    return MT_FAIL(NULL, MT_ERROR_IO, "resources", op,
                   "Invalid 2D KTX2 dimensions or layout");

  const uint64_t level_count = levels ? levels : 1u;
  if (level_count > (size - KTX2_HEADER_BYTES) / KTX2_LEVEL_INDEX_BYTES)
    return MT_FAIL(NULL, MT_ERROR_IO, "resources", op,
                   "Truncated KTX2 level index");

  // 0. mip seviyesi tam boyutlu RGBA8 piksellerini tutar.
  const uint8_t *level0 = bytes + KTX2_HEADER_BYTES;
  const uint64_t byte_offset = read_u64_le(level0);
  const uint64_t byte_length = read_u64_le(level0 + 8);
  const uint64_t uncompressed_length = read_u64_le(level0 + 16);
  const uint64_t expected = (uint64_t)width * (uint64_t)height * 4u;

  if (byte_length != expected || uncompressed_length != expected ||
      byte_offset < KTX2_HEADER_BYTES + level_count * KTX2_LEVEL_INDEX_BYTES ||
      byte_offset > size || byte_length > size - byte_offset)
    return MT_FAIL(NULL, MT_ERROR_IO, "resources", op,
                   "Invalid KTX2 level 0 data bounds");

  uint8_t *rgba = malloc((size_t)expected);
  if (!rgba)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", op,
                   "Cannot allocate KTX2 pixels");
  for (size_t i = 0; i < (size_t)expected; ++i)
    rgba[i] = bytes[byte_offset + i];
  *out = (MtImage){width, height, rgba};
  return MT_SUCCESS;
}
