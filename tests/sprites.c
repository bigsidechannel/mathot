#include <mathot/mathot.h>
#include "check.h"
#include <string.h>
#include <math.h>

static MtImage render(MtRenderer *r, const MtTexture textures[2],
                      MtCamera2 camera) {
  MtSprite sprites[6] = {0};
  for (unsigned i = 0; i < 6; ++i) {
    sprites[i] = (MtSprite){.texture = textures[i == 3 || i == 4],
                            .center = {0, 0},
                            .size = {96, 64},
                            .tint = {1, 0, 0, 0.5f}};
  }
  sprites[3].tint = (MtColor){0, 1, 0, 0.5f};
  sprites[4].tint = (MtColor){0, 1, 0, 0.5f};
  sprites[5].tint = (MtColor){0, 0, 1, 0.5f};
  CHECK(mt_renderer_sprites(r, camera, sprites, 2) == MT_SUCCESS);
  CHECK(mt_renderer_sprites(r, camera, sprites + 2, 4) == MT_SUCCESS);
  for (unsigned i = 0; i < 6; ++i)
    sprites[i] = (MtSprite){0};
  CHECK(mt_renderer_sprites(r, camera, sprites, 1) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtImage image = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &image) == MT_SUCCESS);
  CHECK(image.rgba && image.width >= 200 && image.height >= 120);
  return image;
}

static MtVec2 simulate(MtRenderer *r, MtTexture texture, MtCamera2 camera) {
  MtInput *input = NULL;
  CHECK(mt_input_create(10, &input) == MT_SUCCESS);
  CHECK(mt_input_bind(input, 44, 0) == MT_SUCCESS);
  CHECK(mt_input_push(input, (MtKeyEvent){12, 44, true}) == MT_SUCCESS);
  MtStep step;
  MtSprite body = {.texture = texture, .size = {4, 4}, .tint = {1, 1, 1, 1}};
  while (mt_input_step(input, 100, &step)) {
    if (step.actions[0].held)
      body.center = mt_vec2_add(body.center, (MtVec2){2, 1});
    CHECK(mt_renderer_sprites(r, camera, &body, 1) == MT_SUCCESS);
  }
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  mt_input_destroy(input);
  return body.center;
}

// Gerçek piksel merkezlerinin ortalamasını hesaplanan konumla karşılaştır.
static void check_projection(MtRenderer *r, MtTexture texture, bool portrait) {
  const MtCamera2 camera = {{-8, 12}, 0.63f, 1.75f};
  const MtSprite marker = {.texture = texture,
                           .center = {27, 19},
                           .size = {16, 10},
                           .tint = {1, 1, 1, 1}};
  CHECK(mt_renderer_sprites(r, camera, &marker, 1) == MT_SUCCESS);
  MtImage image = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &image) == MT_SUCCESS);
  CHECK(portrait ? image.width < image.height : image.width > image.height);
  MtVec2 expected;
  CHECK(mt_camera2_world_to_screen(camera, image.width, image.height,
                                   marker.center, &expected) == MT_SUCCESS);
  double x = 0, y = 0, count = 0;
  for (uint32_t j = 0; j < image.height; ++j)
    for (uint32_t i = 0; i < image.width; ++i)
      if (image.rgba[((size_t)j * image.width + i) * 4] > 127) {
        x += i + 0.5;
        y += j + 0.5;
        ++count;
      }
  CHECK(count > 0);
  CHECK(fabs(x / count - expected.x) <= 0.5 &&
        fabs(y / count - expected.y) <= 0.5);
  mt_image_free(&image);
}

