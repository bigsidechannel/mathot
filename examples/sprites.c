#include <mathot/mathot.h>
#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

// Dış varlık gerektirmeyen, yumuşak kenarlı birim disk.
static MtResult disk(MtRenderer *r, MtTexture *texture) {
  enum { SIDE = 256 };
  uint8_t pixels[SIDE * SIDE * 4];
  for (int y = 0; y < SIDE; ++y) {
    for (int x = 0; x < SIDE; ++x) {
      unsigned i = (unsigned)(y * SIDE + x) * 4;
      float u = ((float)x - 127.5f) / 127.5f;
      float v = ((float)y - 127.5f) / 127.5f;
      float radius = hypotf(u, v);
      float z = sqrtf(fmaxf(0, 1 - radius * radius));
      float light = fmaxf(0, 0.76f * u - 0.54f * v + 0.23f * z);
      float belt = sinf(26 * v + 3 * z + 0.5f * sinf(6 * u));
      float shade = 0.16f + 0.73f * light + 0.06f * belt * light +
                    0.14f * powf(radius, 20);
      pixels[i] = pixels[i + 1] = pixels[i + 2] =
          (uint8_t)(255 * fminf(1, shade));
      pixels[i + 3] =
          (uint8_t)(255 * fminf(1, fmaxf(0, (1 - radius) * 127.5f)));
    }
  }
  return mt_texture_create(r, (MtImage){SIDE, SIDE, pixels}, texture);
}

static MtSprite dot(MtTexture disk_id, MtVec2 center, float diameter,
                    MtColor color) {
  return (MtSprite){.texture = disk_id,
                    .center = center,
                    .size = {diameter, diameter},
                    .tint = color};
}

static bool frame(MtRenderer *r, MtTexture id, float t) {
  MtSprite sprites[800];
  size_t n = 0;
  const MtColor gold = {1, 0.55f, 0.18f, 1};
  const MtColor frost = {0.28f, 0.95f, 1, 1};
  for (unsigned i = 1; i <= 180; ++i) {
    float x = (float)(i * 269u % 1091u) - 545;
    float y = (float)(i * i * 71u % 631u) - 315;
    sprites[n++] =
        dot(id, (MtVec2){x, y}, 1 + (float)(i % 3),
            (MtColor){0.44f, 0.76f, 1, 0.65f + 0.30f * sinf(t + (float)i)});
  }
  for (unsigned i = 0; i < 480; ++i) {
    float a = 6.2831853f * (float)i / 480;
    if (a > 4.16f && a < 5.26f)
      continue;
    sprites[n++] = dot(id, (MtVec2){322 * cosf(a), 125 * sinf(a)}, 2,
                       (MtColor){0.3f, 0.6f, 1, 0.95f});
  }
  const MtVec2 moon = {322 * cosf(t), 125 * sinf(t)};
  if (moon.y >= 0)
    sprites[n++] = dot(id, moon, 42, gold);
  for (int i = 20; i > 0; --i)
    sprites[n++] = dot(id, (MtVec2){0, 0}, 306 + (float)i * 5,
                       (MtColor){0.04f, 0.3f, 0.9f, 0.035f});
  sprites[n++] = dot(id, (MtVec2){0, 0}, 302, frost);
  sprites[n++] =
      dot(id, (MtVec2){-2, -1}, 297, (MtColor){0.08f, 0.53f, 0.98f, 1});
  for (unsigned i = 0; i < 100; ++i) {
    float a = 4.16f + 1.1f * (float)i / 100;
    sprites[n++] = dot(id, (MtVec2){322 * cosf(a), 125 * sinf(a)}, 1.7f,
                       (MtColor){0.55f, 0.84f, 1, 0.95f});
  }
  if (moon.y < 0)
    sprites[n++] = dot(id, moon, 42, gold);
  const MtCamera2 camera = {.position = {18 * sinf(t), 0},
                            .zoom = 1 + 0.04f * cosf(t),
                            .radians = -0.24f};
  return mt_renderer_sprites(r, camera, sprites, n) == MT_SUCCESS &&
         mt_renderer_present(r, (MtColor){0.005f, 0.01f, 0.03f, 1}) ==
             MT_SUCCESS;
}

int main(int argc, char **argv) {
  const bool test = argc == 2 && strcmp(argv[1], "--test") == 0;
  MtWindow *w = NULL;
  MtRenderer *r = NULL;
  MtTexture id = {0};
  bool ok = mt_window_create((MtWindowConfig){.title = "mathot | Orbit",
                                              .width = 960,
                                              .height = 540},
                             &w) == MT_SUCCESS &&
            mt_renderer_create(w, &r) == MT_SUCCESS &&
            disk(r, &id) == MT_SUCCESS;
  bool closed = false;
  const uint64_t start = mt_time_ns();
  while (ok && !closed) {
    MtEvent event;
    while (mt_window_poll(w, &event))
      if (event.type == MT_EVENT_CLOSE)
        closed = true;
    if (closed)
      break;
    ok = frame(r, id, (float)(mt_time_ns() - start) * 1e-9f);
    if (mt_window_minimized(w))
      mt_delay_ms(20);
    if (test && mt_renderer_stats(r).frames >= 12) {
      printf("Draw calls: %u\n", mt_renderer_stats(r).draw_calls);
      ok = mt_renderer_stats(r).draw_calls == 1;
      break;
    }
  }
  if (id.id)
    mt_texture_release(r, id);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
