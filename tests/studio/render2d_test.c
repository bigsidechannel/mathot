#include "atlas_pad.h"
#include "editor_internal.h"
#include "pixel_snap.h"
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

static bool write_checker_png(const char *path, int w, int h,
                              bool add_blue_right_tile) {
  const int full_w = add_blue_right_tile ? w * 2 : w;
  uint8_t *px = (uint8_t *)SDL_calloc((size_t)full_w * (size_t)h * 4U, 1U);
  if (!px)
    return false;
  for (int y = 0; y < h; ++y) {
    for (int x = 0; x < full_w; ++x) {
      uint8_t *p = px + ((size_t)y * (size_t)full_w + (size_t)x) * 4U;
      if (x < w) {
        const uint8_t v = ((x + y) & 1) == 0 ? 255U : 0U;
        p[0] = v;
        p[1] = v;
        p[2] = v;
        p[3] = 255U;
      } else {
        p[0] = 0U;
        p[1] = 0U;
        p[2] = 255U;
        p[3] = 255U;
      }
    }
  }
  SDL_Surface *surf =
      SDL_CreateSurfaceFrom(full_w, h, SDL_PIXELFORMAT_RGBA32, px, full_w * 4);
  const bool ok = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  SDL_free(px);
  return ok;
}

static bool write_red_blue_atlas_png(const char *path) {
  uint8_t *px = (uint8_t *)SDL_calloc(64U * 32U * 4U, 1U);
  if (!px)
    return false;
  for (int y = 0; y < 32; ++y) {
    for (int x = 0; x < 64; ++x) {
      uint8_t *p = px + ((size_t)y * 64U + (size_t)x) * 4U;
      p[0] = x < 32 ? 255U : 0U;
      p[2] = x >= 32 ? 255U : 0U;
      p[3] = 255U;
    }
  }
  SDL_Surface *surf =
      SDL_CreateSurfaceFrom(64, 32, SDL_PIXELFORMAT_RGBA32, px, 64 * 4);
  const bool ok = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  SDL_free(px);
  return ok;
}

static bool sample_img_pixel(const MtImage *img, int x, int y,
                             uint8_t out_rgba[4]) {
  if (!img || !img->rgba || x < 0 || y < 0 || (uint32_t)x >= img->width ||
      (uint32_t)y >= img->height)
    return false;
  const size_t off = ((size_t)y * (size_t)img->width + (size_t)x) * 4U;
  for (size_t c = 0U; c < 4U; ++c)
    out_rgba[c] = img->rgba[off + c];
  return true;
}