// #155: 256'dan fazla dokuda O(1) arama, kalıcı tanımlayıcı kümesi ve slot
// geri kazanım ömrünü doğrular.
static void check_descriptor_churn(MtRenderer *r) {
  enum { N = 300 };
  const uint64_t before = mt_renderer_stats(r).textures_destroyed;
  MtTexture list[N];
  MtSprite batch[N];
  uint8_t px[4] = {200, 180, 220, 255};
  const MtCamera2 cam = {.zoom = 1};
  for (unsigned i = 0; i < N; ++i) {
    px[0] = (uint8_t)(i & 0xFFU);
    CHECK(mt_texture_create(r, (MtImage){1, 1, px}, &list[i]) == MT_SUCCESS);
    batch[i] =
        (MtSprite){.texture = list[i],
                   .center = {(float)(i % 20) * 4.0f, (float)(i / 20) * 4.0f},
                   .size = {2.0f, 2.0f},
                   .tint = {1, 1, 1, 1},
                   .screen_space = true};
  }
  CHECK(mt_renderer_sprites(r, cam, batch, N) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == N);
  for (unsigned i = 0; i < N; i += 2) {
    CHECK(mt_texture_release(r, list[i]) == MT_SUCCESS);
    const MtSprite dead = batch[i];
    CHECK(mt_renderer_sprites(r, cam, &dead, 1) == MT_ERROR_INVALID_ARGUMENT);
  }
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == before + N / 2);
  for (unsigned i = 0; i < N; i += 2) {
    CHECK(mt_texture_create(r, (MtImage){1, 1, px}, &list[i]) == MT_SUCCESS);
    batch[i].texture = list[i];
  }
  CHECK(mt_renderer_sprites(r, cam, batch, N) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == N);
  for (unsigned i = 0; i < N; ++i)
    CHECK(mt_texture_release(r, list[i]) == MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == before + N + N / 2);
}

static void check_sprite_regions(MtRenderer *r) {
  /* 2x2 doku: sol-ust kirmizi, sag-alt yesil. */
  uint8_t atlas[16] = {
      255, 0, 0, 255, 0, 0, 255, 255, 255, 255, 0, 255, 0, 255, 0, 255,
  };
  MtTexture tex = {0};
  CHECK(mt_texture_create(r, (MtImage){2, 2, atlas}, &tex) == MT_SUCCESS);
  const MtCamera2 cam = {.zoom = 1};
  const MtSpriteRegion sub = {.texture = tex,
                              .center = {160, 120},
                              .size = {40, 40},
                              .uv_min = {0.5f, 0.5f},
                              .uv_max = {1.0f, 1.0f},
                              .tint = {1, 1, 1, 1},
                              .screen_space = true,
                              .filter = MT_FILTER_NEAREST,
                              .blend = MT_BLEND_ALPHA};
  MtImage img = {0};
  CHECK(mt_renderer_sprite_regions(r, cam, &sub, 1) == MT_SUCCESS);
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
  const size_t mid = ((size_t)(img.height / 2) * img.width + img.width / 2) * 4;
  CHECK(img.rgba[mid + 1] > 200 && img.rgba[mid] < 20 &&
        img.rgba[mid + 2] < 20);
  mt_image_free(&img);

  /* Toplamsal karisim: ust uste iki yari yesil -> daha parlak yesil. */
  const MtSpriteRegion add[2] = {
      {.texture = {0},
       .center = {160, 120},
       .size = {40, 40},
       .uv_min = {0, 0},
       .uv_max = {1, 1},
       .tint = {0, 0.4f, 0, 1},
       .screen_space = true,
       .filter = MT_FILTER_LINEAR,
       .blend = MT_BLEND_ADDITIVE},
      {.texture = {0},
       .center = {160, 120},
       .size = {40, 40},
       .uv_min = {0, 0},
       .uv_max = {1, 1},
       .tint = {0, 0.4f, 0, 1},
       .screen_space = true,
       .filter = MT_FILTER_LINEAR,
       .blend = MT_BLEND_ADDITIVE},
  };
  CHECK(mt_renderer_sprite_regions(r, cam, add, 1) == MT_SUCCESS);
  MtImage one = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &one) == MT_SUCCESS);
  CHECK(mt_renderer_sprite_regions(r, cam, add, 2) == MT_SUCCESS);
  MtImage two = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &two) == MT_SUCCESS);
  CHECK(two.rgba[mid + 1] > one.rgba[mid + 1]);
  mt_image_free(&one);
  mt_image_free(&two);

  /* Ayni dokudan 1024 bolge tek vkCmdDraw cagrisinda birlesmeli. */
  MtSpriteRegion crowd[1024];
  for (size_t i = 0; i < 1024; ++i) {
    crowd[i] = (MtSpriteRegion){
        .texture = tex,
        .center = {(float)(i % 32) * 8.0f, (float)(i / 32) * 6.0f},
        .size = {4.0f, 4.0f},
        .uv_min = {0.5f, 0.5f},
        .uv_max = {1.0f, 1.0f},
        .tint = {1, 1, 1, 1},
        .screen_space = true,
        .filter = MT_FILTER_NEAREST,
        .blend = MT_BLEND_ALPHA};
  }
  CHECK(mt_renderer_sprite_regions(r, cam, crowd, 1024) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 1);
  CHECK(mt_texture_release(r, tex) == MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
}

