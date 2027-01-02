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

// 04.10: Çizim çağrısı bütçesi, aşım sayacı ve sıfırlama.
static void check_draw_call_budget(MtRenderer *r) {
  CHECK(mt_renderer_draw_budget(NULL, 2) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_renderer_draw_budget_limit(NULL) == 0u);
  CHECK(mt_renderer_draw_budget_exceeded(NULL) == 0u);
  mt_renderer_draw_budget_reset(NULL);
  CHECK(mt_renderer_draw_budget_limit(r) == 0u);
  CHECK(mt_renderer_draw_budget_exceeded(r) == 0u);

  const uint64_t before = mt_renderer_stats(r).textures_destroyed;
  uint8_t white[4] = {255, 255, 255, 255};
  MtTexture tex[2] = {0};
  CHECK(mt_texture_create(r, (MtImage){1, 1, white}, &tex[0]) == MT_SUCCESS);
  CHECK(mt_texture_create(r, (MtImage){1, 1, white}, &tex[1]) == MT_SUCCESS);

  const MtCamera2 cam = {.zoom = 1};
  mt_renderer_batching(r, true);
  CHECK(mt_renderer_draw_budget(r, 2u) == MT_SUCCESS);
  CHECK(mt_renderer_draw_budget_limit(r) == 2u);

  MtSprite crowd[256];
  for (size_t i = 0; i < 256; ++i) {
    crowd[i] = (MtSprite){.texture = tex[0],
                          .center = {(float)(i % 16) * 8.0f + 8.0f,
                                     (float)(i / 16) * 8.0f + 8.0f},
                          .size = {4.0f, 4.0f},
                          .tint = {1, 1, 1, 1},
                          .screen_space = true};
  }
  CHECK(mt_renderer_sprites(r, cam, crowd, 256) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 1u);
  CHECK(mt_renderer_draw_budget_exceeded(r) == 0u);

  MtSprite alt[6];
  for (size_t i = 0; i < 6; ++i) {
    alt[i] = (MtSprite){.texture = tex[i & 1u],
                        .center = {160, 120},
                        .size = {40, 40},
                        .tint = {1, 1, 1, 1},
                        .screen_space = true};
  }
  CHECK(mt_renderer_sprites(r, cam, alt, 6) == MT_SUCCESS);
  MtImage over = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &over) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 6u);
  CHECK(mt_renderer_draw_budget_exceeded(r) == 1u);
  const size_t mid =
      ((size_t)(over.height / 2) * over.width + over.width / 2) * 4;
  CHECK(over.rgba[mid] > 200 && over.rgba[mid + 1] > 200 &&
        over.rgba[mid + 2] > 200);
  mt_image_free(&over);

  mt_renderer_batching(r, false);
  CHECK(mt_renderer_sprites(r, cam, crowd, 4) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 4u);
  CHECK(mt_renderer_draw_budget_exceeded(r) == 2u);

  mt_renderer_batching(r, true);
  CHECK(mt_renderer_sprites(r, cam, crowd, 4) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).draw_calls == 1u);
  CHECK(mt_renderer_draw_budget_exceeded(r) == 2u);

  mt_renderer_draw_budget_reset(r);
  CHECK(mt_renderer_draw_budget_exceeded(r) == 0u);
  CHECK(mt_renderer_draw_budget(r, 0u) == MT_SUCCESS);
  CHECK(mt_renderer_sprites(r, cam, alt, 6) == MT_SUCCESS);
  CHECK(mt_renderer_present(r, (MtColor){0, 0, 0, 1}) == MT_SUCCESS);
  CHECK(mt_renderer_draw_budget_exceeded(r) == 0u);

  CHECK(mt_texture_release(r, tex[0]) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex[1]) == MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == before + 2);
}

