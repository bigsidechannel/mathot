#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static bool write_rgba_png(const char *path, uint8_t r, uint8_t g, uint8_t b,
                           uint8_t a) {
  uint8_t px[16 * 16 * 4];
  for (size_t i = 0; i < 16u * 16u; ++i) {
    px[i * 4u + 0u] = r;
    px[i * 4u + 1u] = g;
    px[i * 4u + 2u] = b;
    px[i * 4u + 3u] = a;
  }
  SDL_Surface *surf =
      SDL_CreateSurfaceFrom(16, 16, SDL_PIXELFORMAT_RGBA32, px, 16 * 4);
  const bool ok = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  return ok;
}

static bool add_sprite_node(Studio *s, uint64_t id, const char *name,
                            const char *asset, MtVec2 pos, MtVec2 scale) {
  MtEditorNode n = {.id = id,
                    .visible = true,
                    .transform = {.translation = pos, .scale = scale}};
  SDL_strlcpy(n.name, name, sizeof n.name);
  SDL_strlcpy(n.asset, asset, sizeof n.asset);
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool capture_scene_frame(Studio *s, MtEditorScene *sc, MtRect full,
                                MtImage *out) {
  const MtColor clear = {.009f, .012f, .018f, 1.0f};
  for (int attempt = 0; attempt < 8; ++attempt) {
    if (!studio_draw_scene_only(s, sc, full))
      return false;
    if (mt_renderer_capture(s->renderer, clear, out) != MT_SUCCESS) {
      mt_image_free(out);
      return false;
    }
    if (out->rgba && out->width > 0 && out->height > 0)
      return true;
    mt_image_free(out);
    SDL_PumpEvents();
    SDL_Delay(16);
  }
  return false;
}

static bool find_bbox(const MtImage *img, bool want_red, int *x0_out,
                      int *y0_out, int *w_out, int *h_out) {
  int x0 = (int)img->width, y0 = (int)img->height, x1 = -1, y1 = -1;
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
      }
    }
  }
  if (x1 < x0 || y1 < y0)
    return false;
  *x0_out = x0;
  *y0_out = y0;
  *w_out = x1 - x0 + 1;
  *h_out = y1 - y0 + 1;
  return true;
}