int main(void) {
  MtWindow *w = NULL;
  MtRenderer *r = NULL;
  CHECK(mt_window_create((MtWindowConfig){"mathot sprites", 320, 240}, &w) ==
        MT_SUCCESS);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
  uint8_t white[] = {255, 255, 255, 255};
  MtTexture textures[2];
  for (unsigned i = 0; i < 2; ++i)
    CHECK(mt_texture_create(r, (MtImage){1, 1, white}, &textures[i]) ==
          MT_SUCCESS);
  const MtCamera2 camera = {.zoom = 1};
  mt_renderer_batching(r, false);
  MtImage single = render(r, textures, camera);
  CHECK(mt_renderer_stats(r).draw_calls == 6);
  mt_renderer_batching(r, true);
  MtImage batch = render(r, textures, camera);
  CHECK(mt_renderer_stats(r).draw_calls == 3);
  CHECK(single.width == batch.width && single.height == batch.height);
  CHECK(memcmp(single.rgba, batch.rgba,
               (size_t)batch.width * batch.height * 4) == 0);
  const size_t mid =
      ((size_t)(batch.height / 2) * batch.width + batch.width / 2) * 4;
  // Son yarı saydam mavi katmanın altında iki yeşil ve üç kırmızı katman var.
  CHECK(batch.rgba[mid + 2] > batch.rgba[mid + 1] &&
        batch.rgba[mid + 1] > batch.rgba[mid] && batch.rgba[mid] > 0);
  const MtCamera2 moved = {
      .position = {70, 0}, .radians = 1.57079632679f, .zoom = 1.25f};
  MtImage shifted = render(r, textures, moved);
  CHECK(shifted.width == batch.width && shifted.height == batch.height);
  CHECK(shifted.rgba[mid + 2] == 0);
  CHECK(shifted.rgba[mid - ((size_t)shifted.width * 4 * 75) + 2] > 0);
  MtVec2 a = simulate(r, textures[0], camera);
  MtVec2 b = simulate(r, textures[0], moved);
  CHECK(a.x == 18 && a.y == 9 && a.x == b.x && a.y == b.y);
  check_projection(r, textures[0], false);
  mt_image_free(&single);
  mt_image_free(&batch);
  mt_image_free(&shifted);
  for (unsigned i = 0; i < 2; ++i)
    CHECK(mt_texture_release(r, textures[i]) == MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == 2);
  check_descriptor_churn(r);
  check_sprite_regions(r);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  CHECK(mt_window_create((MtWindowConfig){"mathot portrait", 240, 320}, &w) ==
        MT_SUCCESS);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
  CHECK(mt_texture_create(r, (MtImage){1, 1, white}, &textures[0]) ==
        MT_SUCCESS);
  check_projection(r, textures[0], true);
  CHECK(mt_texture_release(r, textures[0]) == MT_SUCCESS);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  return 0;
}