static bool check_mixed_profiles_sprites_and_map_d165(Studio *s,
                                                      const char *base_dir) {
  char d165_dir[1024], adir[1100], p_sp_px[1180], p_sp_sm[1180], p_at_png[1180],
      p_at_json[1180], p_tl_px[1180], p_tl_sm[1180], p_tmj[1180];
  if (SDL_snprintf(d165_dir, sizeof d165_dir, "%s_d165", base_dir) >=
          (int)sizeof d165_dir ||
      !studio_new_project(s, d165_dir, "MixedProfilesD165"))
    return false;
  if (SDL_snprintf(adir, sizeof adir, "%s/assets", d165_dir) >=
          (int)sizeof adir ||
      SDL_snprintf(p_sp_px, sizeof p_sp_px, "%s/sp_pixel.png", adir) >=
          (int)sizeof p_sp_px ||
      SDL_snprintf(p_sp_sm, sizeof p_sp_sm, "%s/sp_smooth.png", adir) >=
          (int)sizeof p_sp_sm ||
      SDL_snprintf(p_at_png, sizeof p_at_png, "%s/at_smooth.png", adir) >=
          (int)sizeof p_at_png ||
      SDL_snprintf(p_at_json, sizeof p_at_json, "%s/at_smooth.atlas.json",
                   adir) >= (int)sizeof p_at_json ||
      SDL_snprintf(p_tl_px, sizeof p_tl_px, "%s/tile_pixel.png", adir) >=
          (int)sizeof p_tl_px ||
      SDL_snprintf(p_tl_sm, sizeof p_tl_sm, "%s/tile_smooth.png", adir) >=
          (int)sizeof p_tl_sm ||
      SDL_snprintf(p_tmj, sizeof p_tmj, "%s/mixed.tmj", adir) >=
          (int)sizeof p_tmj)
    return false;
  (void)SDL_CreateDirectory(adir);

  if (!write_checker_png(p_sp_px, 64, 64, false) ||
      !write_checker_png(p_sp_sm, 64, 64, false) ||
      !write_red_blue_atlas_png(p_at_png) ||
      !write_checker_png(p_tl_px, 64, 64, false) ||
      !write_checker_png(p_tl_sm, 64, 64, true)) {
    fprintf(stderr, "d165 failed to write PNG fixtures\n");
    return false;
  }
  static const char kAtlasJson[] =
      "{\n"
      "  \"format\": \"mathot-atlas-v1\",\n"
      "  \"image\": \"at_smooth.png\",\n"
      "  \"cell_w\": 32, \"cell_h\": 32, \"margin\": 0, \"spacing\": 0,\n"
      "  \"frames\": [\n"
      "    {\"id\": \"red\", \"x\": 0, \"y\": 0, \"w\": 32, \"h\": 32},\n"
      "    {\"id\": \"blue\", \"x\": 32, \"y\": 0, \"w\": 32, \"h\": 32}\n"
      "  ]\n"
      "}\n";
  if (!SDL_SaveFile(p_at_json, kAtlasJson, sizeof kAtlasJson - 1U))
    return false;

  /* External TMJ map with two separate tilesheets on one layer:
   * - GID 1: tile_pixel.png (Pixel Art 64x64 checker) at world [-2, 0]..[-1, 1]
   * - GID 2: tile_smooth.png tile 0 (Smooth 2D 64x64 checker with solid Blue
   *          neighbor at x=64..127) at world [1, 0]..[2, 1]. */
  static const char kTmjJson[] =
      "{\n"
      "  \"type\": \"map\", \"orientation\": \"orthogonal\",\n"
      "  \"renderorder\": \"right-down\", \"infinite\": true,\n"
      "  \"tilewidth\": 64, \"tileheight\": 64,\n"
      "  \"tilesets\": [\n"
      "    {\"firstgid\": 1, \"name\": \"px\", \"image\": \"tile_pixel.png\",\n"
      "     \"imagewidth\": 64, \"imageheight\": 64,\n"
      "     \"tilewidth\": 64, \"tileheight\": 64, \"columns\": 1,\n"
      "     \"tilecount\": 1},\n"
      "    {\"firstgid\": 2, \"name\": \"sm\", \"image\": "
      "\"tile_smooth.png\",\n"
      "     \"imagewidth\": 128, \"imageheight\": 64,\n"
      "     \"tilewidth\": 64, \"tileheight\": 64, \"columns\": 2,\n"
      "     \"tilecount\": 2}\n"
      "  ],\n"
      "  \"layers\": [{\n"
      "    \"id\": 1, \"name\": \"Tiles\", \"type\": \"tilelayer\",\n"
      "    \"visible\": true, \"opacity\": 1,\n"
      "    \"chunks\": [{\"x\": -2, \"y\": -1, \"width\": 4, \"height\": 1,\n"
      "                 \"data\": [1, 0, 0, 2]}]\n"
      "  }]\n"
      "}\n";
  if (!SDL_SaveFile(p_tmj, kTmjJson, sizeof kTmjJson - 1U))
    return false;

  studio_reload_assets(s);
  (void)studio_asset_sync_registry(s);

  const MtAssetImportMeta meta_pixel =
      mt_asset_import_meta_for_profile(MT_ASSET_PROFILE_PIXEL_ART);
  const MtAssetImportMeta meta_smooth =
      mt_asset_import_meta_for_profile(MT_ASSET_PROFILE_SMOOTH_2D);

  if (!studio_set_asset_import_meta(s, "assets/sp_pixel.png", meta_pixel) ||
      !studio_set_asset_import_meta(s, "assets/sp_smooth.png", meta_smooth) ||
      !studio_set_asset_import_meta(s, "assets/at_smooth.png", meta_smooth) ||
      !studio_set_asset_import_meta(s, "assets/tile_pixel.png", meta_pixel) ||
      !studio_set_asset_import_meta(s, "assets/tile_smooth.png", meta_smooth)) {
    fprintf(stderr, "d165 failed to apply per-asset import profiles\n");
    return false;
  }

  if (!editor_map_import(s, p_tmj) || !s->world || !s->app.world_map) {
    fprintf(stderr, "d165 external TMJ import failed\n");
    return false;
  }

  /* Verify GPU atlas padding & mip levels on sprite atlas + map sheets. */
  const StudioAtlas *at_sm =
      studio_atlas_find(s, "assets/at_smooth.atlas.json");
  MtTextureMipInfo at_mip = {0};
  if (!at_sm || at_sm->pad_px != (int)MT_ATLAS_DEFAULT_PAD_PX ||
      !mt_texture_get_mip_info(s->renderer, at_sm->sheet_texture, &at_mip) ||
      at_mip.mip_levels <= 1U ||
      at_sm->import_meta.profile != MT_ASSET_PROFILE_SMOOTH_2D) {
    fprintf(stderr, "d165 smooth atlas pad/mip check failed\n");
    return false;
  }

  uint32_t px_sheet_idx = UINT32_MAX, sm_sheet_idx = UINT32_MAX;
  for (uint32_t i = 0U; i < s->app.world_map->file_count; ++i) {
    const MtMapSource src = mt_map_source(s->app.world_map, i);
    if (SDL_strcmp(src.name, "tile_pixel.png") == 0)
      px_sheet_idx = i;
    else if (SDL_strcmp(src.name, "tile_smooth.png") == 0)
      sm_sheet_idx = i;
  }
  if (px_sheet_idx == UINT32_MAX || sm_sheet_idx == UINT32_MAX) {
    fprintf(stderr, "d165 map tilesheet indices not found\n");
    return false;
  }
  MtAssetImportMeta sh_px_meta = {0}, sh_sm_meta = {0};
  MtTexture sh_px_tex = {0}, sh_sm_tex = {0};
  MtTextureMipInfo sh_px_mip = {0}, sh_sm_mip = {0};
  int sh_px_pad = -1, sh_sm_pad = -1;
  if (!studio_map_get_sheet_info(s, px_sheet_idx, &sh_px_meta, &sh_px_pad,
                                 &sh_px_tex) ||
      !studio_map_get_sheet_info(s, sm_sheet_idx, &sh_sm_meta, &sh_sm_pad,
                                 &sh_sm_tex) ||
      !mt_texture_get_mip_info(s->renderer, sh_px_tex, &sh_px_mip) ||
      !mt_texture_get_mip_info(s->renderer, sh_sm_tex, &sh_sm_mip)) {
    fprintf(stderr, "d165 map sheet info query failed\n");
    return false;
  }
  if (sh_px_meta.profile != MT_ASSET_PROFILE_PIXEL_ART || sh_px_pad != 0 ||
      sh_px_mip.mip_levels != 1U ||
      sh_sm_meta.profile != MT_ASSET_PROFILE_SMOOTH_2D ||
      sh_sm_pad != (int)MT_ATLAS_DEFAULT_PAD_PX || sh_sm_mip.mip_levels <= 1U) {
    fprintf(stderr,
            "d165 map sheet profile mismatch px=(prof=%u pad=%d mips=%u) "
            "sm=(prof=%u pad=%d mips=%u)\n",
            (unsigned)sh_px_meta.profile, sh_px_pad, sh_px_mip.mip_levels,
            (unsigned)sh_sm_meta.profile, sh_sm_pad, sh_sm_mip.mip_levels);
    return false;
  }

  /* Live profile flip on external map sheet: Pixel Art -> Smooth 2D -> Pixel.
   */
  if (!studio_set_asset_import_meta(s, "assets/tile_pixel.png", meta_smooth) ||
      !studio_map_get_sheet_info(s, px_sheet_idx, &sh_px_meta, &sh_px_pad,
                                 &sh_px_tex) ||
      !mt_texture_get_mip_info(s->renderer, sh_px_tex, &sh_px_mip) ||
      sh_px_meta.profile != MT_ASSET_PROFILE_SMOOTH_2D ||
      sh_px_pad != (int)MT_ATLAS_DEFAULT_PAD_PX || sh_px_mip.mip_levels <= 1U ||
      !studio_set_asset_import_meta(s, "assets/tile_pixel.png", meta_pixel) ||
      !studio_map_get_sheet_info(s, px_sheet_idx, &sh_px_meta, &sh_px_pad,
                                 &sh_px_tex) ||
      !mt_texture_get_mip_info(s->renderer, sh_px_tex, &sh_px_mip) ||
      sh_px_meta.profile != MT_ASSET_PROFILE_PIXEL_ART || sh_px_pad != 0 ||
      sh_px_mip.mip_levels != 1U) {
    fprintf(stderr, "d165 live map sheet profile flip failed\n");
    return false;
  }

  /* Build mixed scene: Pixel Art sprite + Smooth 2D sprite + Smooth 2D padded
   * atlas sprite, all rendered in the SAME frame alongside the mixed-profile
   * external TMJ map tiles. */
  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->sky = false;
  studio_camera2d_init(&s->camera2d);
  if (!add_sprite_node(s, 501U, "SpritePixel", "assets/sp_pixel.png",
                       (MtVec2){-1.5f, -1.5f}, (MtVec2){1.0f, 1.0f}) ||
      !add_sprite_node(s, 502U, "SpriteSmooth", "assets/sp_smooth.png",
                       (MtVec2){1.5f, -1.5f}, (MtVec2){1.0f, 1.0f}) ||
      !add_sprite_node(s, 503U, "AtlasSmooth", "assets/at_smooth.png",
                       (MtVec2){0.0f, -1.5f}, (MtVec2){0.5f, 0.5f}))
    return false;
  StudioAnimClip *at_clip = studio_anim_bank_get_or_add(&s->anim_bank, 503U);
  if (!at_clip ||
      !studio_anim_clip_add_atlas(at_clip, "assets/at_smooth.atlas.json", "red",
                                  1000000000ULL))
    return false;
  at_clip->mode = MT_ANIM_LOOP;
  if (!editor_save_current(s))
    return false;

  /* Reopen cleanly to verify full persistence of sprites + atlas + map sheet
   * profiles across project reload. */
  if (!studio_open_project(s, d165_dir) || !s->world || !s->app.world_map) {
    fprintf(stderr, "d165 reopen project failed\n");
    return false;
  }
  s->sky = false;
  s->live_debugger.show_nav_grid = false;
  s->live_debugger.show_camera_bounds = false;
  s->show_colliders = false;
  if (!studio_map_get_sheet_info(s, px_sheet_idx, &sh_px_meta, &sh_px_pad,
                                 &sh_px_tex) ||
      !studio_map_get_sheet_info(s, sm_sheet_idx, &sh_sm_meta, &sh_sm_pad,
                                 &sh_sm_tex) ||
      sh_px_meta.profile != MT_ASSET_PROFILE_PIXEL_ART || sh_px_pad != 0 ||
      sh_sm_meta.profile != MT_ASSET_PROFILE_SMOOTH_2D ||
      sh_sm_pad != (int)MT_ATLAS_DEFAULT_PAD_PX) {
    fprintf(stderr, "d165 reopened map sheet profile mismatch\n");
    return false;
  }

  /* Verify simultaneous Pixel Art vs Smooth 2D rendering in BOTH normal
   * camera (pixel_perfect=false) and Play pixel-snap camera
   * (pixel_perfect=true). At zoom=16px/unit, 64x64 checkerboards minify to
   * 16x16 (25%), and shifting camera by 0.25px flips Pixel Art binary
   * black<->white while Smooth 2D stays uniform sRGB gray with zero blue bleed.
   */
  const MtRect full = {0.0f, 0.0f, (float)s->app.width, (float)s->app.height};
  const int cx = (int)(s->app.width / 2U);
  const int cy = (int)(s->app.height / 2U);

  for (int mode = 0; mode < 2; ++mode) {
    s->camera2d.pixel_perfect = (mode == 1);
    s->camera2d.base_width = 0;
    s->camera2d.base_height = 0;
    if (!studio_runtime_start_play(s))
      return false;
    s->app.camera.zoom = 16.0f;

    uint8_t sp_px[2][4], sp_sm[2][4], tl_px[2][4], tl_sm[2][4];
    for (int ph = 0; ph < 2; ++ph) {
      /* Shift world camera slightly so Pixel Art texel samples move from white
       * (phase 0) to black (phase 1) in normal mode, or sample adjacent pixels
       * in pixel_perfect mode. */
      const float dx_px = ph == 0 ? 0.125f : 0.375f;
      s->app.camera.position = (MtVec2){-dx_px / 16.0f, 0.125f / 16.0f};
      MtImage cap = {0};
      if (!capture_scene_frame(s, &s->app.preview.runtime, full, &cap))
        return false;
      /* Sample centers of all 4 checkerboard targets + atlas Red sprite. */
      const int sp_px_x = cx - 24;
      const int sp_px_y = cy + 24;
      const int sp_sm_x = cx + 24;
      const int sp_sm_y = cy + 24;
      const int tl_px_x = cx - 24;
      const int tl_px_y = cy - 8;
      const int tl_sm_x = cx + 24;
      const int tl_sm_y = cy - 8;
      if (!sample_img_pixel(&cap, sp_px_x, sp_px_y, sp_px[ph]) ||
          !sample_img_pixel(&cap, sp_sm_x, sp_sm_y, sp_sm[ph]) ||
          !sample_img_pixel(&cap, tl_px_x, tl_px_y, tl_px[ph]) ||
          !sample_img_pixel(&cap, tl_sm_x, tl_sm_y, tl_sm[ph])) {
        mt_image_free(&cap);
        return false;
      }

      /* Smooth 2D padded atlas Red frame (8x8 around cx, cy+24): pure Red, 0
       * blue neighbor bleed! */
      uint8_t at_max_b = 0U;
      uint32_t at_red_hits = 0U;
      for (int y = cy + 19; y <= cy + 29; ++y) {
        for (int x = cx - 5; x <= cx + 5; ++x) {
          uint8_t px[4] = {0};
          if (sample_img_pixel(&cap, x, y, px) && px[0] > 180U) {
            ++at_red_hits;
            if (px[2] > at_max_b)
              at_max_b = px[2];
          }
        }
      }
      /* Smooth 2D external map tile (16x16 around cx+24, cy-8): NO blue bleed
       * from adjacent Blue tile in tile_smooth.png across the entire tile! */
      uint8_t sm_tile_max_chroma = 0U;
      for (int y = cy - 15; y <= cy - 2; ++y) {
        for (int x = cx + 17; x <= cx + 30; ++x) {
          uint8_t px[4] = {0};
          if (sample_img_pixel(&cap, x, y, px)) {
            const uint8_t chroma =
                px[2] > px[0] ? (uint8_t)(px[2] - px[0]) : 0U;
            if (chroma > sm_tile_max_chroma)
              sm_tile_max_chroma = chroma;
          }
        }
      }
      mt_image_free(&cap);
      if (at_red_hits < 36U || at_max_b > 2U || sm_tile_max_chroma > 6U) {
        fprintf(stderr,
                "d165 bleed check failed mode=%d ph=%d at_hits=%u at_b=%u "
                "sm_chroma=%u\n",
                mode, ph, at_red_hits, (unsigned)at_max_b,
                (unsigned)sm_tile_max_chroma);
        return false;
      }
    }

    /* Smooth 2D sprite & Smooth 2D external map tile MUST both be uniform
     * trilinear gray (~188) in BOTH phases and BOTH camera modes. */
    for (int ph = 0; ph < 2; ++ph) {
      if (sp_sm[ph][0] < 170U || sp_sm[ph][0] > 205U || tl_sm[ph][0] < 170U ||
          tl_sm[ph][0] > 205U) {
        fprintf(stderr,
                "d165 smooth gray failed mode=%d ph=%d sp_sm=%u tl_sm=%u\n",
                mode, ph, (unsigned)sp_sm[ph][0], (unsigned)tl_sm[ph][0]);
        return false;
      }
    }
    /* Pixel Art sprite & Pixel Art external map tile MUST both stay crisp
     * binary nearest (<=10 or >=245, NEVER blended gray!). */
    for (int ph = 0; ph < 2; ++ph) {
      const bool sp_px_bin = sp_px[ph][0] <= 10U || sp_px[ph][0] >= 245U;
      const bool tl_px_bin = tl_px[ph][0] <= 10U || tl_px[ph][0] >= 245U;
      if (!sp_px_bin || !tl_px_bin) {
        fprintf(
            stderr,
            "d165 pixel art binary failed mode=%d ph=%d sp_px=%u tl_px=%u\n",
            mode, ph, (unsigned)sp_px[ph][0], (unsigned)tl_px[ph][0]);
        return false;
      }
    }
    /* D16.6: Pixel Art is profile-snapped to integer pixels in both camera
     * modes, so subpixel shifts (0.125px vs 0.375px) stay locked without
     * shimmering while Smooth 2D stays uniform trilinear gray. */
    if (sp_px[0][0] != sp_px[1][0] || tl_px[0][0] != tl_px[1][0]) {
      fprintf(stderr,
              "d165 pixel art unexpected subpixel shimmer mode=%d sp=%u/%u "
              "tl=%u/%u\n",
              mode, (unsigned)sp_px[0][0], (unsigned)sp_px[1][0],
              (unsigned)tl_px[0][0], (unsigned)tl_px[1][0]);
      return false;
    }

    (void)mt_editor_preview_stop(&s->app.preview);
    s->app.playing = false;
  }

  /* Restore original project_dir cleanly before step 3. */
  if (!studio_open_project(s, base_dir)) {
    fprintf(stderr, "d165 failed to restore base project\n");
    return false;
  }
  printf("RENDER2D_MIXED_PROFILES_D165_OK sprites=2 atlas_pad=4 map_sheets=2 "
         "live_flip=1 reopen=1 modes=2\n");
  return true;
}

