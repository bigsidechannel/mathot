#include "studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

static double now_ms(void) {
  return (double)SDL_GetPerformanceCounter() * 1000.0 /
         (double)SDL_GetPerformanceFrequency();
}

static size_t current_rss_kb(void) {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS pmc = {0};
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
    return (size_t)(pmc.WorkingSetSize / 1024U);
  return 0;
#else
  FILE *fp = fopen("/proc/self/status", "r");
  if (!fp)
    return 0;
  char line[256];
  size_t kb = 0;
  while (fgets(line, sizeof(line), fp)) {
    unsigned long long v = 0;
    if (sscanf(line, "VmRSS: %llu kB", &v) == 1) {
      kb = (size_t)v;
      break;
    }
  }
  fclose(fp);
  return kb;
#endif
}

static int cmp_double(const void *a, const void *b) {
  const double da = *(const double *)a;
  const double db = *(const double *)b;
  return (da > db) - (da < db);
}

bool studio_check_perf(Studio *s, int step, const char *proj_dir, int count) {
  if (count < 1 || count > 2048)
    return false;
  if (step == 0) {
    if (!studio_new_project(s, proj_dir, "Perf Sahne"))
      return false;
    const char *assets[3] = {"sprites/player.png", "sprites/box.png",
                             "sprites/goal.png"};
    const int cols = 16;
    for (int i = 0; i < count; ++i) {
      const float x = (float)(i % cols - cols / 2) * 0.9f;
      const float y = (float)(i / cols - count / (cols * 2)) * 0.9f;
      MtEditorNode n = {
          .id = s->app.next_id++,
          .visible = true,
          .transform = {.translation = {x, y}, .scale = {0.75f, 0.75f}},
      };
      SDL_snprintf(n.name, sizeof(n.name), "Nesne_%d", i + 1);
      SDL_strlcpy(n.asset, assets[i % 3], sizeof(n.asset));
      if (mt_editor_scene_add(&s->app.scene, n) != MT_SUCCESS)
        return false;
    }
    return mt_editor_scene_save(&s->app.scene, s->scene_path) == MT_SUCCESS &&
           studio_tiles_save(&s->tiles, s->scene_path) &&
           studio_rules_save(s->studio_rules, s->studio_rule_count,
                             s->scene_path);
  }
  if (step == 1) {
    const double t0 = now_ms();
    if (!studio_open_project(s, proj_dir))
      return false;
    const double open_ms = now_ms() - t0;

    const double s0 = now_ms();
    const int picks = 100;
    for (int i = 0; i < picks; ++i) {
      const MtEditorNode *n =
          &s->app.scene.nodes[(size_t)i % s->app.scene.count];
      const MtVec2 scr = {
          s->layout.viewport.x + s->layout.viewport.width * 0.5f +
              (n->transform.translation.x - s->app.camera.position.x) *
                  s->app.camera.zoom,
          s->layout.viewport.y + s->layout.viewport.height * 0.5f -
              (n->transform.translation.y - s->app.camera.position.y) *
                  s->app.camera.zoom,
      };
      mt_editor_app_click(&s->app, scr);
    }
    const double select_ms = (now_ms() - s0) / (double)picks;

    const double w0 = now_ms();
    const bool saved =
        mt_editor_scene_save(&s->app.scene, s->scene_path) == MT_SUCCESS &&
        studio_tiles_save(&s->tiles, s->scene_path) &&
        studio_rules_save(s->studio_rules, s->studio_rule_count, s->scene_path);
    const double save_ms = now_ms() - w0;
    if (!saved)
      return false;

    double frame_ms[60] = {0};
    for (int i = 0; i < 60; ++i) {
      const double f0 = now_ms();
      if (!studio_draw(s) ||
          mt_renderer_present(s->renderer, (MtColor){.010f, .012f, .016f, 1}) !=
              MT_SUCCESS)
        return false;
      frame_ms[i] = now_ms() - f0;
    }
    qsort(frame_ms, 60, sizeof(double), cmp_double);
    const double p50 = frame_ms[30];
    const double p95 = frame_ms[57];
    const size_t rss_kb = current_rss_kb();
    printf("PERF_OK nodes=%zu open_ms=%.3f select_ms=%.4f save_ms=%.3f "
           "frame_p50_ms=%.3f frame_p95_ms=%.3f rss_mb=%.2f\n",
           s->app.scene.count, open_ms, select_ms, save_ms, p50, p95,
           (double)rss_kb / 1024.0);
    fflush(stdout);
    return true;
  }
  return true;
}

/* Test-only fixture yardımcıları (#155): 32x32 PNG ve 128x32 atlas şeridi. */
static bool write_solid_pattern_png(const char *path, int w, int h, Uint8 r,
                                    Uint8 g, Uint8 b) {
  SDL_Surface *surf = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32);
  if (!surf)
    return false;
  Uint8 *px = (Uint8 *)surf->pixels;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < w; ++x) {
      Uint8 *p = px + y * surf->pitch + x * 4;
      const bool border = x < 2 || y < 2 || x >= w - 2 || y >= h - 2;
      p[0] = border ? 240 : r;
      p[1] = border ? 245 : g;
      p[2] = border ? 250 : b;
      p[3] = 255;
    }
  }
  const bool ok = SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  return ok;
}

