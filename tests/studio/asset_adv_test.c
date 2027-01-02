#include "editor_internal.h"
#include "mipmap.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool aa_write_bytes(const char *path, const void *data, size_t size) {
  FILE *fp = fopen(path, "wb");
  if (!fp)
    return false;
  const bool ok =
      (size == 0u || fwrite(data, 1, size, fp) == size) && fflush(fp) == 0;
  return fclose(fp) == 0 && ok;
}

static bool aa_write_text(const char *path, const char *body) {
  return aa_write_bytes(path, body, strlen(body));
}

static bool aa_write_blue_png(const char *path) {
  SDL_Surface *surf = SDL_CreateSurface(32, 16, SDL_PIXELFORMAT_RGBA32);
  if (!surf)
    return false;
  const uint32_t col = SDL_MapSurfaceRGBA(surf, 36, 128, 240, 255);
  const bool filled = SDL_FillSurfaceRect(surf, NULL, col);
  const bool saved = filled && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  return saved;
}

static bool aa_add_node(Studio *s, uint64_t id, const char *name,
                        const char *asset, MtVec2 pos, MtVec2 scale) {
  MtEditorNode n = {.id = id,
                    .visible = true,
                    .transform = {.translation = pos, .scale = scale}};
  SDL_strlcpy(n.name, name, sizeof n.name);
  SDL_strlcpy(n.asset, asset, sizeof n.asset);
  return mt_editor_scene_add(&s->app.scene, n) == MT_SUCCESS;
}