static bool write_rgba_png_size(const char *path, int w, int h, uint8_t r,
                                uint8_t g, uint8_t b, uint8_t a) {
  uint8_t *px = (uint8_t *)SDL_calloc((size_t)w * (size_t)h * 4U, 1U);
  if (!px)
    return false;
  for (size_t i = 0U; i < (size_t)w * (size_t)h; ++i) {
    px[i * 4U + 0U] = r;
    px[i * 4U + 1U] = g;
    px[i * 4U + 2U] = b;
    px[i * 4U + 3U] = a;
  }
  SDL_Surface *surf =
      SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, px, w * 4);
  const bool ok = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  SDL_free(px);
  return ok;
}

static bool write_smooth_cyan_bordered_png(const char *path) {
  /* 64x64 with 32x32 opaque cyan center and transparent border so subpixel
   * edge blending shifts smoothly when Smooth 2D moves by < 1 pixel. */
  uint8_t *px = (uint8_t *)SDL_calloc(64U * 64U * 4U, 1U);
  if (!px)
    return false;
  for (int y = 16; y < 48; ++y) {
    for (int x = 16; x < 48; ++x) {
      uint8_t *p = px + ((size_t)y * 64U + (size_t)x) * 4U;
      p[1] = 255U;
      p[2] = 255U;
      p[3] = 255U;
    }
  }
  SDL_Surface *surf =
      SDL_CreateSurfaceFrom(64, 64, SDL_PIXELFORMAT_RGBA32, px, 64 * 4);
  const bool ok = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  SDL_free(px);
  return ok;
}