static bool write_atlas_sheet_png(const char *path, const Uint8 colors[4][3]) {
  SDL_Surface *surf = SDL_CreateSurface(128, 32, SDL_PIXELFORMAT_RGBA32);
  if (!surf)
    return false;
  Uint8 *px = (Uint8 *)surf->pixels;
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 128; ++x) {
      const int cell = x / 32;
      const int lx = x % 32;
      const bool border = lx < 2 || y < 2 || lx >= 30 || y >= 30;
      Uint8 *p = px + y * surf->pitch + x * 4;
      p[0] = border ? 245 : colors[cell][0];
      p[1] = border ? 245 : colors[cell][1];
      p[2] = border ? 245 : colors[cell][2];
      p[3] = 255;
    }
  }
  const bool ok = SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  return ok;
}

static bool write_text_file(const char *path, const char *text) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const size_t len = SDL_strlen(text);
  const bool written = fwrite(text, 1, len, fp) == len;
  const bool closed = fclose(fp) == 0;
  return written && closed;
}

bool studio_build_frame_perf_fixture(Studio *s, const char *proj_dir) {
  /* Test-only fixture kurulumu: 128 nesne, 16 animasyon klibi (8 PNG + 8
   * Atlas), 32 boyalı karo ve 3 deterministik kural. */
  if (!s || !proj_dir || !proj_dir[0])
    return false;
  if (!studio_new_project(s, proj_dir, "Perf 2D MultiAnim"))
    return false;

  char assets_dir[1100];
  if (SDL_snprintf(assets_dir, sizeof(assets_dir), "%s/assets", proj_dir) >=
          (int)sizeof(assets_dir) ||
      !SDL_CreateDirectory(assets_dir))
    return false;

  static const Uint8 png_cols[4][3] = {
      {220, 64, 64}, {64, 200, 96}, {64, 140, 235}, {235, 190, 56}};
  for (int i = 0; i < 4; ++i) {
    char p[1200];
    SDL_snprintf(p, sizeof(p), "%s/anim_png_%d.png", assets_dir, i);
    if (!write_solid_pattern_png(p, 32, 32, png_cols[i][0], png_cols[i][1],
                                 png_cols[i][2]))
      return false;
  }

  static const Uint8 sheet_a_cols[4][3] = {
      {190, 70, 220}, {70, 210, 210}, {235, 130, 50}, {130, 220, 70}};
  static const Uint8 sheet_b_cols[4][3] = {
      {235, 85, 145}, {95, 170, 245}, {225, 220, 75}, {90, 225, 165}};
  char p_sa[1200], p_sb[1200], p_aa[1200], p_ab[1200];
  SDL_snprintf(p_sa, sizeof(p_sa), "%s/sheet_a.png", assets_dir);
  SDL_snprintf(p_sb, sizeof(p_sb), "%s/sheet_b.png", assets_dir);
  SDL_snprintf(p_aa, sizeof(p_aa), "%s/atlas_a.atlas.json", assets_dir);
  SDL_snprintf(p_ab, sizeof(p_ab), "%s/atlas_b.atlas.json", assets_dir);
  if (!write_atlas_sheet_png(p_sa, sheet_a_cols) ||
      !write_atlas_sheet_png(p_sb, sheet_b_cols))
    return false;

  static const char *const atlas_a_json =
      "{\n"
      "  \"format\": \"mathot-atlas-v1\",\n"
      "  \"image\": \"sheet_a.png\",\n"
      "  \"cell_w\": 32, \"cell_h\": 32, \"margin\": 0, \"spacing\": 0,\n"
      "  \"frames\": [\n"
      "    {\"id\": \"f0\", \"x\": 0, \"y\": 0, \"w\": 32, \"h\": 32},\n"
      "    {\"id\": \"f1\", \"x\": 32, \"y\": 0, \"w\": 32, \"h\": 32},\n"
      "    {\"id\": \"f2\", \"x\": 64, \"y\": 0, \"w\": 32, \"h\": 32},\n"
      "    {\"id\": \"f3\", \"x\": 96, \"y\": 0, \"w\": 32, \"h\": 32}\n"
      "  ]\n"
      "}\n";
  static const char *const atlas_b_json =
      "{\n"
      "  \"format\": \"mathot-atlas-v1\",\n"
      "  \"image\": \"sheet_b.png\",\n"
      "  \"cell_w\": 32, \"cell_h\": 32, \"margin\": 0, \"spacing\": 0,\n"
      "  \"frames\": [\n"
      "    {\"id\": \"f0\", \"x\": 0, \"y\": 0, \"w\": 32, \"h\": 32},\n"
      "    {\"id\": \"f1\", \"x\": 32, \"y\": 0, \"w\": 32, \"h\": 32},\n"
      "    {\"id\": \"f2\", \"x\": 64, \"y\": 0, \"w\": 32, \"h\": 32},\n"
      "    {\"id\": \"f3\", \"x\": 96, \"y\": 0, \"w\": 32, \"h\": 32}\n"
      "  ]\n"
      "}\n";
  if (!write_text_file(p_aa, atlas_a_json) ||
      !write_text_file(p_ab, atlas_b_json))
    return false;

  studio_reload_assets(s);
  if (s->atlas_count < 2 || s->atlases[0].broken || s->atlases[1].broken ||
      s->atlases[0].frame_count != 4 || s->atlases[1].frame_count != 4)
    return false;

  mt_editor_scene_free(&s->app.scene);
  mt_editor_scene_init(&s->app.scene);
  s->app.next_id = 1;
  studio_anim_bank_clear(&s->anim_bank);

  static const char *const static_assets[6] = {
      "sprites/box.png",   "sprites/pine.png",   "sprites/goal.png",
      "sprites/ledge.png", "sprites/ground.png", "sprites/player.png"};
  const int total_nodes = 128;
  const int cols = 16;
  const int rows = total_nodes / cols;
  for (int i = 0; i < total_nodes; ++i) {
    const int col = i % cols;
    const int row = i / cols;
    const float x = -6.75f + (float)col * 0.90f;
    const float y = 3.15f - (float)row * 0.90f;
    MtEditorNode n = {
        .id = s->app.next_id++,
        .visible = true,
        .transform = {.translation = {x, y}, .scale = {0.68f, 0.68f}},
    };
    if (i < 8) {
      SDL_snprintf(n.name, sizeof(n.name), "PngAnim_%d", i + 1);
      SDL_strlcpy(n.asset, "assets/anim_png_0.png", sizeof(n.asset));
    } else if (i < 16) {
      SDL_snprintf(n.name, sizeof(n.name), "AtlasAnim_%d", i - 7);
      SDL_strlcpy(n.asset, "assets/sheet_a.png", sizeof(n.asset));
    } else {
      SDL_snprintf(n.name, sizeof(n.name), "Prop_%d", i - 15);
      SDL_strlcpy(n.asset, static_assets[i % 6], sizeof(n.asset));
    }
    if (mt_editor_scene_add(&s->app.scene, n) != MT_SUCCESS)
      return false;

    if (i < 8) {
      StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, n.id);
      if (!clip)
        return false;
      clip->mode = MT_ANIM_LOOP;
      for (int k = 0; k < 4; ++k) {
        char fp[64];
        SDL_snprintf(fp, sizeof(fp), "assets/anim_png_%d.png", (i + k) % 4);
        const uint64_t dur = (uint64_t)(60 + ((i + k) % 4) * 15) * 1000000ULL;
        if (!studio_anim_clip_add_png(clip, fp, dur))
          return false;
      }
    } else if (i < 16) {
      StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, n.id);
      if (!clip)
        return false;
      clip->mode = MT_ANIM_LOOP;
      const char *ap = (i % 2 == 0) ? "assets/atlas_a.atlas.json"
                                    : "assets/atlas_b.atlas.json";
      for (int k = 0; k < 4; ++k) {
        char fid[16];
        SDL_snprintf(fid, sizeof(fid), "f%d", (i + k) % 4);
        const uint64_t dur = (uint64_t)(65 + ((i + k) % 4) * 15) * 1000000ULL;
        if (!studio_anim_clip_add_atlas(clip, ap, fid, dur))
          return false;
      }
    }
  }
  s->app.selected = 0;

  /* 32 boyalı karo (24 arka plan + 8 çarpışma) */
  SDL_memset(&s->tiles, 0, sizeof(s->tiles));
  for (int c = 0; c < 16; ++c)
    s->tiles.bg[c] = 1;
  for (int c = 0; c < 8; ++c) {
    s->tiles.bg[MT_EDITOR_TILE_COLS + c] = 1;
    s->tiles.col[MT_EDITOR_TILE_COLS + 8 + c] = 1;
  }
  studio_tiles_sync(s);

  /* 3 deterministik kural: hareket + temas puanı + zamanlayıcı puanı */
  s->studio_rule_count = 3;
  SDL_memset(s->studio_rules, 0, sizeof(s->studio_rules));
  s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                    .effect = SR_ACT_MOVE,
                                    .source_id = 1,
                                    .speed = 3.5f};
  s->studio_rules[1] = (StudioRule){.trigger = SR_TRIG_COLLIDE,
                                    .effect = SR_ACT_ADD_SCORE,
                                    .source_id = 1,
                                    .target_id = 2};
  s->studio_rules[2] = (StudioRule){
      .trigger = SR_TRIG_TIMER, .effect = SR_ACT_ADD_SCORE, .interval_ms = 250};

  if (studio_save_bundle(s, s->scene_path) != STUDIO_SAVE_OK)
    return false;
  s->saved_hash = studio_edit_hash(s);
  printf("FRAME_PERF_FIXTURE_OK nodes=%zu clips=%d rules=%d atlases=%d\n",
         s->app.scene.count, s->anim_bank.count, s->studio_rule_count,
         s->atlas_count);
  fflush(stdout);
  return true;
}
