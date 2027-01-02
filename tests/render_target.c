#include <mathot/mathot.h>
#include "check.h"
#include <string.h>

static const uint32_t swap_rb_spirv[] = {
    0x07230203, 0x00010600, 0x000d000b, 0x00000033, 0x00000000, 0x00020011,
    0x00000001, 0x0006000b, 0x00000001, 0x4c534c47, 0x6474732e, 0x3035342e,
    0x00000000, 0x0003000e, 0x00000000, 0x00000001, 0x0009000f, 0x00000004,
    0x00000004, 0x6e69616d, 0x00000000, 0x0000000c, 0x00000011, 0x0000001e,
    0x00000023, 0x00030010, 0x00000004, 0x00000007, 0x00030003, 0x00000002,
    0x000001c2, 0x000a0004, 0x475f4c47, 0x4c474f4f, 0x70635f45, 0x74735f70,
    0x5f656c79, 0x656e696c, 0x7269645f, 0x69746365, 0x00006576, 0x00080004,
    0x475f4c47, 0x4c474f4f, 0x6e695f45, 0x64756c63, 0x69645f65, 0x74636572,
    0x00657669, 0x00040005, 0x00000004, 0x6e69616d, 0x00000000, 0x00030005,
    0x00000009, 0x00007675, 0x00060005, 0x0000000c, 0x465f6c67, 0x43676172,
    0x64726f6f, 0x00000000, 0x00040005, 0x0000000f, 0x74736f50, 0x00004432,
    0x00050006, 0x0000000f, 0x00000000, 0x61726170, 0x0000736d, 0x00050006,
    0x0000000f, 0x00000001, 0x746e6974, 0x00000000, 0x00060006, 0x0000000f,
    0x00000002, 0x6f736572, 0x6974756c, 0x00006e6f, 0x00050006, 0x0000000f,
    0x00000003, 0x69676572, 0x00006e6f, 0x00030005, 0x00000011, 0x00006370,
    0x00030005, 0x0000001a, 0x00000063, 0x00040005, 0x0000001e, 0x63735f75,
    0x00656e65, 0x00050005, 0x00000023, 0x5f74756f, 0x6f6c6f63, 0x00000072,
    0x00040047, 0x0000000c, 0x0000000b, 0x0000000f, 0x00030047, 0x0000000f,
    0x00000002, 0x00050048, 0x0000000f, 0x00000000, 0x00000023, 0x00000000,
    0x00050048, 0x0000000f, 0x00000001, 0x00000023, 0x00000010, 0x00050048,
    0x0000000f, 0x00000002, 0x00000023, 0x00000020, 0x00050048, 0x0000000f,
    0x00000003, 0x00000023, 0x00000030, 0x00040047, 0x0000001e, 0x00000021,
    0x00000000, 0x00040047, 0x0000001e, 0x00000022, 0x00000000, 0x00040047,
    0x00000023, 0x0000001e, 0x00000000, 0x00020013, 0x00000002, 0x00030021,
    0x00000003, 0x00000002, 0x00030016, 0x00000006, 0x00000020, 0x00040017,
    0x00000007, 0x00000006, 0x00000002, 0x00040020, 0x00000008, 0x00000007,
    0x00000007, 0x00040017, 0x0000000a, 0x00000006, 0x00000004, 0x00040020,
    0x0000000b, 0x00000001, 0x0000000a, 0x0004003b, 0x0000000b, 0x0000000c,
    0x00000001, 0x0006001e, 0x0000000f, 0x0000000a, 0x0000000a, 0x0000000a,
    0x0000000a, 0x00040020, 0x00000010, 0x00000009, 0x0000000f, 0x0004003b,
    0x00000010, 0x00000011, 0x00000009, 0x00040015, 0x00000012, 0x00000020,
    0x00000001, 0x0004002b, 0x00000012, 0x00000013, 0x00000002, 0x00040020,
    0x00000014, 0x00000009, 0x0000000a, 0x00040020, 0x00000019, 0x00000007,
    0x0000000a, 0x00090019, 0x0000001b, 0x00000006, 0x00000001, 0x00000000,
    0x00000000, 0x00000000, 0x00000001, 0x00000000, 0x0003001b, 0x0000001c,
    0x0000001b, 0x00040020, 0x0000001d, 0x00000000, 0x0000001c, 0x0004003b,
    0x0000001d, 0x0000001e, 0x00000000, 0x00040020, 0x00000022, 0x00000003,
    0x0000000a, 0x0004003b, 0x00000022, 0x00000023, 0x00000003, 0x00040015,
    0x00000024, 0x00000020, 0x00000000, 0x0004002b, 0x00000024, 0x00000025,
    0x00000002, 0x00040020, 0x00000026, 0x00000007, 0x00000006, 0x0004002b,
    0x00000024, 0x00000029, 0x00000001, 0x0004002b, 0x00000024, 0x0000002c,
    0x00000000, 0x0004002b, 0x00000024, 0x0000002f, 0x00000003, 0x00050036,
    0x00000002, 0x00000004, 0x00000000, 0x00000003, 0x000200f8, 0x00000005,
    0x0004003b, 0x00000008, 0x00000009, 0x00000007, 0x0004003b, 0x00000019,
    0x0000001a, 0x00000007, 0x0004003d, 0x0000000a, 0x0000000d, 0x0000000c,
    0x0007004f, 0x00000007, 0x0000000e, 0x0000000d, 0x0000000d, 0x00000000,
    0x00000001, 0x00050041, 0x00000014, 0x00000015, 0x00000011, 0x00000013,
    0x0004003d, 0x0000000a, 0x00000016, 0x00000015, 0x0007004f, 0x00000007,
    0x00000017, 0x00000016, 0x00000016, 0x00000002, 0x00000003, 0x00050085,
    0x00000007, 0x00000018, 0x0000000e, 0x00000017, 0x0003003e, 0x00000009,
    0x00000018, 0x0004003d, 0x0000001c, 0x0000001f, 0x0000001e, 0x0004003d,
    0x00000007, 0x00000020, 0x00000009, 0x00050057, 0x0000000a, 0x00000021,
    0x0000001f, 0x00000020, 0x0003003e, 0x0000001a, 0x00000021, 0x00050041,
    0x00000026, 0x00000027, 0x0000001a, 0x00000025, 0x0004003d, 0x00000006,
    0x00000028, 0x00000027, 0x00050041, 0x00000026, 0x0000002a, 0x0000001a,
    0x00000029, 0x0004003d, 0x00000006, 0x0000002b, 0x0000002a, 0x00050041,
    0x00000026, 0x0000002d, 0x0000001a, 0x0000002c, 0x0004003d, 0x00000006,
    0x0000002e, 0x0000002d, 0x00050041, 0x00000026, 0x00000030, 0x0000001a,
    0x0000002f, 0x0004003d, 0x00000006, 0x00000031, 0x00000030, 0x00070050,
    0x0000000a, 0x00000032, 0x00000028, 0x0000002b, 0x0000002e, 0x00000031,
    0x0003003e, 0x00000023, 0x00000032, 0x000100fd, 0x00010038};