static bool scan_color_bbox(const MtImage *img, bool want_red, int *min_x,
                            int *max_x, int *min_y, int *max_y,
                            bool *has_fringe) {
  int x0 = (int)img->width, y0 = (int)img->height, x1 = -1, y1 = -1;
  bool fringe = false;
  for (uint32_t y = 0; y < img->height; ++y) {
    for (uint32_t x = 0; x < img->width; ++x) {
      const size_t off = ((size_t)y * img->width + x) * 4u;
      const uint8_t cr = img->rgba[off];
      const uint8_t cg = img->rgba[off + 1];
      const uint8_t cb = img->rgba[off + 2];
      const bool hit = want_red ? (cr > 200 && cg < 40 && cb < 40)
                                : (cg > 200 && cr < 40 && cb < 40);
      if (hit) {
        if ((int)x < x0)
          x0 = (int)x;
        if ((int)x > x1)
          x1 = (int)x;
        if ((int)y < y0)
          y0 = (int)y;
        if ((int)y > y1)
          y1 = (int)y;
      } else if (want_red && cr > 0 && cr <= 200 && cg < 40 && cb < 40) {
        fringe = true;
      }
    }
  }
  if (has_fringe)
    *has_fringe = fringe;
  if (x1 < x0 || y1 < y0)
    return false;
  *min_x = x0;
  *max_x = x1;
  *min_y = y0;
  *max_y = y1;
  return true;
}

// 04.09: Tam piksel kamera hareketinde boyut titreşimi ve göreli kayma sıfır.
static void check_pixel_perfect_camera_jitter(MtRenderer *r) {
  const uint64_t before = mt_renderer_stats(r).textures_destroyed;
  uint8_t red_px[4] = {255, 0, 0, 255};
  uint8_t green_px[4] = {0, 255, 0, 255};
  MtTexture tex_a = {0}, tex_b = {0};
  CHECK(mt_texture_create(r, (MtImage){1, 1, red_px}, &tex_a) == MT_SUCCESS);
  CHECK(mt_texture_create(r, (MtImage){1, 1, green_px}, &tex_b) == MT_SUCCESS);

  const MtVec2 pos_a = {-24.37f, 8.21f};
  const MtVec2 pos_b = {24.19f, -12.63f};
  int first_ax = 0, last_ax = 0, prev_ax = 0, prev_ay = 0;
  int rel_x0 = 0, rel_y0 = 0;
  for (int f = 0; f < 32; ++f) {
    const MtVec2 raw_cam = {0.37f * (float)f, -0.23f * (float)f};
    const MtCamera2 cam = {.position = {roundf(raw_cam.x), roundf(raw_cam.y)},
                           .zoom = 1.0f};
    const MtSpriteRegion regs[2] = {
        {.texture = tex_a,
         .center = {roundf(pos_a.x), roundf(pos_a.y)},
         .size = {16.0f, 16.0f},
         .uv_min = {0, 0},
         .uv_max = {1, 1},
         .tint = {1, 1, 1, 1},
         .screen_space = false,
         .filter = MT_FILTER_NEAREST,
         .blend = MT_BLEND_ALPHA},
        {.texture = tex_b,
         .center = {roundf(pos_b.x), roundf(pos_b.y)},
         .size = {16.0f, 16.0f},
         .uv_min = {0, 0},
         .uv_max = {1, 1},
         .tint = {1, 1, 1, 1},
         .screen_space = false,
         .filter = MT_FILTER_NEAREST,
         .blend = MT_BLEND_ALPHA}};
    CHECK(mt_renderer_sprite_regions(r, cam, regs, 2) == MT_SUCCESS);
    MtImage img = {0};
    CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &img) == MT_SUCCESS);
    int ax0, ax1, ay0, ay1, bx0, bx1, by0, by1;
    CHECK(scan_color_bbox(&img, true, &ax0, &ax1, &ay0, &ay1, NULL));
    CHECK(scan_color_bbox(&img, false, &bx0, &bx1, &by0, &by1, NULL));
    CHECK((ax1 - ax0 + 1) == 16 && (ay1 - ay0 + 1) == 16);
    CHECK((bx1 - bx0 + 1) == 16 && (by1 - by0 + 1) == 16);
    if (f == 0) {
      first_ax = ax0;
      rel_x0 = bx0 - ax0;
      rel_y0 = by0 - ay0;
    } else {
      CHECK((bx0 - ax0) == rel_x0 && (by0 - ay0) == rel_y0);
      const int dx = ax0 - prev_ax;
      const int dy = ay0 - prev_ay;
      CHECK((dx == -1 || dx == 0) && (dy == -1 || dy == 0));
    }
    prev_ax = ax0;
    prev_ay = ay0;
    last_ax = ax0;
    mt_image_free(&img);
  }
  CHECK(first_ax - last_ax >= 10);

  /* Negatif kontrol: kesirli kamera + 2x2 dama dokusunda doğrusal filtre ara
   * ton (fringe) üretmeli. */
  uint8_t checker_px[16] = {255, 0, 0, 255, 0,   0, 0, 255,
                            0,   0, 0, 255, 255, 0, 0, 255};
  MtTexture tex_checker = {0};
  CHECK(mt_texture_create(r, (MtImage){2, 2, checker_px}, &tex_checker) ==
        MT_SUCCESS);
  const MtCamera2 frac_cam = {.position = {0.37f, 0.23f}, .zoom = 1.0f};
  const MtSpriteRegion blur = {.texture = tex_checker,
                               .center = pos_a,
                               .size = {16.0f, 16.0f},
                               .uv_min = {0, 0},
                               .uv_max = {1, 1},
                               .tint = {1, 1, 1, 1},
                               .screen_space = false,
                               .filter = MT_FILTER_LINEAR,
                               .blend = MT_BLEND_ALPHA};
  CHECK(mt_renderer_sprite_regions(r, frac_cam, &blur, 1) == MT_SUCCESS);
  MtImage bimg = {0};
  CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &bimg) == MT_SUCCESS);
  int fx0, fx1, fy0, fy1;
  bool fringe = false;
  CHECK(scan_color_bbox(&bimg, true, &fx0, &fx1, &fy0, &fy1, &fringe));
  CHECK(fringe || (fx1 - fx0 + 1) > 16 || (fy1 - fy0 + 1) > 16);
  mt_image_free(&bimg);

  CHECK(mt_texture_release(r, tex_checker) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_a) == MT_SUCCESS);
  CHECK(mt_texture_release(r, tex_b) == MT_SUCCESS);
  CHECK(mt_renderer_wait(r) == MT_SUCCESS);
  CHECK(mt_renderer_stats(r).textures_destroyed == before + 3);
}

