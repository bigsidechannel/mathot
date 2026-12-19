#include "view.h"
#include <math.h>
#include <stdlib.h>

// İki sahnenin dış dosya gerektirmeyen, katmanlı dağ ve göl manzarası.
enum { WIDTH = 640, HEIGHT = 360, SHORE = 220 };

typedef struct {
  float r, g, b;
} Rgb;

static Rgb mix(Rgb a, Rgb b, float t) {
  t = fminf(1, fmaxf(0, t));
  return (Rgb){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t,
               a.b + (b.b - a.b) * t};
}

static float wave(float x) {
  return sinf(x * 0.023f) + 0.45f * sinf(x * 0.057f) +
         0.18f * sinf(x * 0.143f) + 0.09f * sinf(x * 0.29f) +
         0.037f * sinf(x * 0.73f);
}

static void paint(uint8_t *pixels, bool night) {
  Rgb top = night ? (Rgb){8, 16, 51} : (Rgb){64, 39, 105};
  Rgb sky = night ? (Rgb){33, 94, 155} : (Rgb){224, 86, 103};
  Rgb glow = night ? (Rgb){107, 222, 220} : (Rgb){255, 186, 94};
  Rgb sun = night ? (Rgb){215, 255, 249} : (Rgb){255, 244, 173};
  Rgb dark = night ? (Rgb){4, 12, 32} : (Rgb){21, 14, 43};
  float cx = night ? 258 : 389;
  float cy = night ? 124 : 156;
  uint32_t seed = 17;
  for (unsigned y = 0; y < HEIGHT; ++y) {
    float v = (float)y / SHORE;
    float ripple = 8 * wave(13 * (float)y);
    for (unsigned x = 0; x < WIDTH; ++x) {
      seed = 1664525u * seed + 1013904223u;
      float u = (float)x, h = (float)y;
      float dx = u - cx;
      float d = hypotf(dx, h - cy);
      Rgb c = mix(mix(top, sky, v * 1.32f), glow, (v - 0.5f) * 2);
      c = mix(c, sun, 0.5f * expf(-d * d / 5400));
      if ((seed >> 22u) < (night ? 3u : 1u) && v < 0.62f)
        c = mix(c, sun, 0.75f - v);
      if (d < (night ? 26.0f : 38.0f))
        c = sun;
      if (y >= SHORE) {
        float depth = (h - SHORE) / (HEIGHT - SHORE);
        c = mix(mix(sky, glow, 0.6f), dark, 0.3f + depth);
        float distance = fabsf(dx + ripple);
        float stripe =
            0.45f + 0.28f * sinf(2.3f * h + sinf(u * 0.07f)) + ripple * 0.025f;
        c = mix(c, sun,
                stripe * (1 - depth) * expf(-distance / (32 + depth * 55)));
        if (distance < 32 + depth * 15 && stripe > 0.6f)
          c = mix(c, sun, 0.75f - depth);
      }
      for (unsigned layer = 0; layer < 4; ++layer) {
        float i = (float)layer;
        float peak = 197 + 24 * i - fabsf(dx) * (0.12f + i * 0.042f) -
                     (14 + 2 * i) * wave(u + 147 * i + (night ? 90.0f : 0.0f));
        if (h >= peak && h <= SHORE + 2 + i * 6)
          c = mix(dark, sky, 0.68f - i * 0.16f);
      }
      if (h > 362 - 0.28f * fabsf(u - 320) + 12 * wave(u + 25))
        c = dark;
      *pixels++ = (uint8_t)c.r;
      *pixels++ = (uint8_t)c.g;
      *pixels++ = (uint8_t)c.b;
      *pixels++ = 255;
    }
  }
}

MtResult landscape(MtRenderer *renderer, bool night, MtTexture *out) {
  uint8_t *rgba = malloc((size_t)WIDTH * HEIGHT * 4);
  if (!rgba)
    return MT_ERROR_OUT_OF_MEMORY;
  paint(rgba, night);
  MtResult result =
      mt_texture_create(renderer, (MtImage){WIDTH, HEIGHT, rgba}, out);
  free(rgba);
  return result;
}