static size_t px_offset(const MtImage *img, unsigned x, unsigned y) {
  return ((size_t)y * img->width + x) * 4u;
}

static void check_ambient(MtRenderer *r) {
  const MtCamera2 cam = {.zoom = 1};
  const MtSpriteRegion quad = {.center = {160, 120},
                               .size = {64, 64},
                               .uv_max = {1, 1},
                               .tint = {1, 1, 1, 1},
                               .screen_space = true};
  MtLighting2D light = {.enabled = true, .ambient = {0, 1, 0, 1}};
  CHECK(mt_renderer_set_lighting2d(r, &light) == MT_SUCCESS);
  light.light_count = 4;
  CHECK(mt_renderer_set_lighting2d(r, &light) == MT_ERROR_INVALID_ARGUMENT);
  light.light_count = 1;
  CHECK(mt_renderer_set_lighting2d(r, &light) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_sprite_regions(r, cam, &quad, 1) == MT_SUCCESS);
  MtImage img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
  CHECK(img.rgba && img.width > 160 && img.height > 120);
  const size_t px = px_offset(&img, 160, 120);
  CHECK(img.rgba[px] == 0 && img.rgba[px + 1] > 240 && img.rgba[px + 2] == 0);
  mt_image_free(&img);
  CHECK(mt_renderer_set_lighting2d(r, NULL) == MT_SUCCESS);
}