// 04.08: Farklı pencere oranlarında saydam katman ve karışım eşliği.
static void check_transparent_aspect_ratios(void) {
  static const uint32_t sizes[4][2] = {
      {320, 180}, {320, 240}, {240, 240}, {180, 320}};
  uint8_t ref_a[4] = {0}, ref_b[4] = {0};
  uint8_t white[4] = {255, 255, 255, 255};
  const MtCamera2 cam = {.position = {-10.0f, 5.0f}, .zoom = 1.0f};
  for (size_t s = 0; s < 4; ++s) {
    MtWindow *w = NULL;
    MtRenderer *r = NULL;
    CHECK(mt_window_create((MtWindowConfig){.title = "mathot aspect",
                                            .width = (int)sizes[s][0],
                                            .height = (int)sizes[s][1]},
                           &w) == MT_SUCCESS);
    CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
    MtTexture tex[2] = {0};
    CHECK(mt_texture_create(r, (MtImage){1, 1, white}, &tex[0]) == MT_SUCCESS);
    CHECK(mt_texture_create(r, (MtImage){1, 1, white}, &tex[1]) == MT_SUCCESS);
    const MtSpriteRegion layers[11] = {
        {tex[0],
         {0, 0},
         {40, 40},
         {0, 0},
         {1, 1},
         {1, 0, 0, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
        {tex[0],
         {0, 0},
         {40, 40},
         {0, 0},
         {1, 1},
         {1, 0, 0, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
        {tex[0],
         {0, 0},
         {40, 40},
         {0, 0},
         {1, 1},
         {1, 0, 0, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
        {tex[1],
         {0, 0},
         {40, 40},
         {0, 0},
         {1, 1},
         {0, 1, 0, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
        {tex[1],
         {0, 0},
         {40, 40},
         {0, 0},
         {1, 1},
         {0, 1, 0, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
        {tex[0],
         {0, 0},
         {40, 40},
         {0, 0},
         {1, 1},
         {0, 0, 1, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
        {tex[1],
         {0, 0},
         {40, 40},
         {0, 0},
         {1, 1},
         {0.15f, 0.15f, 0.0f, 1.0f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ADDITIVE},
        {tex[0],
         {0, 0},
         {40, 40},
         {0, 0},
         {1, 1},
         {0.0f, 0.2f, 0.0f, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_PREMULTIPLIED},
        {tex[0],
         {-30, 20},
         {32, 32},
         {0, 0},
         {1, 1},
         {1, 0, 0, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
        {tex[1],
         {-30, 20},
         {32, 32},
         {0, 0},
         {1, 1},
         {0, 1, 0, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
        {tex[0],
         {-30, 20},
         {32, 32},
         {0, 0},
         {1, 1},
         {0, 0, 1, 0.5f},
         0,
         false,
         MT_FILTER_LINEAR,
         MT_BLEND_ALPHA},
    };
    mt_renderer_batching(r, false);
    CHECK(mt_renderer_sprite_regions(r, cam, layers, 11) == MT_SUCCESS);
    MtImage unbatched = {0};
    CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &unbatched) ==
          MT_SUCCESS);
    const unsigned unbatched_draws = mt_renderer_stats(r).draw_calls;

    mt_renderer_batching(r, true);
    CHECK(mt_renderer_sprite_regions(r, cam, layers, 11) == MT_SUCCESS);
    MtImage batched = {0};
    CHECK(mt_renderer_capture(r, (MtColor){0, 0, 0, 1}, &batched) ==
          MT_SUCCESS);
    const unsigned batched_draws = mt_renderer_stats(r).draw_calls;
    CHECK(batched_draws < unbatched_draws);
    CHECK(unbatched.width == batched.width &&
          unbatched.height == batched.height);
    CHECK(memcmp(unbatched.rgba, batched.rgba,
                 (size_t)batched.width * batched.height * 4u) == 0);

    MtVec2 pta = {0}, ptb = {0};
    CHECK(mt_camera2_world_to_screen(cam, batched.width, batched.height,
                                     (MtVec2){0, 0}, &pta) == MT_SUCCESS);
    CHECK(mt_camera2_world_to_screen(cam, batched.width, batched.height,
                                     (MtVec2){-30, 20}, &ptb) == MT_SUCCESS);
    const size_t off_a =
        ((size_t)(uint32_t)pta.y * batched.width + (uint32_t)pta.x) * 4u;
    const size_t off_b =
        ((size_t)(uint32_t)ptb.y * batched.width + (uint32_t)ptb.x) * 4u;
    const size_t off_c = (4u * batched.width + 4u) * 4u;
    CHECK(batched.rgba[off_c] == 0 && batched.rgba[off_c + 1] == 0 &&
          batched.rgba[off_c + 2] == 0 && batched.rgba[off_c + 3] == 255);
    CHECK(batched.rgba[off_b + 2] > batched.rgba[off_b + 1] &&
          batched.rgba[off_b + 1] > batched.rgba[off_b] &&
          batched.rgba[off_b] > 0);
    if (s == 0) {
      memcpy(ref_a, batched.rgba + off_a, 4u);
      memcpy(ref_b, batched.rgba + off_b, 4u);
    } else {
      CHECK(memcmp(ref_a, batched.rgba + off_a, 4u) == 0);
      CHECK(memcmp(ref_b, batched.rgba + off_b, 4u) == 0);
    }
    mt_image_free(&unbatched);
    mt_image_free(&batched);
    CHECK(mt_texture_release(r, tex[0]) == MT_SUCCESS);
    CHECK(mt_texture_release(r, tex[1]) == MT_SUCCESS);
    CHECK(mt_renderer_wait(r) == MT_SUCCESS);
    CHECK(mt_renderer_stats(r).textures_destroyed == 2u);
    mt_renderer_destroy(r);
    mt_window_destroy(w);
  }
}

int main(void) {
  MtWindow *w = NULL;
  MtRenderer *r = NULL;
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot sprites",
                                          .width = 320,
                                          .height = 240},
                         &w) == MT_SUCCESS);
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
  check_draw_call_budget(r);
  check_pixel_perfect_camera_jitter(r);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  CHECK(mt_window_create((MtWindowConfig){.title = "mathot portrait",
                                          .width = 240,
                                          .height = 320},
                         &w) == MT_SUCCESS);
  CHECK(mt_renderer_create(w, &r) == MT_SUCCESS);
  CHECK(mt_texture_create(r, (MtImage){1, 1, white}, &textures[0]) ==
        MT_SUCCESS);
  check_projection(r, textures[0], true);
  CHECK(mt_texture_release(r, textures[0]) == MT_SUCCESS);
  mt_renderer_destroy(r);
  mt_window_destroy(w);
  check_transparent_aspect_ratios();
  return 0;
}