bool studio_check_render2d(Studio *s, const char *project_dir) {
  if (!s || !s->renderer || !project_dir || !project_dir[0])
    return false;
  if (!studio_new_project(s, project_dir, "Cizim2D"))
    return false;
  char dir_assets[1024], dir_sprites[1050], path[1150];
  if (SDL_snprintf(dir_assets, sizeof dir_assets, "%s/assets", project_dir) >=
          (int)sizeof dir_assets ||
      SDL_snprintf(dir_sprites, sizeof dir_sprites, "%s/assets/sprites",
                   project_dir) >= (int)sizeof dir_sprites)
    return false;
  (void)SDL_CreateDirectory(dir_assets);
  (void)SDL_CreateDirectory(dir_sprites);

  struct AssetDef {
    const char *file;
    uint8_t r, g, b, a;
  };
  static const struct AssetDef kAssets[7] = {
      {"bg_dark.png", 16, 20, 28, 255}, {"layer_r.png", 255, 0, 0, 128},
      {"layer_g.png", 0, 255, 0, 128},  {"layer_b.png", 0, 0, 255, 128},
      {"solid_a.png", 255, 0, 0, 255},  {"solid_b.png", 0, 255, 0, 255},
      {"mover.png", 0, 0, 255, 255},
  };
  for (size_t i = 0; i < 7; ++i) {
    if (SDL_snprintf(path, sizeof path, "%s/%s", dir_sprites,
                     kAssets[i].file) >= (int)sizeof path ||
        !write_rgba_png(path, kAssets[i].r, kAssets[i].g, kAssets[i].b,
                        kAssets[i].a)) {
      fprintf(stderr, "render2d failed to write %s\n", kAssets[i].file);
      return false;
    }
  }
  studio_reload_assets(s);

  const MtRect full = {0.0f, 0.0f, (float)s->app.width, (float)s->app.height};
  const MtColor clear = {.009f, .012f, .018f, 1.0f};

  /* 1. Tam piksel kamera hareketinde çift/tek boyutlu nesne titreşimi (04.09)
   */
  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->sky = false;
  s->app.camera = (MtCamera2){.position = {0.0f, 0.0f}, .zoom = 48.0f};
  const uint64_t mover_id = 40;
  if (!add_sprite_node(s, 10, "Backdrop", "assets/sprites/bg_dark.png",
                       (MtVec2){0.0f, 0.0f}, (MtVec2){40.0f, 40.0f}) ||
      !add_sprite_node(s, 20, "StaticA", "assets/sprites/solid_a.png",
                       (MtVec2){-1.37f, 0.23f}, (MtVec2){1.0f, 1.0f}) ||
      !add_sprite_node(s, 30, "StaticB", "assets/sprites/solid_b.png",
                       (MtVec2){1.84f, -0.41f}, (MtVec2){0.73f, 0.73f}) ||
      !add_sprite_node(s, mover_id, "Mover", "assets/sprites/mover.png",
                       (MtVec2){0.0f, -2.5f}, (MtVec2){0.5f, 0.5f})) {
    fprintf(stderr, "render2d scene build failed\n");
    return false;
  }
  studio_camera2d_init(&s->camera2d);
  s->camera2d.pixel_perfect = true;
  s->camera2d.base_width = 320;
  s->camera2d.base_height = 180;
  s->camera2d.follow_node_id = (uint32_t)mover_id;
  s->camera2d.damping = 6.0f;
  s->camera2d.deadzone = (MtVec2){0.0f, 0.0f};
  if (!studio_runtime_start_play(s)) {
    fprintf(stderr, "render2d start play failed\n");
    return false;
  }

  enum { CAM_FRAMES = 24 };
  MtVec2 pos_a[CAM_FRAMES], pos_b[CAM_FRAMES];
  int wa[CAM_FRAMES], ha[CAM_FRAMES], wb[CAM_FRAMES], hb[CAM_FRAMES];
  for (int f = 0; f < CAM_FRAMES; ++f) {
    for (size_t i = 0; i < s->app.preview.runtime.count; ++i) {
      if (s->app.preview.runtime.nodes[i].id == mover_id) {
        s->app.preview.runtime.nodes[i].transform.translation.x += 0.037f;
        s->app.preview.runtime.nodes[i].transform.translation.y -= 0.019f;
        break;
      }
    }
    if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0)) {
      fprintf(stderr, "render2d advance failed at frame %d\n", f);
      return false;
    }
    MtImage img = {0};
    if (!capture_scene_frame(s, &s->app.preview.runtime, full, &img)) {
      fprintf(stderr, "render2d capture failed at frame %d\n", f);
      return false;
    }
    int ax = 0, ay = 0, bx = 0, by = 0;
    const bool got_a = find_bbox(&img, true, &ax, &ay, &wa[f], &ha[f]);
    const bool got_b = find_bbox(&img, false, &bx, &by, &wb[f], &hb[f]);
    mt_image_free(&img);
    if (!got_a || !got_b) {
      fprintf(stderr, "render2d bbox missing at frame %d (a=%d b=%d)\n", f,
              got_a ? 1 : 0, got_b ? 1 : 0);
      return false;
    }
    pos_a[f] = (MtVec2){(float)ax, (float)ay};
    pos_b[f] = (MtVec2){(float)bx, (float)by};
  }
  StudioPixelJitterReport rep_a, rep_b;
  studio_camera2d_measure_jitter(pos_a, pos_b, wa, ha, CAM_FRAMES, &rep_a);
  studio_camera2d_measure_jitter(pos_b, NULL, wb, hb, CAM_FRAMES, &rep_b);
  const float move_px = hypotf(pos_a[CAM_FRAMES - 1].x - pos_a[0].x,
                               pos_a[CAM_FRAMES - 1].y - pos_a[0].y);
  if (rep_a.width_jitter_px != 0 || rep_a.height_jitter_px != 0 ||
      rep_b.width_jitter_px != 0 || rep_b.height_jitter_px != 0 ||
      rep_a.max_rel_drift_px != 0.0f || rep_a.reversals != 0 ||
      rep_a.max_subpixel_err != 0.0f || move_px < 5.0f) {
    fprintf(stderr,
            "render2d jitter failed: a=(w=%d h=%d rel=%.3f rev=%d sub=%.3f) "
            "b=(w=%d h=%d) move=%.1f\n",
            rep_a.width_jitter_px, rep_a.height_jitter_px,
            (double)rep_a.max_rel_drift_px, rep_a.reversals,
            (double)rep_a.max_subpixel_err, rep_b.width_jitter_px,
            rep_b.height_jitter_px, (double)move_px);
    return false;
  }
  (void)mt_editor_preview_stop(&s->app.preview);
  s->app.playing = false;

  if (!studio_camera2d_save(&s->camera2d, s->scene_path)) {
    fprintf(stderr, "render2d .camera save failed\n");
    return false;
  }
  StudioCamera2D reloaded;
  studio_camera2d_init(&reloaded);
  if (studio_camera2d_load(&reloaded, s->scene_path) != 1 ||
      !reloaded.pixel_perfect) {
    fprintf(stderr, "render2d .camera reload failed\n");
    return false;
  }
  printf("RENDER2D_PIXELCAM_OK frames=%d w_jitter=0 h_jitter=0 rel_drift=0.000 "
         "reversals=0 move_px=%d\n",
         CAM_FRAMES, (int)roundf(move_px));

  /* 2. Toplu çizim çağrısı bütçesi (04.10) */
  s->camera2d.pixel_perfect = false;
  s->camera2d.follow_node_id = 0;
  s->app.scene.count = 0;
  for (int i = 0; i < 64; ++i) {
    char nm[32];
    SDL_snprintf(nm, sizeof nm, "Crowd_%d", i);
    const float cx = (float)(i % 8 - 4) * 1.2f;
    const float cy = (float)(i / 8 - 4) * 0.9f;
    if (!add_sprite_node(s, (uint64_t)(100 + i), nm,
                         "assets/sprites/solid_a.png", (MtVec2){cx, cy},
                         (MtVec2){0.6f, 0.6f}))
      return false;
  }
  studio_debug_init(&s->live_debugger);
  studio_debug_set_draw_budget(&s->live_debugger, 4U);
  if (mt_renderer_draw_budget(s->renderer, 4u) != MT_SUCCESS)
    return false;
  mt_renderer_draw_budget_reset(s->renderer);
  unsigned crowd_draws = 0u;
  for (int f = 0; f < 3; ++f) {
    if (!studio_draw_scene_only(s, &s->app.scene, full) ||
        mt_renderer_present(s->renderer, clear) != MT_SUCCESS)
      return false;
    crowd_draws = mt_renderer_stats(s->renderer).draw_calls;
    studio_debug_record_frame(&s->live_debugger, 1.0f, crowd_draws, 0U);
  }
  const StudioProfStats ok_st = studio_debug_compute_stats(&s->live_debugger);
  if (crowd_draws > 4u || mt_renderer_draw_budget_exceeded(s->renderer) != 0u ||
      ok_st.budget_exceeded != 0ULL || ok_st.over_budget) {
    fprintf(stderr, "render2d crowd budget failed: draws=%u ex=%llu dbg=%llu\n",
            crowd_draws,
            (unsigned long long)mt_renderer_draw_budget_exceeded(s->renderer),
            (unsigned long long)ok_st.budget_exceeded);
    return false;
  }

  s->app.scene.count = 0;
  static const char *const kAlt[3] = {"assets/sprites/solid_a.png",
                                      "assets/sprites/solid_b.png",
                                      "assets/sprites/mover.png"};
  for (int i = 0; i < 6; ++i) {
    char nm[32];
    SDL_snprintf(nm, sizeof nm, "Alt_%d", i);
    if (!add_sprite_node(s, (uint64_t)(200 + i), nm, kAlt[i % 3],
                         (MtVec2){(float)(i - 3) * 1.2f, 0.0f},
                         (MtVec2){0.8f, 0.8f}))
      return false;
  }
  studio_debug_init(&s->live_debugger);
  studio_debug_set_draw_budget(&s->live_debugger, 1U);
  if (mt_renderer_draw_budget(s->renderer, 1u) != MT_SUCCESS)
    return false;
  mt_renderer_draw_budget_reset(s->renderer);
  unsigned tight_draws = 0u;
  for (int f = 0; f < 2; ++f) {
    if (!studio_draw_scene_only(s, &s->app.scene, full) ||
        mt_renderer_present(s->renderer, clear) != MT_SUCCESS)
      return false;
    tight_draws = mt_renderer_stats(s->renderer).draw_calls;
    studio_debug_record_frame(&s->live_debugger, 1.0f, tight_draws, 0U);
  }
  const StudioProfStats bad_st = studio_debug_compute_stats(&s->live_debugger);
  if (tight_draws <= 1u ||
      mt_renderer_draw_budget_exceeded(s->renderer) != 2u ||
      bad_st.budget_exceeded != 2ULL || !bad_st.over_budget) {
    fprintf(stderr, "render2d tight budget failed: draws=%u ex=%llu dbg=%llu\n",
            tight_draws,
            (unsigned long long)mt_renderer_draw_budget_exceeded(s->renderer),
            (unsigned long long)bad_st.budget_exceeded);
    return false;
  }
  (void)mt_renderer_draw_budget(s->renderer, 0u);
  mt_renderer_draw_budget_reset(s->renderer);
  studio_debug_set_draw_budget(&s->live_debugger, 0U);
  printf("RENDER2D_BUDGET_OK crowd_draws=%u within_exceeded=0 tight_draws=%u "
         "tight_exceeded=2\n",
         crowd_draws, tight_draws);

  /* 3. Farklı pencere oranlarında saydam katman projesi (04.08) */
  s->app.scene.count = 0;
  studio_camera2d_init(&s->camera2d);
  if (!add_sprite_node(s, 300, "Backdrop", "assets/sprites/bg_dark.png",
                       (MtVec2){0.0f, 0.0f}, (MtVec2){40.0f, 40.0f}) ||
      !add_sprite_node(s, 301, "LayerRed", "assets/sprites/layer_r.png",
                       (MtVec2){0.0f, 0.0f}, (MtVec2){4.0f, 4.0f}) ||
      !add_sprite_node(s, 302, "LayerGreen", "assets/sprites/layer_g.png",
                       (MtVec2){0.0f, 0.0f}, (MtVec2){4.0f, 4.0f}) ||
      !add_sprite_node(s, 303, "LayerBlue", "assets/sprites/layer_b.png",
                       (MtVec2){0.0f, 0.0f}, (MtVec2){4.0f, 4.0f})) {
    return false;
  }
  if (!editor_save_current(s)) {
    fprintf(stderr, "render2d project save failed\n");
    return false;
  }
  fflush(stdout);
  return true;
}