static bool find_cyan_centroid(const MtImage *img, float *out_cx, int *out_x0,
                               int *out_w) {
  double wsum = 0.0, xsum = 0.0;
  int x0 = (int)img->width, x1 = -1;
  for (uint32_t y = 0U; y < img->height; ++y) {
    for (uint32_t x = 0U; x < img->width; ++x) {
      const uint8_t *p = img->rgba + ((size_t)y * img->width + x) * 4U;
      if (p[0] < 40U && p[1] > 40U && p[2] > 40U) {
        const double wt = (double)p[1] + (double)p[2];
        wsum += wt;
        xsum += wt * (double)x;
        if ((int)x < x0)
          x0 = (int)x;
        if ((int)x > x1)
          x1 = (int)x;
      }
    }
  }
  if (wsum <= 0.0 || x1 < x0)
    return false;
  *out_cx = (float)(xsum / wsum);
  if (out_x0)
    *out_x0 = x0;
  if (out_w)
    *out_w = x1 - x0 + 1;
  return true;
}

static bool check_fractional_zoom_and_scale_d166(Studio *s,
                                                 const char *base_dir) {
  char d166_dir[1024], adir[1100], p_red[1180], p_grn[1180], p_cyn[1180],
      p_yel[1180], p_tmj[1180];
  if (SDL_snprintf(d166_dir, sizeof d166_dir, "%s_d166", base_dir) >=
          (int)sizeof d166_dir ||
      !studio_new_project(s, d166_dir, "FractionalZoomD166"))
    return false;
  if (SDL_snprintf(adir, sizeof adir, "%s/assets", d166_dir) >=
          (int)sizeof adir ||
      SDL_snprintf(p_red, sizeof p_red, "%s/px_red.png", adir) >=
          (int)sizeof p_red ||
      SDL_snprintf(p_grn, sizeof p_grn, "%s/px_grn.png", adir) >=
          (int)sizeof p_grn ||
      SDL_snprintf(p_cyn, sizeof p_cyn, "%s/sm_cyan.png", adir) >=
          (int)sizeof p_cyn ||
      SDL_snprintf(p_yel, sizeof p_yel, "%s/px_tile.png", adir) >=
          (int)sizeof p_yel ||
      SDL_snprintf(p_tmj, sizeof p_tmj, "%s/row.tmj", adir) >=
          (int)sizeof p_tmj)
    return false;
  (void)SDL_CreateDirectory(adir);

  if (!write_rgba_png_size(p_red, 32, 32, 255, 0, 0, 255) ||
      !write_rgba_png_size(p_grn, 32, 32, 0, 255, 0, 255) ||
      !write_smooth_cyan_bordered_png(p_cyn) ||
      !write_rgba_png_size(p_yel, 32, 32, 255, 255, 0, 255))
    return false;

  /* 3 adjacent Pixel Art yellow tiles along x = [-2, 1], y = [1, 2]. */
  static const char kTmj[] =
      "{\n"
      "  \"type\": \"map\", \"orientation\": \"orthogonal\",\n"
      "  \"renderorder\": \"right-down\", \"infinite\": true,\n"
      "  \"tilewidth\": 32, \"tileheight\": 32,\n"
      "  \"tilesets\": [{\n"
      "    \"firstgid\": 1, \"name\": \"yel\", \"image\": \"px_tile.png\",\n"
      "    \"imagewidth\": 32, \"imageheight\": 32,\n"
      "    \"tilewidth\": 32, \"tileheight\": 32, \"columns\": 1,\n"
      "    \"tilecount\": 1\n"
      "  }],\n"
      "  \"layers\": [{\n"
      "    \"id\": 1, \"name\": \"Row\", \"type\": \"tilelayer\",\n"
      "    \"visible\": true, \"opacity\": 1,\n"
      "    \"chunks\": [{\"x\": -2, \"y\": -2, \"width\": 3, \"height\": 1,\n"
      "                 \"data\": [1, 1, 1]}]\n"
      "  }]\n"
      "}\n";
  if (!SDL_SaveFile(p_tmj, kTmj, sizeof kTmj - 1U))
    return false;

  studio_reload_assets(s);
  (void)studio_asset_sync_registry(s);
  const MtAssetImportMeta meta_px =
      mt_asset_import_meta_for_profile(MT_ASSET_PROFILE_PIXEL_ART);
  const MtAssetImportMeta meta_sm =
      mt_asset_import_meta_for_profile(MT_ASSET_PROFILE_SMOOTH_2D);
  if (!studio_set_asset_import_meta(s, "assets/px_red.png", meta_px) ||
      !studio_set_asset_import_meta(s, "assets/px_grn.png", meta_px) ||
      !studio_set_asset_import_meta(s, "assets/px_tile.png", meta_px) ||
      !studio_set_asset_import_meta(s, "assets/sm_cyan.png", meta_sm) ||
      !editor_map_import(s, p_tmj)) {
    fprintf(stderr, "d166 asset/map setup failed\n");
    return false;
  }

  s->app.scene.count = 0;
  s->studio_rule_count = 0;
  s->sky = false;
  studio_camera2d_init(&s->camera2d);
  s->home_zoom = 40.0f;
  if (!add_sprite_node(s, 601U, "PxRed", "assets/px_red.png",
                       (MtVec2){-2.37f, -0.73f}, (MtVec2){1.0f, 1.0f}) ||
      !add_sprite_node(s, 602U, "PxGrn", "assets/px_grn.png",
                       (MtVec2){0.42f, -0.73f}, (MtVec2){0.73f, 0.73f}) ||
      !add_sprite_node(s, 603U, "SmCyan", "assets/sm_cyan.png",
                       (MtVec2){2.60f, -0.73f}, (MtVec2){2.0f, 2.0f}))
    return false;

  const MtRect full = {0.0f, 0.0f, (float)s->app.width, (float)s->app.height};

  /* 1. All 7 zoom factors (25/50/58/75/100/150/200%): verify zero inter-tile
   *    seams across adjacent Pixel Art external map tiles at fractional zoom.
   */
  static const float kZoomFactors[7] = {0.25f, 0.50f, 0.58f, 0.75f,
                                        1.00f, 1.50f, 2.00f};
  if (!studio_runtime_start_play(s))
    return false;
  s->camera2d.pixel_perfect = false;
  s->camera2d.base_width = 0;
  s->camera2d.base_height = 0;
  for (size_t zi = 0U; zi < 7U; ++zi) {
    const float z = s->home_zoom * kZoomFactors[zi];
    s->app.camera = (MtCamera2){.position = {0.137f, -0.219f}, .zoom = z};
    MtImage cap = {0};
    if (!capture_scene_frame(s, &s->app.preview.runtime, full, &cap))
      return false;
    /* Find yellow tile strip bounding box and confirm ZERO interior dark gaps
     * along its center row. */
    int y_x0 = (int)cap.width, y_x1 = -1, y_y0 = (int)cap.height, y_y1 = -1;
    for (uint32_t y = 0U; y < cap.height; ++y) {
      for (uint32_t x = 0U; x < cap.width; ++x) {
        const uint8_t *p = cap.rgba + ((size_t)y * cap.width + x) * 4U;
        if (p[0] > 200U && p[1] > 200U && p[2] < 40U) {
          if ((int)x < y_x0)
            y_x0 = (int)x;
          if ((int)x > y_x1)
            y_x1 = (int)x;
          if ((int)y < y_y0)
            y_y0 = (int)y;
          if ((int)y > y_y1)
            y_y1 = (int)y;
        }
      }
    }
    const int mid_y = (y_y0 + y_y1) / 2;
    int seam_holes = 0;
    if (y_x1 > y_x0 + 4 && mid_y >= 0 && (uint32_t)mid_y < cap.height) {
      for (int x = y_x0; x <= y_x1; ++x) {
        const uint8_t *p =
            cap.rgba + ((size_t)mid_y * cap.width + (size_t)x) * 4U;
        if (p[0] < 180U || p[1] < 180U)
          ++seam_holes;
      }
    } else {
      seam_holes = 999;
    }
    mt_image_free(&cap);
    if (seam_holes != 0) {
      fprintf(stderr, "d166 tile seam detected at zoom=%.2f holes=%d\n",
              (double)kZoomFactors[zi], seam_holes);
      return false;
    }
  }

  /* 2. Moving fractional camera pan at 58% zoom (pixel_perfect = false):
   *    Pixel Art sprites stay 100% jitter-free (0 width/height jitter, 0
   *    relative drift, 0 subpixel error). */
  enum { PAN_FRAMES = 16 };
  const float z58 = s->home_zoom * 0.58f;
  MtVec2 pos_a[PAN_FRAMES], pos_b[PAN_FRAMES];
  int wa[PAN_FRAMES], ha[PAN_FRAMES], wb[PAN_FRAMES], hb[PAN_FRAMES];
  for (int f = 0; f < PAN_FRAMES; ++f) {
    s->app.camera = (MtCamera2){
        .position = {(float)f * 0.037f, -(float)f * 0.019f},
        .zoom = z58,
    };
    MtImage cap = {0};
    if (!capture_scene_frame(s, &s->app.preview.runtime, full, &cap))
      return false;
    int ax = 0, ay = 0, bx = 0, by = 0;
    const bool got_a = find_bbox(&cap, true, &ax, &ay, &wa[f], &ha[f]);
    const bool got_b = find_bbox(&cap, false, &bx, &by, &wb[f], &hb[f]);
    mt_image_free(&cap);
    if (!got_a || !got_b) {
      fprintf(stderr, "d166 pan bbox missing at frame %d\n", f);
      return false;
    }
    pos_a[f] = (MtVec2){(float)ax, (float)ay};
    pos_b[f] = (MtVec2){(float)bx, (float)by};
  }
  StudioPixelJitterReport rep_a, rep_b;
  studio_camera2d_measure_jitter(pos_a, pos_b, wa, ha, PAN_FRAMES, &rep_a);
  studio_camera2d_measure_jitter(pos_b, NULL, wb, hb, PAN_FRAMES, &rep_b);
  if (rep_a.width_jitter_px != 0 || rep_a.height_jitter_px != 0 ||
      rep_b.width_jitter_px != 0 || rep_b.height_jitter_px != 0 ||
      rep_a.max_rel_drift_px != 0.0f || rep_a.reversals != 0 ||
      rep_a.max_subpixel_err != 0.0f) {
    fprintf(stderr,
            "d166 fractional pan pixel-art jitter: a=(w=%d h=%d rel=%.3f "
            "rev=%d) b=(w=%d h=%d)\n",
            rep_a.width_jitter_px, rep_a.height_jitter_px,
            (double)rep_a.max_rel_drift_px, rep_a.reversals,
            rep_b.width_jitter_px, rep_b.height_jitter_px);
    return false;
  }

  /* 3. Mixed sub-pixel separation even with camera2d.pixel_perfect == true:
   *    shifting camera by 0.35px keeps Pixel Art locked while Smooth 2D
   *    centroid glides smoothly by ~0.35px! */
  s->camera2d.pixel_perfect = true;
  s->camera2d.base_width = 0;
  s->camera2d.base_height = 0;
  int rx[2] = {0}, ry[2] = {0}, rw[2] = {0}, rh[2] = {0};
  float cyn_cx[2] = {0.0f, 0.0f};
  for (int ph = 0; ph < 2; ++ph) {
    const float shift_px = ph == 0 ? 0.05f : 0.40f;
    s->app.camera =
        (MtCamera2){.position = {-shift_px / z58, 0.0f}, .zoom = z58};
    MtImage cap = {0};
    if (!capture_scene_frame(s, &s->app.preview.runtime, full, &cap))
      return false;
    const bool ok_r = find_bbox(&cap, true, &rx[ph], &ry[ph], &rw[ph], &rh[ph]);
    const bool ok_c = find_cyan_centroid(&cap, &cyn_cx[ph], NULL, NULL);
    mt_image_free(&cap);
    if (!ok_r || !ok_c) {
      fprintf(stderr, "d166 subpixel probe missing ph=%d\n", ph);
      return false;
    }
  }
  const float cyn_shift = cyn_cx[1] - cyn_cx[0];
  if (rx[0] != rx[1] || rw[0] != rw[1] || cyn_shift < 0.15f ||
      cyn_shift > 0.60f) {
    fprintf(
        stderr,
        "d166 subpixel separation failed rx=%d/%d rw=%d/%d cyn_shift=%.3f\n",
        rx[0], rx[1], rw[0], rw[1], (double)cyn_shift);
    return false;
  }

  /* 4. Edit scale vs Game scale separation:
   *    Edit zoom = 175% (70 px/unit), while Game camera has pixel_perfect=true
   *    320x180 -> integer_scale=2 -> 24 px/unit on 640x360! */
  (void)mt_editor_preview_stop(&s->app.preview);
  s->app.playing = false;
  s->app.camera = (MtCamera2){.position = {0.0f, 0.0f}, .zoom = 70.0f};
  s->camera2d.pixel_perfect = true;
  s->camera2d.base_width = 320;
  s->camera2d.base_height = 180;
  s->camera2d.zoom = 0.58f;

  int edit_x = 0, edit_y = 0, edit_w = 0, edit_h = 0;
  {
    MtImage cap = {0};
    if (!capture_scene_frame(s, &s->app.scene, full, &cap) ||
        !find_bbox(&cap, true, &edit_x, &edit_y, &edit_w, &edit_h)) {
      mt_image_free(&cap);
      fprintf(stderr, "d166 edit scale capture failed\n");
      return false;
    }
    mt_image_free(&cap);
  }
  if (!studio_runtime_start_play(s))
    return false;
  int game_int_x = 0, game_int_y = 0, game_int_w = 0, game_int_h = 0;
  {
    MtImage cap = {0};
    if (!capture_scene_frame(s, &s->app.preview.runtime, full, &cap) ||
        !find_bbox(&cap, true, &game_int_x, &game_int_y, &game_int_w,
                   &game_int_h)) {
      mt_image_free(&cap);
      fprintf(stderr, "d166 game integer scale capture failed\n");
      return false;
    }
    mt_image_free(&cap);
  }
  s->camera2d.pixel_perfect = false;
  int game_frac_x = 0, game_frac_y = 0, game_frac_w = 0, game_frac_h = 0;
  {
    MtImage cap = {0};
    if (!capture_scene_frame(s, &s->app.preview.runtime, full, &cap) ||
        !find_bbox(&cap, true, &game_frac_x, &game_frac_y, &game_frac_w,
                   &game_frac_h)) {
      mt_image_free(&cap);
      fprintf(stderr, "d166 game fractional scale capture failed\n");
      return false;
    }
    mt_image_free(&cap);
  }
  (void)mt_editor_preview_stop(&s->app.preview);
  s->app.playing = false;

  const int iscale_expect = studio_camera2d_integer_scale(
      (int)s->app.width, (int)s->app.height, 320, 180);
  const int expect_int_w =
      (int)roundf(fmaxf(8.0f, (float)iscale_expect * 12.0f));
  const float tex_scale_58 =
      mt_view_texture_scale_ratio((float)game_frac_w, 32U);
  if (edit_w < 68 || edit_w > 72 || game_int_w < expect_int_w - 2 ||
      game_int_w > expect_int_w + 2 || game_int_w == edit_w ||
      game_frac_w < 39 || game_frac_w > 43 ||
      fabsf(tex_scale_58 - ((float)game_frac_w / 32.0f)) > 1e-4f) {
    fprintf(stderr,
            "d166 edit vs game scale failed edit_w=%d game_int_w=%d "
            "(expect=%d) game_frac_w=%d\n",
            edit_w, game_int_w, expect_int_w, game_frac_w);
    return false;
  }

  if (!studio_open_project(s, base_dir))
    return false;
  printf("RENDER2D_SCALE_SNAP_D166_OK zooms=7 pan_px_jitter=0 "
         "smooth_subpixel=1 tile_seam=0 edit_vs_game=1\n");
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

  /* 2.5. D16.5: Pixel Art ve Smooth 2D profilleri aynı sahnede (sprite,
   *      kenar genişletmeli atlas ve dış harita karoları). */
  if (!check_mixed_profiles_sprites_and_map_d165(s, project_dir))
    return false;

  /* 2.6. D16.6: Kesirli zoom (%25..%200), kamera kaydırmasında profile göre
   *      piksel hizalama ve düzenleme/oyun ölçeği ayrımı. */
  if (!check_fractional_zoom_and_scale_d166(s, project_dir))
    return false;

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