static void check_blend_modes(MtRenderer *r) {
  const MtCamera2 cam = {.zoom = 1};
  const MtSpriteRegion base_and_mul[2] = {
      {.texture = {0},
       .center = {160, 120},
       .size = {80, 80},
       .uv_min = {0, 0},
       .uv_max = {1, 1},
       .tint = {1.0f, 1.0f, 0.5f, 1.0f},
       .screen_space = true,
       .filter = MT_FILTER_LINEAR,
       .blend = MT_BLEND_ALPHA},
      {.texture = {0},
       .center = {160, 120},
       .size = {80, 80},
       .uv_min = {0, 0},
       .uv_max = {1, 1},
       .tint = {0.25f, 1.0f, 1.0f, 1.0f},
       .screen_space = true,
       .filter = MT_FILTER_LINEAR,
       .blend = MT_BLEND_MULTIPLY},
  };
  CHECK(mt_renderer_sprite_regions(r, cam, base_and_mul, 2) == MT_SUCCESS);
  MtImage mul_img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &mul_img) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 2);
  const size_t mid = px_offset(&mul_img, 160, 120);
  CHECK(mul_img.rgba[mid] < mul_img.rgba[mid + 1]);
  CHECK(mul_img.rgba[mid] > 90 && mul_img.rgba[mid] < 180);
  CHECK(mul_img.rgba[mid + 1] > 240);
  CHECK(mul_img.rgba[mid + 2] > 160 && mul_img.rgba[mid + 2] < 210);
  mt_image_free(&mul_img);

  const MtSpriteRegion premul[1] = {{.texture = {0},
                                     .center = {160, 120},
                                     .size = {40, 40},
                                     .uv_min = {0, 0},
                                     .uv_max = {1, 1},
                                     .tint = {0.5f, 0.0f, 0.0f, 0.5f},
                                     .screen_space = true,
                                     .filter = MT_FILTER_LINEAR,
                                     .blend = MT_BLEND_PREMULTIPLIED}};
  CHECK(mt_renderer_sprite_regions(r, cam, premul, 1) == MT_SUCCESS);
  MtImage pm_img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &pm_img) == MT_SUCCESS);
  const size_t pm_mid = px_offset(&pm_img, 160, 120);
  CHECK(pm_img.rgba[pm_mid] > 160 && pm_img.rgba[pm_mid] < 210);
  CHECK(pm_img.rgba[pm_mid + 1] == 0);
  mt_image_free(&pm_img);
}