static bool aa_capture(Studio *s, MtRect vp, MtImage *out) {
  const MtColor clear = {.009f, .012f, .018f, 1.0f};
  for (int attempt = 0; attempt < 8; ++attempt) {
    if (!studio_draw_scene_only(s, &s->app.scene, vp))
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

static void aa_patch_mean_rgb(const MtImage *img, float *out_r, float *out_g,
                              float *out_b) {
  double rs = 0.0, gs = 0.0, bs = 0.0;
  int n = 0;
  for (int y = 232; y < 248; ++y) {
    for (int x = 312; x < 328; ++x) {
      const size_t off = ((size_t)y * img->width + (size_t)x) * 4u;
      rs += (double)img->rgba[off];
      gs += (double)img->rgba[off + 1u];
      bs += (double)img->rgba[off + 2u];
      ++n;
    }
  }
  *out_r = n > 0 ? (float)(rs / (double)n) : 0.0f;
  *out_g = n > 0 ? (float)(gs / (double)n) : 0.0f;
  *out_b = n > 0 ? (float)(bs / (double)n) : 0.0f;
}

static uint64_t aa_patch_max_diff(const MtImage *a, const MtImage *b) {
  if (!a || !b || a->width != b->width || a->height != b->height)
    return 255U;
  uint64_t max_d = 0U;
  for (int y = 232; y < 248; ++y) {
    for (int x = 312; x < 328; ++x) {
      const size_t off = ((size_t)y * a->width + (size_t)x) * 4u;
      for (size_t c = 0; c < 3u; ++c) {
        const int d = abs((int)a->rgba[off + c] - (int)b->rgba[off + c]);
        if ((uint64_t)d > max_d)
          max_d = (uint64_t)d;
      }
    }
  }
  return max_d;
}

static uint64_t aa_find_id(const Studio *s, const char *rel_path) {
  const int idx = studio_asset_reg_find_path(&s->asset_registry, rel_path);
  return idx >= 0 ? s->asset_registry.items[idx].asset_id : 0ULL;
}

static bool aa_build(Studio *s, char **args) {
  const char *proj_dir = args[0];
  const char *red_png = args[1];
  const char *green_png = args[2];
  const char *wav_path = args[3];

  if (!studio_new_project(s, proj_dir, "VarlikIleri"))
    return false;
  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->tiles = (TileSnap){0};
  studio_fsm_clear(&s->fsm_bank);
  studio_input_map_defaults(&s->input_map);
  studio_game_ui_clear(&s->game_ui);
  studio_audio_mixer_clear(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);

  studio_import(s, red_png);
  const MtAssetImportMeta extra_px_meta = {
      .profile = MT_ASSET_PROFILE_PIXEL_ART,
      .color_space = MT_ASSET_COLOR_LINEAR,
      .alpha_mode = MT_ASSET_ALPHA_PREMULTIPLIED,
      .mip_mode = MT_ASSET_MIPS_OFF,
      .has_explicit = true,
  };
  MtAssetImportMeta invalid_meta = extra_px_meta;
  invalid_meta.profile = (MtAssetProfile)99U;
  if (studio_import_with_meta(s, green_png, invalid_meta) ||
      studio_import_with_meta(s, wav_path, extra_px_meta) ||
      !studio_import_with_meta(s, green_png, extra_px_meta)) {
    fprintf(stderr, "asset_adv build: import_with_meta check failed\n");
    return false;
  }
  studio_import(s, wav_path);

  char ext_dir[1120], ext_png[1200], ext_atlas[1200];
  if (SDL_snprintf(ext_dir, sizeof ext_dir, "%s/_ext_atlas", proj_dir) >=
          (int)sizeof ext_dir ||
      SDL_snprintf(ext_png, sizeof ext_png, "%s/sheet.png", ext_dir) >=
          (int)sizeof ext_png ||
      SDL_snprintf(ext_atlas, sizeof ext_atlas, "%s/sheet.atlas.json",
                   ext_dir) >= (int)sizeof ext_atlas) {
    return false;
  }
  static const char *const kAtlasJson =
      "{\"format\":\"mathot-atlas-v1\",\"image\":\"sheet.png\","
      "\"cell_w\":16,\"cell_h\":16,\"margin\":0,\"spacing\":0,\"frames\":["
      "{\"id\":\"f0\",\"x\":0,\"y\":0,\"w\":16,\"h\":16},"
      "{\"id\":\"f1\",\"x\":16,\"y\":0,\"w\":16,\"h\":16}]}";
  if (!SDL_CreateDirectory(ext_dir) || !aa_write_blue_png(ext_png) ||
      !aa_write_text(ext_atlas, kAtlasJson) ||
      !studio_atlas_import(s, ext_atlas)) {
    fprintf(stderr, "asset_adv build: atlas import failed\n");
    return false;
  }
  (void)SDL_RemovePath(ext_atlas);
  (void)SDL_RemovePath(ext_png);
  (void)SDL_RemovePath(ext_dir);

  if (!aa_add_node(s, 10U, "Hero", "assets/hero.png", (MtVec2){0.0f, 0.0f},
                   (MtVec2){2.0f, 2.0f}) ||
      !aa_add_node(s, 11U, "Extra", "assets/extra.png", (MtVec2){4.0f, 0.0f},
                   (MtVec2){1.0f, 1.0f})) {
    return false;
  }
  StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, 10U);
  if (!clip ||
      !studio_anim_clip_add_png(clip, "assets/hero.png", 100000000ULL)) {
    return false;
  }
  s->studio_rule_count = 1;
  s->studio_rules[0] = (StudioRule){
      .trigger = SR_TRIG_INPUT,
      .effect = SR_ACT_PLAY_AUDIO,
      .source_id = 10U,
  };
  SDL_strlcpy(s->studio_rules[0].payload, "assets/sfx.wav",
              sizeof s->studio_rules[0].payload);

  StudioAudioCue cue = {
      .bus = STUDIO_BUS_SFX,
      .volume = 1.0f,
      .pitch = 1.0f,
      .spatial_radius = 0.0f,
      .loop = false,
  };
  SDL_strlcpy(cue.event_name, "Hit", sizeof cue.event_name);
  SDL_strlcpy(cue.asset_path, "assets/sfx.wav", sizeof cue.asset_path);
  if (studio_audio_mixer_set_cue(&s->audio_mixer, cue) < 0)
    return false;

  StudioUiWidget img_w = {
      .kind = STUDIO_UI_IMAGE,
      .anchor = STUDIO_ANCHOR_TOP_LEFT,
      .x = 8.0f,
      .y = 8.0f,
      .w = 24.0f,
      .h = 24.0f,
      .visible = true,
      .focusable = false,
  };
  SDL_strlcpy(img_w.name, "Icon", sizeof img_w.name);
  SDL_strlcpy(img_w.text, "assets/hero.png", sizeof img_w.text);
  if (studio_game_ui_add(&s->game_ui, img_w) == 0U)
    return false;

  const uint64_t hero_id = aa_find_id(s, "assets/hero.png");
  const uint64_t extra_id = aa_find_id(s, "assets/extra.png");
  const uint64_t sfx_id = aa_find_id(s, "assets/sfx.wav");
  const Media *hero_m = studio_find(s, "assets/hero.png");
  const uint64_t hero_tex_id = hero_m ? hero_m->texture.id : 0ULL;
  if (hero_id == 0ULL || extra_id == 0ULL || sfx_id == 0ULL ||
      hero_tex_id == 0ULL) {
    fprintf(stderr, "asset_adv build: missing initial ids\n");
    return false;
  }

  /* Geçersiz/çakışan yeniden adlandırmalar reddedilmeli. */
  if (studio_rename_asset(
          s, (StudioAssetRename){"assets/hero.png", "assets/../evil.png"}) ||
      studio_rename_asset(
          s, (StudioAssetRename){"assets/hero.png", "assets/extra.png"}) ||
      studio_rename_asset(
          s, (StudioAssetRename){"assets/hero.png", "assets/hero.wav"})) {
    fprintf(stderr, "asset_adv build: invalid rename accepted\n");
    return false;
  }

  if (!studio_rename_asset(
          s, (StudioAssetRename){"assets/hero.png",
                                 "assets/chars/hero_renamed.png"}) ||
      !studio_rename_asset(
          s, (StudioAssetRename){"assets/sfx.wav",
                                 "assets/audio/sfx_renamed.wav"})) {
    fprintf(stderr, "asset_adv build: rename failed\n");
    return false;
  }

  const Media *hero_after = studio_find(s, "assets/chars/hero_renamed.png");
  const StudioAssetDepSummary deps = studio_asset_collect_deps(s);
  MtAssetImportMeta hero_after_meta = mt_asset_import_meta_legacy();
  MtAssetImportMeta extra_after_meta = mt_asset_import_meta_legacy();
  if (aa_find_id(s, "assets/chars/hero_renamed.png") != hero_id ||
      aa_find_id(s, "assets/audio/sfx_renamed.wav") != sfx_id || !hero_after ||
      hero_after->texture.id != hero_tex_id ||
      !studio_get_asset_import_meta(s, "assets/chars/hero_renamed.png",
                                    &hero_after_meta) ||
      hero_after_meta.profile != MT_ASSET_PROFILE_SMOOTH_2D ||
      hero_after_meta.color_space != MT_ASSET_COLOR_SRGB ||
      hero_after_meta.alpha_mode != MT_ASSET_ALPHA_STRAIGHT ||
      hero_after_meta.mip_mode != MT_ASSET_MIPS_ON ||
      !hero_after_meta.has_explicit ||
      !studio_get_asset_import_meta(s, "assets/extra.png", &extra_after_meta) ||
      extra_after_meta.profile != MT_ASSET_PROFILE_PIXEL_ART ||
      extra_after_meta.color_space != MT_ASSET_COLOR_LINEAR ||
      extra_after_meta.alpha_mode != MT_ASSET_ALPHA_PREMULTIPLIED ||
      extra_after_meta.mip_mode != MT_ASSET_MIPS_OFF ||
      !extra_after_meta.has_explicit ||
      SDL_strcmp(s->app.scene.nodes[0].asset,
                 "assets/chars/hero_renamed.png") != 0 ||
      SDL_strcmp(s->anim_bank.clips[0].sources[0].data.png.path,
                 "assets/chars/hero_renamed.png") != 0 ||
      SDL_strcmp(s->game_ui.items[0].text, "assets/chars/hero_renamed.png") !=
          0 ||
      SDL_strcmp(s->studio_rules[0].payload, "assets/audio/sfx_renamed.wav") !=
          0 ||
      SDL_strcmp(s->audio_mixer.cues[0].asset_path,
                 "assets/audio/sfx_renamed.wav") != 0 ||
      deps.total_refs != 6 || deps.broken_refs != 0) {
    fprintf(stderr, "asset_adv build: post-rename invariant mismatch\n");
    return false;
  }

  if (!editor_save_current(s) || studio_dirty(s)) {
    fprintf(stderr, "asset_adv build: save failed\n");
    return false;
  }
  printf("ASSET_ADV_BUILD_OK hero_id=%llu sfx_id=%llu extra_id=%llu "
         "live_tex=%llu\n",
         (unsigned long long)hero_id, (unsigned long long)sfx_id,
         (unsigned long long)extra_id,
         (unsigned long long)studio_count_live_textures(s));
  fflush(stdout);
  return true;
}

static bool aa_check_bad_metas(const char *proj_dir) {
  static const char *const kBad[10] = {
      "mathot-assets-v2\nnext=1001\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "asset=1001|0|20|2|assets/b.png\n",
      ("mathot-assets-v1\nnext=2000\n"
       "asset=1001|0|10|1|assets/../escape.png\n"),
      "mathot-assets-v1\nnext=0\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|bad_prof|srgb|straight|on\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|smooth_2d|bad_cs|straight|on\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|smooth_2d|srgb|bad_alpha|on\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=1001|smooth_2d|srgb|straight|bad_mip\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|0|10|1|assets/a.png\n"
      "import=9999|smooth_2d|srgb|straight|on\n",
      "mathot-assets-v1\nnext=2000\n"
      "asset=1001|1|10|1|assets/a.wav\n"
      "import=1001|smooth_2d|srgb|straight|on\n",
  };
  char path[1120];
  if (SDL_snprintf(path, sizeof path, "%s/_bad_meta.meta", proj_dir) >=
      (int)sizeof path) {
    return false;
  }
  StudioAssetRegistry keep;
  studio_asset_reg_init(&keep);
  const uint64_t kid = studio_asset_reg_register(
      &keep, "assets/keep.png", STUDIO_ASSET_IMAGE, 0x11ULL, 1LL);
  bool ok = kid != 0ULL;
  for (size_t i = 0; ok && i < SDL_arraysize(kBad); ++i) {
    ok = aa_write_text(path, kBad[i]) &&
         studio_asset_reg_load(&keep, path) == -1 && keep.count == 1 &&
         keep.items[0].asset_id == kid;
    (void)SDL_RemovePath(path);
  }
  studio_asset_reg_free(&keep);
  return ok;
}

static bool aa_reopen(Studio *s, char **args) {
  const char *proj_dir = args[0];
  const char *red_png = args[1];
  const char *green_png = args[2];
  const char *out_prefix = args[3];
  (void)red_png;

  /* 10.06B + D16.1: Kapalıyken diskte taşınan dosya kimliği, 3 referans ve
   * içe aktarma üstverisi korundu. */
  const uint64_t hero_id = aa_find_id(s, "assets/chars/hero_disk_moved.png");
  const uint64_t sfx_id = aa_find_id(s, "assets/audio/sfx_renamed.wav");
  const StudioAssetDepSummary deps = studio_asset_collect_deps(s);
  MtAssetImportMeta moved_meta = mt_asset_import_meta_legacy();
  MtAssetImportMeta extra_meta = mt_asset_import_meta_legacy();
  if (hero_id == 0ULL || sfx_id == 0ULL ||
      !studio_get_asset_import_meta(s, "assets/chars/hero_disk_moved.png",
                                    &moved_meta) ||
      moved_meta.profile != MT_ASSET_PROFILE_SMOOTH_2D ||
      moved_meta.mip_mode != MT_ASSET_MIPS_ON || !moved_meta.has_explicit ||
      !studio_get_asset_import_meta(s, "assets/extra.png", &extra_meta) ||
      extra_meta.profile != MT_ASSET_PROFILE_PIXEL_ART ||
      extra_meta.color_space != MT_ASSET_COLOR_LINEAR ||
      extra_meta.alpha_mode != MT_ASSET_ALPHA_PREMULTIPLIED ||
      extra_meta.mip_mode != MT_ASSET_MIPS_OFF || !extra_meta.has_explicit ||
      SDL_strcmp(s->app.scene.nodes[0].asset,
                 "assets/chars/hero_disk_moved.png") != 0 ||
      SDL_strcmp(s->anim_bank.clips[0].sources[0].data.png.path,
                 "assets/chars/hero_disk_moved.png") != 0 ||
      SDL_strcmp(s->game_ui.items[0].text,
                 "assets/chars/hero_disk_moved.png") != 0 ||
      deps.broken_refs != 0 || !aa_check_bad_metas(proj_dir)) {
    fprintf(stderr,
            "asset_adv reopen: rename check failed hero_id=%llu sfx_id=%llu "
            "broken=%d\n",
            (unsigned long long)hero_id, (unsigned long long)sfx_id,
            deps.broken_refs);
    return false;
  }
  const Media *moved_m = studio_find(s, "assets/chars/hero_disk_moved.png");
  const Media *extra_m = studio_find(s, "assets/extra.png");
  MtTextureMipInfo moved_mip = {0};
  MtTextureMipInfo extra_mip = {0};
  if (!moved_m ||
      !mt_texture_get_mip_info(s->renderer, moved_m->texture, &moved_mip) ||
      moved_mip.mip_mode != MT_TEX_MIPS_ON || moved_mip.mip_levels <= 1U ||
      moved_mip.view_level_count != moved_mip.mip_levels || !extra_m ||
      !mt_texture_get_mip_info(s->renderer, extra_m->texture, &extra_mip) ||
      extra_mip.mip_mode != MT_TEX_MIPS_OFF || extra_mip.mip_levels != 1U ||
      extra_mip.view_level_count != 1U ||
      extra_mip.color_space != MT_TEX_COLOR_LINEAR ||
      extra_mip.alpha_mode != MT_TEX_ALPHA_PREMULTIPLIED) {
    fprintf(stderr, "asset_adv reopen: D16.2 GPU mip metadata mismatch\n");
    return false;
  }
  printf("ASSET_ADV_RENAME_OK hero_id=%llu sfx_id=%llu refs=%d "
         "bad_meta_rejected=10 import_meta=1\n",
         (unsigned long long)hero_id, (unsigned long long)sfx_id,
         deps.total_refs);

  /* 10.07: Bozuk doğrudan reimport ve bozuk yerinde yenileme önizlemeyi korur.
   */
  const MtRect saved_vp = s->layout.viewport;
  const MtRect vp640 = {0.0f, 0.0f, 640.0f, 480.0f};
  s->layout.viewport = vp640;
  s->home_zoom = 40.0f;
  s->app.camera = (MtCamera2){.zoom = 40.0f};
  s->live_debugger.show_nav_grid = false;
  s->live_debugger.show_camera_bounds = false;
  s->show_colliders = false;
  s->sky = false;
  s->app.playing = false;

  MtImage img_red = {0};
  if (!aa_capture(s, vp640, &img_red)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  float rr = 0.0f, rg = 0.0f, rb = 0.0f;
  aa_patch_mean_rgb(&img_red, &rr, &rg, &rb);
  if (rr <= 180.0f || rg >= 40.0f) {
    fprintf(stderr, "asset_adv reopen: expected red hero, got %.1f,%.1f,%.1f\n",
            (double)rr, (double)rg, (double)rb);
    mt_image_free(&img_red);
    s->layout.viewport = saved_vp;
    return false;
  }

  Media *hero_m = studio_find(s, "assets/chars/hero_disk_moved.png");
  const StudioAtlas *at0 = studio_atlas_find(s, "assets/sheet.atlas.json");
  if (!hero_m || !at0 || at0->broken || at0->frame_count != 2) {
    mt_image_free(&img_red);
    s->layout.viewport = saved_vp;
    return false;
  }
  const uint64_t hero_tex0 = hero_m->texture.id;
  const uint64_t atlas_tex0 = at0->sheet_texture.id;

  char bad_png[1140], empty_png[1140], hero_disk[1200], atlas_disk[1200],
      sheet_disk[1200], atlas_json_disk[1200];
  static const uint8_t kCorrupt[8] = {0x89, 0x50, 0x4E, 0x47,
                                      0x00, 0xFF, 0x11, 0x22};
  if (SDL_snprintf(bad_png, sizeof bad_png, "%s/_bad_reimp.png", proj_dir) >=
          (int)sizeof bad_png ||
      SDL_snprintf(empty_png, sizeof empty_png, "%s/_empty_reimp.png",
                   proj_dir) >= (int)sizeof empty_png ||
      SDL_snprintf(hero_disk, sizeof hero_disk,
                   "%s/assets/chars/hero_disk_moved.png",
                   proj_dir) >= (int)sizeof hero_disk ||
      SDL_snprintf(atlas_disk, sizeof atlas_disk, "%s/assets/sheet.atlas.json",
                   proj_dir) >= (int)sizeof atlas_disk ||
      SDL_snprintf(sheet_disk, sizeof sheet_disk, "%s/assets/sheet.png",
                   proj_dir) >= (int)sizeof sheet_disk ||
      SDL_snprintf(atlas_json_disk, sizeof atlas_json_disk,
                   "%s/assets/sheet.atlas.json",
                   proj_dir) >= (int)sizeof atlas_json_disk) {
    mt_image_free(&img_red);
    s->layout.viewport = saved_vp;
    return false;
  }
  if (!aa_write_bytes(bad_png, kCorrupt, sizeof kCorrupt) ||
      !aa_write_bytes(empty_png, "", 0u)) {
    mt_image_free(&img_red);
    s->layout.viewport = saved_vp;
    return false;
  }
  const bool rej1 = !studio_reimport_asset(
      s, (StudioAssetReimport){"assets/chars/hero_disk_moved.png", bad_png});
  const bool rej2 = !studio_reimport_asset(
      s, (StudioAssetReimport){"assets/chars/hero_disk_moved.png", empty_png});
  (void)SDL_RemovePath(bad_png);
  (void)SDL_RemovePath(empty_png);
  MtImage img_after_rej = {0};
  if (!rej1 || !rej2 || !aa_capture(s, vp640, &img_after_rej) ||
      aa_patch_max_diff(&img_red, &img_after_rej) != 0U ||
      studio_find(s, "assets/chars/hero_disk_moved.png")->texture.id !=
          hero_tex0) {
    fprintf(stderr, "asset_adv reopen: direct bad reimport not preserved\n");
    mt_image_free(&img_after_rej);
    mt_image_free(&img_red);
    s->layout.viewport = saved_vp;
    return false;
  }
  mt_image_free(&img_after_rej);

  /* Yerinde bozuk disk yazma + reload -> stale_preview & atlas korunur. */
  if (!aa_write_bytes(hero_disk, kCorrupt, sizeof kCorrupt) ||
      !aa_write_text(atlas_disk, "{broken")) {
    mt_image_free(&img_red);
    s->layout.viewport = saved_vp;
    return false;
  }
  studio_reload_assets(s);
  hero_m = studio_find(s, "assets/chars/hero_disk_moved.png");
  at0 = studio_atlas_find(s, "assets/sheet.atlas.json");
  MtImage img_after_stale = {0};
  const bool stale_ok = hero_m && !hero_m->broken && hero_m->stale_preview &&
                        hero_m->texture.id == hero_tex0 && at0 &&
                        !at0->broken && at0->frame_count == 2 &&
                        at0->sheet_texture.id == atlas_tex0 &&
                        aa_capture(s, vp640, &img_after_stale) &&
                        aa_patch_max_diff(&img_red, &img_after_stale) == 0U;
  mt_image_free(&img_after_stale);
  mt_image_free(&img_red);
  if (!stale_ok) {
    fprintf(stderr, "asset_adv reopen: stale reload preview not preserved\n");
    s->layout.viewport = saved_vp;
    return false;
  }

  /* Geçerli green_png ile kurtarma reimport -> stale temizlenir, yeşil çizilir.
   */
  if (!studio_reimport_asset(
          s, (StudioAssetReimport){"assets/chars/hero_disk_moved.png",
                                   green_png})) {
    fprintf(stderr, "asset_adv reopen: recovery reimport failed\n");
    s->layout.viewport = saved_vp;
    return false;
  }
  hero_m = studio_find(s, "assets/chars/hero_disk_moved.png");
  MtImage img_green = {0};
  if (!hero_m || hero_m->broken || hero_m->stale_preview ||
      aa_find_id(s, "assets/chars/hero_disk_moved.png") != hero_id ||
      !aa_capture(s, vp640, &img_green)) {
    mt_image_free(&img_green);
    s->layout.viewport = saved_vp;
    return false;
  }
  float gr = 0.0f, gg = 0.0f, gb = 0.0f;
  aa_patch_mean_rgb(&img_green, &gr, &gg, &gb);
  mt_image_free(&img_green);
  if (gg <= 180.0f || gr >= 40.0f) {
    fprintf(stderr,
            "asset_adv reopen: expected green after recovery, got %.1f,%.1f\n",
            (double)gr, (double)gg);
    s->layout.viewport = saved_vp;
    return false;
  }
  printf("ASSET_ADV_REIMPORT_OK bad_diff=0 stale_preserved=1 "
         "atlas_preserved=1 recovered_g=%.1f\n",
         (double)gg);

  /* 10.08: Silinen kaynakların GPU doku ve project.meta önbellek temizliği. */
  if (mt_renderer_wait(s->renderer) != MT_SUCCESS) {
    s->layout.viewport = saved_vp;
    return false;
  }
  const uint64_t live_before = studio_count_live_textures(s);
  const uint64_t destroyed_before =
      mt_renderer_stats(s->renderer).textures_destroyed;

  /* Extra düğümünü sahneden çıkar ve assets/extra.png'yi sil. */
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == 11U) {
      for (size_t k = i; k + 1u < s->app.scene.count; ++k)
        s->app.scene.nodes[k] = s->app.scene.nodes[k + 1u];
      s->app.scene.count--;
      break;
    }
  }
  if (!studio_delete_asset(s, "assets/extra.png")) {
    fprintf(stderr, "asset_adv reopen: delete extra.png failed\n");
    s->layout.viewport = saved_vp;
    return false;
  }
  /* Atlas ve sheet.png'yi dışarıdan silip yenile + eksik önbelleği buda. */
  (void)SDL_RemovePath(atlas_json_disk);
  (void)SDL_RemovePath(sheet_disk);
  studio_reload_assets(s);
  const int pruned = studio_asset_prune_missing_cache(s);

  const MtColor clear = {.009f, .012f, .018f, 1.0f};
  if (!studio_draw_scene_only(s, &s->app.scene, vp640) ||
      mt_renderer_present(s->renderer, clear) != MT_SUCCESS ||
      mt_renderer_wait(s->renderer) != MT_SUCCESS) {
    s->layout.viewport = saved_vp;
    return false;
  }
  const uint64_t live_after = studio_count_live_textures(s);
  const uint64_t destroyed_after =
      mt_renderer_stats(s->renderer).textures_destroyed;
  if (studio_find(s, "assets/extra.png") != NULL ||
      studio_find(s, "assets/sheet.png") != NULL || s->atlas_count != 0 ||
      studio_asset_reg_find_path(&s->asset_registry, "assets/extra.png") >= 0 ||
      studio_asset_reg_find_path(&s->asset_registry, "assets/sheet.png") >= 0 ||
      pruned < 1 || live_after + 3ULL != live_before ||
      destroyed_after < destroyed_before + 3ULL) {
    fprintf(stderr,
            "asset_adv cache clean fail pruned=%d atlas=%d live=%llu->%llu "
            "destroyed=%llu->%llu\n",
            pruned, s->atlas_count, (unsigned long long)live_before,
            (unsigned long long)live_after,
            (unsigned long long)destroyed_before,
            (unsigned long long)destroyed_after);
    s->layout.viewport = saved_vp;
    return false;
  }
  printf("ASSET_ADV_CACHE_CLEAN_OK pruned=%d live_delta=%lld "
         "destroyed_delta=%llu\n",
         pruned, (long long)live_after - (long long)live_before,
         (unsigned long long)(destroyed_after - destroyed_before));

  /* D16.1: Update hero import metadata explicitly (Pixel Art + Premultiplied)
   * and verify invalid update rollback before saving for Player parity. */
  const MtAssetImportMeta hero_final_meta = {
      .profile = MT_ASSET_PROFILE_PIXEL_ART,
      .color_space = MT_ASSET_COLOR_SRGB,
      .alpha_mode = MT_ASSET_ALPHA_PREMULTIPLIED,
      .mip_mode = MT_ASSET_MIPS_OFF,
      .has_explicit = true,
  };
  MtAssetImportMeta hero_bad_meta = hero_final_meta;
  hero_bad_meta.color_space = (MtAssetColorSpace)42U;
  if (!studio_set_asset_import_meta(s, "assets/chars/hero_disk_moved.png",
                                    hero_final_meta) ||
      studio_set_asset_import_meta(s, "assets/chars/hero_disk_moved.png",
                                   hero_bad_meta) ||
      !studio_get_asset_import_meta(s, "assets/chars/hero_disk_moved.png",
                                    &moved_meta) ||
      !mt_asset_import_meta_equal(
          (MtAssetImportMetaPair){&moved_meta, &hero_final_meta})) {
    fprintf(stderr, "asset_adv reopen: D16.1 set_import_meta failed\n");
    s->layout.viewport = saved_vp;
    return false;
  }

  const Media *hero_final_m =
      studio_find(s, "assets/chars/hero_disk_moved.png");
  MtTextureMipInfo hero_mip = {0};
  if (!hero_final_m ||
      !mt_texture_get_mip_info(s->renderer, hero_final_m->texture, &hero_mip) ||
      hero_mip.mip_mode != MT_TEX_MIPS_OFF || hero_mip.mip_levels != 1U ||
      hero_mip.view_level_count != 1U ||
      hero_mip.alpha_mode != MT_TEX_ALPHA_PREMULTIPLIED) {
    fprintf(stderr,
            "asset_adv reopen: D16.2 hero_final_meta GPU mip update failed\n");
    s->layout.viewport = saved_vp;
    return false;
  }

  if (!editor_save_current(s) || !studio_runtime_start_play(s)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  for (int f = 0; f < 10; ++f) {
    if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0)) {
      s->layout.viewport = saved_vp;
      return false;
    }
  }
  char state_path[1152];
  if (SDL_snprintf(state_path, sizeof state_path, "%s_ed.state", out_prefix) >=
          (int)sizeof state_path ||
      !studio_write_runtime_state(s, 10, state_path)) {
    s->layout.viewport = saved_vp;
    return false;
  }
  s->layout.viewport = saved_vp;
  fflush(stdout);
  return true;
}

bool studio_check_asset_adv(Studio *s, bool reopen, char **args) {
  if (!s || !args || !args[0] || !args[1] || !args[2] || !args[3])
    return false;
  if (!reopen)
    return aa_build(s, args);
  return aa_reopen(s, args);
}
