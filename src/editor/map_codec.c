#include "map_internal.h"
#ifdef MATHOT_HAS_FILES
#include <stb_image.h>
#endif

static int sextet(char c) {
  if (c >= 'A' && c <= 'Z')
    return c - 'A';
  if (c >= 'a' && c <= 'z')
    return c - 'a' + 26;
  if (c >= '0' && c <= '9')
    return c - '0' + 52;
  return c == '+' ? 62 : c == '/' ? 63 : -1;
}

/* Require canonical padding, allowing line wrapping in exported maps. */
static size_t unpack(const char *src, unsigned char *dst) {
  size_t n = 0;
  unsigned bits = 0, padding = 0, remainder = 0;
  for (; *src; ++src) {
    if (*src == ' ' || *src == '\r' || *src == '\n' || *src == '\t')
      continue;
    if (*src == '=') {
      if (++padding > 2)
        return 0;
      continue;
    }
    const int value = sextet(*src);
    if (padding || value < 0)
      return 0;
    remainder = (remainder << 6) | (unsigned)value;
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      dst[n++] = (unsigned char)(remainder >> bits);
      remainder &= (1U << bits) - 1U;
    }
  }
  return !remainder && bits == padding * 2 ? n : 0;
}

#ifdef MATHOT_HAS_FILES
typedef struct {
  const unsigned char *data;
  size_t size;
} Stream;

static uint32_t word(const unsigned char *p) {
  return p[0] | ((uint32_t)p[1] << 8U) | ((uint32_t)p[2] << 16U) |
         ((uint32_t)p[3] << 24U);
}

static uint32_t crc(Stream src) {
  uint32_t value = UINT32_MAX;
  for (size_t i = 0; i < src.size; ++i) {
    value ^= src.data[i];
    for (unsigned bit = 0; bit < 8; ++bit)
      value = (value >> 1U) ^ ((value & 1U) ? UINT32_C(0xedb88320) : 0U);
  }
  return ~value;
}

static uint32_t adler(Stream src) {
  uint32_t a = 1, b = 0;
  for (size_t i = 0; i < src.size; ++i) {
    a = (a + src.data[i]) % 65521U;
    b = (b + a) % 65521U;
  }
  return (b << 16U) | a;
}

static size_t gzip_header(Stream src) {
  const unsigned char *p = src.data;
  if (src.size < 19 || p[0] != 31 || p[1] != 139 || p[2] != 8 || (p[3] & 0xe0U))
    return 0;
  size_t i = 10;
  const size_t end = src.size - 8;
  if (p[3] & 4U) {
    if (end < i + 2)
      return 0;
    i += 2U + p[i] + ((size_t)p[i + 1] << 8U);
  }
  for (unsigned mask = 8; mask <= 16; mask *= 2) {
    if (!(p[3] & mask))
      continue;
    while (i < end && p[i])
      ++i;
    if (i >= end)
      return 0;
    ++i;
  }
  if (p[3] & 2U) {
    if (end < i + 2 ||
        (crc((Stream){p, i}) & 65535U) != (p[i] | ((uint32_t)p[i + 1] << 8U)))
      return 0;
    i += 2;
  }
  return i < end ? i : 0;
}

/* Use only the existing, fixed-buffer DEFLATE decoder. Validate the wrapper
 * and checksum here, without trusting the archive's claimed output size. */
static bool expand(Stream src, unsigned char *out, size_t n, bool gzip) {
  const unsigned char *p = src.data;
  size_t header = 2;
  uint32_t check;
  if (gzip) {
    header = gzip_header(src);
    if (!header || word(p + src.size - 4) != n)
      return false;
    check = word(p + src.size - 8);
  } else {
    if (src.size < 7 || (p[0] & 15U) != 8 || p[0] > 120 || (p[1] & 32U) ||
        (256U * p[0] + p[1]) % 31U != 0)
      return false;
    const unsigned char *tail = p + src.size - 4;
    check = ((uint32_t)tail[0] << 24U) | ((uint32_t)tail[1] << 16U) |
            ((uint32_t)tail[2] << 8U) | tail[3];
  }
  const size_t len = src.size - header - (gzip ? 8U : 4U);
  if (stbi_zlib_decode_noheader_buffer(
          (char *)out, (int)n, (const char *)(p + header), (int)len) != (int)n)
    return false;
  const Stream result = {out, n};
  return (gzip ? crc(result) : adler(result)) == check;
}
#endif

unsigned char *map_decode_grid(MapContext ctx, uint32_t cells,
                               const char *compression) {
  const size_t bytes = (size_t)cells * 4;
  const char *text = ctx.value->text;
  unsigned char *binary = malloc(strlen(text) + 1);
  if (!binary) {
    map_fail(ctx.map, MT_ERROR_OUT_OF_MEMORY, "Cannot allocate encoded layer.");
    return NULL;
  }
  const size_t size = unpack(text, binary);
  if (!size) {
    invalid(ctx.map, "Invalid Base64 data.");
  } else if (!*compression) {
    if (size == bytes)
      return binary;
    invalid(ctx.map, "Binary layer length does not match grid.");
#ifdef MATHOT_HAS_FILES
  } else if (same(compression, "zlib") || same(compression, "gzip")) {
    unsigned char *out = malloc(bytes);
    if (!out) {
      map_fail(ctx.map, MT_ERROR_OUT_OF_MEMORY,
               "Cannot allocate decoded layer.");
    } else if (expand((Stream){binary, size}, out, bytes,
                      same(compression, "gzip"))) {
      free(binary);
      return out;
    } else {
      free(out);
      invalid(ctx.map, "Invalid compressed layer, length or checksum.");
    }
#endif
  } else {
    unsupported(ctx.map,
                "Unsupported compression. Export as CSV or plain Base64.");
  }
  free(binary);
  return NULL;
}