static void check_render_targets(MtRenderer *r) {
  const MtCamera2 cam = {.zoom = 1};
  MtRenderTarget bad = {0};
  CHECK(mt_render_target_create(r, 0, 64, &bad) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_render_target_create(r, 64, 0, &bad) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_end_target(r) == MT_ERROR_INVALID_ARGUMENT);

  MtRenderTarget rt = {0};
  CHECK(mt_render_target_create(r, 64, 64, &rt) == MT_SUCCESS);
  CHECK(rt.id != 0);
  const MtTexture rt_tex = mt_render_target_texture(r, rt);
  CHECK(rt_tex.id == rt.id);
  CHECK(mt_texture_release(r, rt_tex) == MT_ERROR_INVALID_ARGUMENT);

  /* Ana sahne kuyruğuna önceden çizim ekle: hedef geçişi bunu korumalı. */
  const MtSpriteRegion bg_quad = {.texture = {0},
                                  .center = {60, 120},
                                  .size = {80, 80},
                                  .uv_min = {0, 0},
                                  .uv_max = {1, 1},
                                  .tint = {0.0f, 1.0f, 0.0f, 1.0f},
                                  .screen_space = true,
                                  .filter = MT_FILTER_LINEAR,
                                  .blend = MT_BLEND_ALPHA};
  CHECK(mt_renderer_sprite_regions(r, cam, &bg_quad, 1) == MT_SUCCESS);

  /* Açık hedef varken present/release reddedilmeli. */
  CHECK(mt_renderer_begin_target(r, rt, (MtColor){0.2f, 0.2f, 0.2f, 1.0f}) ==
        MT_SUCCESS);
  CHECK(mt_render_target_release(r, rt) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) ==
        MT_ERROR_INVALID_ARGUMENT);

  /* Öz-örnekleme reddedilmeli. */
  const MtSpriteRegion self_reg = {.texture = rt_tex,
                                   .center = {32, 32},
                                   .size = {32, 32},
                                   .uv_min = {0, 0},
                                   .uv_max = {1, 1},
                                   .tint = {1, 1, 1, 1},
                                   .screen_space = true,
                                   .filter = MT_FILTER_NEAREST,
                                   .blend = MT_BLEND_ALPHA};
  CHECK(mt_renderer_sprite_regions(r, cam, &self_reg, 1) == MT_SUCCESS);
  CHECK(mt_renderer_end_target(r) == MT_ERROR_INVALID_ARGUMENT);

  /* Gerçek ışık/renk hedefini çiz. */
  CHECK(mt_renderer_begin_target(r, rt, (MtColor){0.0f, 0.0f, 0.0f, 1.0f}) ==
        MT_SUCCESS);
  const MtSpriteRegion rt_sprite = {.texture = {0},
                                    .center = {32, 32},
                                    .size = {48, 48},
                                    .uv_min = {0, 0},
                                    .uv_max = {1, 1},
                                    .tint = {1.0f, 0.0f, 0.0f, 1.0f},
                                    .screen_space = true,
                                    .filter = MT_FILTER_LINEAR,
                                    .blend = MT_BLEND_ADDITIVE};
  const MtLighting2D light = {.enabled = true,
                              .light_count = 1,
                              .lights = {{.radius = 0.625f,
                                          .intensity = 1,
                                          .color = {1, 1, 1, 1},
                                          .falloff = 1}}};
  CHECK(mt_renderer_set_lighting2d(r, &light) == MT_SUCCESS);
  CHECK(mt_renderer_sprite_regions(r, cam, &rt_sprite, 1) == MT_SUCCESS);
  CHECK(mt_renderer_end_target(r) == MT_SUCCESS);

  CHECK(mt_renderer_set_lighting2d(r, NULL) == MT_SUCCESS);

  /* Hem önceki ana sahne yeşili hem hedef dokusu kırmızı çizilmeli. */
  const MtSpriteRegion show_rt = {.texture = rt_tex,
                                  .center = {220, 120},
                                  .size = {64, 64},
                                  .uv_min = {0, 0},
                                  .uv_max = {1, 1},
                                  .tint = {1, 1, 1, 1},
                                  .screen_space = true,
                                  .filter = MT_FILTER_NEAREST,
                                  .blend = MT_BLEND_ALPHA};
  CHECK(mt_renderer_sprite_regions(r, cam, &show_rt, 1) == MT_SUCCESS);
  /* Kuyruktayken bırakmak güvenli olmalı. */
  const uint64_t destroyed_before = mt_renderer_stats(r).textures_destroyed;
  CHECK(mt_render_target_release(r, rt) == MT_SUCCESS);
  CHECK(mt_render_target_texture(r, rt).id == 0);

  MtImage img = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
  const size_t left_px = px_offset(&img, 60, 120);
  const size_t right_px = px_offset(&img, 220, 120);
  CHECK(img.rgba[left_px + 1] > 240 && img.rgba[left_px] == 0);
  CHECK(img.rgba[right_px] > 240 && img.rgba[right_px + 1] == 0);
  /* A square target must retain a circular light in a 4:3 window. */
  const int horizontal = img.rgba[px_offset(&img, 235, 120)];
  const int vertical = img.rgba[px_offset(&img, 220, 135)];
  CHECK(horizontal > 40 && horizontal < 220);
  CHECK(abs(horizontal - vertical) <= 3);
  CHECK(img.rgba[px_offset(&img, 242, 120)] == 0);
  mt_image_free(&img);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == destroyed_before + 1);
}

static void check_post_process(MtRenderer *r) {
  const MtCamera2 cam = {.zoom = 1};
  const MtPostProcess2 bad_cfg = {.effect = (MtPostEffect)99, .strength = 0.5f};
  CHECK(mt_renderer_post_process(r, bad_cfg) == MT_ERROR_INVALID_ARGUMENT);
  const uint32_t bad_magic[6] = {0x12345678, 0, 0, 0, 0, 0};
  CHECK(mt_renderer_post_shader(r, bad_magic, sizeof(bad_magic)) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_post_shader(r, bad_magic, 12) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_post_shader(r, bad_magic, 21) == MT_ERROR_INVALID_ARGUMENT);

  /* Bölge dışı (x=40) ham kırmızı kalmalı, bölge içi (x=220) NOIR gri olmalı.
   */
  const MtSpriteRegion red_fill = {.texture = {0},
                                   .center = {160, 120},
                                   .size = {320, 240},
                                   .uv_min = {0, 0},
                                   .uv_max = {1, 1},
                                   .tint = {1.0f, 0.0f, 0.0f, 1.0f},
                                   .screen_space = true,
                                   .filter = MT_FILTER_LINEAR,
                                   .blend = MT_BLEND_ALPHA};
  CHECK(mt_renderer_post_process(
            r, (MtPostProcess2){.effect = MT_POST_NOIR,
                                .strength = 1.0f,
                                .region = {160, 0, 160, 240}}) == MT_SUCCESS);
  CHECK(mt_renderer_sprite_regions(r, cam, &red_fill, 1) == MT_SUCCESS);
  MtImage noir = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &noir) == MT_SUCCESS);
  const size_t out_p = px_offset(&noir, 40, 120);
  const size_t in_p = px_offset(&noir, 220, 120);
  CHECK(noir.rgba[out_p] > 240 && noir.rgba[out_p + 1] == 0);
  CHECK(noir.rgba[in_p] == noir.rgba[in_p + 1] &&
        noir.rgba[in_p + 1] == noir.rgba[in_p + 2]);
  CHECK(noir.rgba[in_p] > 0 && noir.rgba[in_p] < 240);
  mt_image_free(&noir);

  /* Bloom ve CRT sıfır tint.a ile siyah ekran vermemeli. */
  const MtPostEffect fx_list[2] = {MT_POST_BLOOM_LITE, MT_POST_CRT};
  for (int i = 0; i < 2; ++i) {
    CHECK(mt_renderer_post_process(
              r, (MtPostProcess2){.effect = fx_list[i], .strength = 0.8f}) ==
          MT_SUCCESS);
    CHECK(mt_renderer_sprite_regions(r, cam, &red_fill, 1) == MT_SUCCESS);
    MtImage fx_img = {0};
    CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &fx_img) == MT_SUCCESS);
    const size_t center = px_offset(&fx_img, 160, 120);
    CHECK(fx_img.rgba[center] > 180);
    mt_image_free(&fx_img);
  }

  /* Özel SPIR-V R/B takas gölgelendiricisi. */
  CHECK(mt_renderer_post_process(r, (MtPostProcess2){0}) == MT_SUCCESS);
  CHECK(mt_renderer_post_shader(r, swap_rb_spirv, sizeof(swap_rb_spirv)) ==
        MT_SUCCESS);
  CHECK(mt_renderer_sprite_regions(r, cam, &red_fill, 1) == MT_SUCCESS);
  MtImage swapped = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &swapped) == MT_SUCCESS);
  const size_t spx = px_offset(&swapped, 160, 120);
  CHECK(swapped.rgba[spx] == 0 && swapped.rgba[spx + 2] > 240);
  mt_image_free(&swapped);

  /* NULL, 0 ile gömülü gölgelendiriciye geri dönülmeli. */
  CHECK(mt_renderer_post_shader(r, NULL, 0) == MT_SUCCESS);
  CHECK(mt_renderer_sprite_regions(r, cam, &red_fill, 1) == MT_SUCCESS);
  MtImage restored = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &restored) == MT_SUCCESS);
  const size_t rpx = px_offset(&restored, 160, 120);
  CHECK(restored.rgba[rpx] > 240 && restored.rgba[rpx + 2] == 0);
  mt_image_free(&restored);
}

int main(void) {
  MtWindow *w = NULL;
  MtRenderer *r = NULL;
  CHECK(mt_window_create(
            (MtWindowConfig){.title = "mathot rt", .width = 320, .height = 240},
            &w) == MT_SUCCESS);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
  check_ambient(r);
  check_blend_modes(r);
  check_render_targets(r);
  check_post_process(r);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  return 0;
}
