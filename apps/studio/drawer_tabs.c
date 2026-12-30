#include "panels.h"
#include "widgets.h"
#include <math.h>

typedef struct {
  float left, right, x, y, row_h, gap_x, gap_y;
} FlowRow;

static MtRect flow_next(FlowRow *f, float bw) {
  if (f->x > f->left + 0.5f && f->x + bw > f->right + 0.5f) {
    f->x = f->left;
    f->y += f->row_h + f->gap_y;
  }
  const MtRect r = studio_ui_area(f->x, f->y, bw, f->row_h);
  f->x += bw + f->gap_x;
  return r;
}

void drawer_timeline_browser(Studio *s, float rx, float ry, float rw,
                             float rh) {
  const StudioTheme *th = studio_theme_current();
  const MtEditorScene *sc =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  const MtEditorNode *sel_node =
      s->app.selected < sc->count ? &sc->nodes[s->app.selected] : NULL;
  const StudioNodeTimeline *nt =
      sel_node
          ? studio_timeline_bank_find_const(&s->timeline_bank, sel_node->id)
          : NULL;
  const uint32_t dur_ms = nt ? SDL_max(100U, nt->duration_ms) : 2000U;
  const bool loop = nt ? nt->loop : true;
  if (s->tl_playhead_ms > dur_ms)
    s->tl_playhead_ms = dur_ms;
  s->tl_selected_prop =
      SDL_clamp(s->tl_selected_prop, 0, (int)STUDIO_PROP_COUNT - 1);
  const StudioKeyTrack *sel_tr = nt ? &nt->tracks[s->tl_selected_prop] : NULL;
  if (!sel_tr || s->tl_selected_key < 0 || s->tl_selected_key >= sel_tr->count)
    s->tl_selected_key = -1;
  const StudioKeyframe *sel_kf = (sel_tr && s->tl_selected_key >= 0)
                                     ? &sel_tr->keys[s->tl_selected_key]
                                     : NULL;

  static const char *const kEaseNames[STUDIO_EASE_COUNT] = {"Lin", "In", "Out",
                                                            "I-O", "Step"};
  static const char *const kPropNames[STUDIO_PROP_COUNT] = {
      "Pos X", "Pos Y", "Rot", "Scale X", "Scale Y", "Visible"};

  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 3.0f,
                  .row_h = 20.0f,
                  .gap_x = 4.0f,
                  .gap_y = 2.0f};
  const bool editable = !s->app.playing && sel_node != NULL;
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), TL_PLAY, 0, -1,
                      s->tl_playing ? "Stop" : "Play", s->tl_playing,
                      s->app.playing, s->tl_playing ? BTN_STOP : BTN_PLAY);
  studio_ui_ui_button(s, flow_next(&flow, 24.0f), TL_REWIND, 0, -1, "|<", false,
                      s->app.playing, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 48.0f), TL_ADD_KEY, 0, -1, "+ Key",
                      false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), TL_KEY_ALL, 0, -1, "+ All",
                      false, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 34.0f), TL_DEL_KEY, 0, -1, "Del",
                      false, !editable || !sel_kf, BTN_DEFAULT);
  char ease_lbl[16];
  SDL_snprintf(ease_lbl, sizeof(ease_lbl), "%s",
               sel_kf ? kEaseNames[sel_kf->ease] : "Ease");
  studio_ui_ui_button(s, flow_next(&flow, 42.0f), TL_EASE, 0, -1, ease_lbl,
                      sel_kf != NULL, !editable || !sel_kf, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 42.0f), TL_LOOP, 0, -1,
                      loop ? "Loop" : "Once", loop, !editable, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 38.0f), TL_DUR_DEC, 0, -1, "-0.5",
                      false, !editable || dur_ms <= 500U, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 38.0f), TL_DUR_INC, 0, -1, "+0.5",
                      false, !editable || dur_ms >= 30000U, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 40.0f), TL_SNAP, 0, -1, "Snap",
                      !s->tl_snap_off, false, BTN_DEFAULT);
  studio_ui_ui_button(s, flow_next(&flow, 44.0f), TL_ADD_EVENT, 0, -1, "+ Evt",
                      false, !editable, BTN_DEFAULT);

  char tc[64];
  if (sel_node)
    SDL_snprintf(tc, sizeof(tc), "%.2fs / %.2fs · %s",
                 (double)s->tl_playhead_ms / 1000.0, (double)dur_ms / 1000.0,
                 sel_node->name);
  else
    SDL_snprintf(tc, sizeof(tc), "%.2fs / %.2fs",
                 (double)s->tl_playhead_ms / 1000.0, (double)dur_ms / 1000.0);
  if (flow.right - flow.x >= 72.0f)
    studio_ui_label(s, flow.x + 4.0f, flow.y + flow.row_h * 0.5f, 0,
                    th->text_secondary, tc, flow.right - flow.x - 4.0f);

  const float grid_y = flow.y + flow.row_h + 3.0f;
  const float grid_h = fmaxf(44.0f, (ry + rh) - grid_y - 3.0f);
  const float label_w = rw >= 500.0f ? 78.0f : 64.0f;
  const float track_x = rx + 8.0f + label_w;
  const float track_w = fmaxf(120.0f, rw - label_w - 16.0f);
  const float ruler_h = 15.0f;
  const MtRect ruler = studio_ui_area(track_x, grid_y, track_w, ruler_h);
  s->tl_ruler_rect = ruler;

  /* Zaman cetveli (scrubbing). */
  const bool ruler_hov = studio_ui_hot(s, ruler, TL_RULER, 0);
  studio_ui_box(s, studio_ui_area(rx + 8.0f, grid_y, label_w - 2.0f, ruler_h),
                th->surface);
  studio_ui_label_ui(s, rx + 12.0f, grid_y + ruler_h * 0.5f, 0, th->text_muted,
                     "Track", label_w - 10.0f);
  studio_ui_box(s, ruler, ruler_hov ? th->hover : th->surface);
  studio_ui_box(s,
                studio_ui_area(track_x, grid_y + ruler_h - 1.0f, track_w, 1.0f),
                th->separator);

  const uint32_t tick_step = dur_ms <= 2000U   ? 500U
                             : dur_ms <= 6000U ? 1000U
                                               : 2000U;
  const float lanes_y = grid_y + ruler_h;
  const float lanes_h = fmaxf(36.0f, grid_h - ruler_h);
  const float lane_h = fmaxf(12.0f, floorf(lanes_h / (float)STUDIO_PROP_COUNT));
  const float total_lanes_h = lane_h * (float)STUDIO_PROP_COUNT;
  s->tl_track_area = studio_ui_area(track_x, lanes_y, track_w, total_lanes_h);

  for (uint32_t t = 0; t <= dur_ms; t += tick_step) {
    const float tx =
        track_x + 4.0f + ((float)t / (float)dur_ms) * (track_w - 8.0f);
    studio_ui_box(s, studio_ui_area(tx, grid_y + ruler_h - 5.0f, 1.0f, 5.0f),
                  th->text_muted);
    if (tx + 24.0f <= track_x + track_w) {
      char lbl[16];
      SDL_snprintf(lbl, sizeof(lbl), "%.1fs", (double)t / 1000.0);
      studio_ui_label_ui(s, tx + 2.0f, grid_y + 6.5f, 0, th->text_muted, lbl,
                         32.0f);
    }
  }

  for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
    const float ly = lanes_y + (float)p * lane_h;
    const MtRect hdr =
        studio_ui_area(rx + 8.0f, ly, label_w - 2.0f, lane_h - 1.0f);
    const bool p_sel = (p == s->tl_selected_prop);
    const bool p_hov = studio_ui_hot(s, hdr, TL_SELECT_TRACK, p);
    const bool has_k = nt && nt->tracks[p].count > 0;
    studio_ui_box(s, hdr,
                  p_sel   ? th->focus_tint
                  : p_hov ? th->hover
                          : (p % 2 == 0 ? th->panel : th->surface));
    if (p_sel)
      studio_ui_left_accent_bar(s, hdr, th->focus);
    if (has_k)
      studio_ui_box(s,
                    studio_ui_area(hdr.x + hdr.width - 7.0f,
                                   ly + lane_h * 0.5f - 2.0f, 4.0f, 4.0f),
                    th->focus);
    studio_ui_label_ui(s, hdr.x + 6.0f, ly + lane_h * 0.5f, 0,
                       p_sel ? th->text_primary : th->text_secondary,
                       kPropNames[p], label_w - 16.0f);

    const MtRect lane = studio_ui_area(track_x, ly, track_w, lane_h - 1.0f);
    studio_ui_box(s, lane,
                  p_sel ? th->surface
                        : (p % 2 == 0 ? th->background : th->panel));
    for (uint32_t t = 0; t <= dur_ms; t += tick_step) {
      const float tx =
          track_x + 4.0f + ((float)t / (float)dur_ms) * (track_w - 8.0f);
      studio_ui_box(s, studio_ui_area(tx, ly, 1.0f, lane_h - 1.0f),
                    th->separator);
    }
    if (nt) {
      const StudioKeyTrack *tr = &nt->tracks[p];
      const float ksz = fminf(9.0f, fmaxf(6.0f, lane_h - 4.0f));
      for (int k = 0; k < tr->count; ++k) {
        const StudioKeyframe *kf = &tr->keys[k];
        const uint32_t clamped_t = kf->time_ms > dur_ms ? dur_ms : kf->time_ms;
        const float kx = track_x + 4.0f +
                         ((float)clamped_t / (float)dur_ms) * (track_w - 8.0f);
        const MtRect kr = studio_ui_area(kx - ksz * 0.5f,
                                         ly + (lane_h - ksz) * 0.5f, ksz, ksz);
        const int hit_id = (p << 12) | (k & 0xFFF);
        const bool k_hov = studio_ui_hot(s, kr, TL_KEY_HIT, hit_id);
        const bool k_sel =
            (p == s->tl_selected_prop && k == s->tl_selected_key);
        const uint32_t fill = k_sel                          ? th->focus
                              : k_hov                        ? th->focus_hover
                              : kf->ease == STUDIO_EASE_STEP ? th->play
                              : kf->ease != STUDIO_EASE_LINEAR
                                  ? th->pause
                                  : th->text_secondary;
        studio_ui_rounded_framed(s, kr, 2.0f, fill,
                                 k_sel ? th->text_primary : th->border);
      }
    }
  }

  if (!sel_node) {
    studio_ui_label(s, track_x + 10.0f, lanes_y + total_lanes_h * 0.5f, 0,
                    th->text_muted,
                    "Select an object to edit its keyframe timeline.",
                    fmaxf(80.0f, track_w - 20.0f));
  }

  /* Zaman çizelgesi olay işaretçileri. */
  for (int e = 0; e < s->anim_events.count; ++e) {
    const StudioAnimEvent *ev = &s->anim_events.items[e];
    if (ev->time_ms > dur_ms)
      continue;
    const float ex = track_x + 4.0f +
                     ((float)ev->time_ms / (float)dur_ms) * (track_w - 8.0f);
    studio_ui_rounded_box_alpha(
        s, studio_ui_area(ex - 2.5f, grid_y + 2.0f, 5.0f, 9.0f), 1.0f, th->play,
        0.95f);
  }

  /* Oynatma başlığı (playhead) çizgisi ve üst şapkası. */
  const float ph_x =
      track_x + 4.0f +
      ((float)s->tl_playhead_ms / (float)dur_ms) * (track_w - 8.0f);
  const uint32_t ph_col = s->tl_playing ? th->play : th->focus;
  studio_ui_box(s, studio_ui_area(ph_x - 4.0f, grid_y, 9.0f, 5.0f), ph_col);
  studio_ui_box(
      s,
      studio_ui_area(ph_x, grid_y + 5.0f, 2.0f, ruler_h - 5.0f + total_lanes_h),
      ph_col);
}

void drawer_anim_browser(Studio *s, float rx, float ry, float rw, float rh) {
  if (s->anim_view_mode == 1) {
    drawer_timeline_browser(s, rx, ry, rw, rh);
    return;
  }
  const StudioTheme *th = studio_theme_current();
  const MtEditorScene *sc =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  const MtEditorNode *sel_node =
      s->app.selected < sc->count ? &sc->nodes[s->app.selected] : NULL;
  const StudioAnimClip *clip =
      sel_node ? studio_anim_bank_find_const(&s->anim_bank, sel_node->id)
               : NULL;
  const size_t frame_count = clip ? clip->count : s->timeline.count;
  const MtAnimMode mode = clip ? clip->mode : s->timeline.mode;
  if (frame_count == 0)
    s->anim_selected = 0;
  else if (s->anim_selected < 0)
    s->anim_selected = 0;
  else if ((size_t)s->anim_selected >= frame_count)
    s->anim_selected = (int)frame_count - 1;

  const bool wide = rw >= 620.0f;
  const float btn_h = wide ? 22.0f : 20.0f;
  FlowRow flow = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = ry + 4.0f,
                  .row_h = btn_h,
                  .gap_x = 4.0f,
                  .gap_y = 3.0f};
  studio_ui_button(s, flow_next(&flow, 66.0f), ANIM_ADD, 0, -1, "+ Frame",
                   false);
  studio_ui_button(s, flow_next(&flow, 24.0f), ANIM_MOVE_LEFT, 0, ARROW_LEFT,
                   NULL, false);
  studio_ui_button(s, flow_next(&flow, 24.0f), ANIM_MOVE_RIGHT, 0, ARROW_RIGHT,
                   NULL, false);
  studio_ui_button(s, flow_next(&flow, 42.0f), ANIM_DEC_MS, 0, -1, "- ms",
                   false);
  studio_ui_button(s, flow_next(&flow, 44.0f), ANIM_INC_MS, 0, -1, "+ ms",
                   false);
  studio_ui_button(s, flow_next(&flow, 48.0f), ANIM_MODE, 0, -1,
                   mode == MT_ANIM_LOOP ? "Loop" : "Once",
                   mode == MT_ANIM_LOOP);
  studio_ui_ui_button(s, flow_next(&flow, 46.0f), ANIM_PLAY, 0, -1,
                      s->anim_playing ? "Stop" : "Play", s->anim_playing, false,
                      s->anim_playing ? BTN_STOP : BTN_PLAY);
  if (!s->app.playing && frame_count > 0)
    studio_ui_button(s, flow_next(&flow, 54.0f), ANIM_DELETE, 0, -1, "Delete",
                     false);

  if (!s->app.playing) {
    if (!wide) {
      flow.x = flow.left;
      flow.y += flow.row_h + flow.gap_y;
    }
    studio_ui_button(s, flow_next(&flow, 54.0f), ANIM_ADD_PNG, 0, -1, "+ PNG",
                     false);
    studio_ui_button(s, flow_next(&flow, 76.0f), ANIM_BIND_PNG, 0, -1,
                     "Bind PNG", false);
    studio_ui_button(s, flow_next(&flow, 76.0f), ANIM_NEXT_PNG, 0, -1,
                     "Next PNG", false);
    if (wide) {
      flow.x = flow.left;
      flow.y += flow.row_h + flow.gap_y;
    }
    studio_ui_button(s, flow_next(&flow, 58.0f), ANIM_ADD_ATLAS, 0, -1,
                     "+ Atlas", false);
    studio_ui_button(s, flow_next(&flow, 82.0f), ANIM_BIND_ATLAS, 0, -1,
                     "Bind Atlas", false);
    studio_ui_button(s, flow_next(&flow, 82.0f), ANIM_NEXT_ATLAS, 0, -1,
                     "Next Atlas", false);
    studio_ui_button(s, flow_next(&flow, 88.0f), ANIM_NEXT_ATLAS_FRAME, 0, -1,
                     "Next Frame", false);
    studio_ui_button(s, flow_next(&flow, 60.0f), ANIM_RELOAD_ATLAS, 0, -1,
                     "Reload", false);
    studio_ui_ui_button(s, flow_next(&flow, 48.0f), ANIM_SLICE_TOGGLE, 0, -1,
                        "Slice", s->anim_slicer_open, false, BTN_DEFAULT);
  }

  const int ai = studio_active_atlas_index(s);
  const int afi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
  int broken_atlas = -1;
  for (int k = 0; k < s->atlas_count; ++k) {
    if (s->atlases[k].broken) {
      broken_atlas = k;
      break;
    }
  }
  const float info_x =
      (flow.right - flow.x >= 110.0f) ? (flow.x + 4.0f) : flow.left;
  const float info_y = (flow.right - flow.x >= 110.0f)
                           ? (flow.y + flow.row_h * 0.5f)
                           : (flow.y + flow.row_h + 10.0f);
  const float info_w = fmaxf(60.0f, flow.right - info_x);
  if (!s->app.playing && ai >= 0 && afi >= 0) {
    const StudioAtlas *at = &s->atlases[ai];
    const StudioAtlasFrame *af = &at->frames[afi];
    studio_ui_rounded_framed(
        s, studio_ui_area(info_x, info_y - 8.0f, 18.0f, 16.0f), 3.0f,
        th->background, th->border);
    panel_thumbnail_region(
        s, af->texture, af->uv_min, af->uv_max, af->aspect,
        studio_ui_area(info_x + 1.0f, info_y - 7.0f, 16.0f, 14.0f));
    char atlas_info[192];
    SDL_snprintf(atlas_info, sizeof(atlas_info), "Atlas: %s#%s (%dx%d · %d,%d)",
                 at->name, af->id, af->w, af->h, af->x, af->y);
    studio_ui_label(s, info_x + 22.0f, info_y, 0, th->text_primary, atlas_info,
                    fmaxf(36.0f, info_w - 22.0f));
  } else if (!s->app.playing && broken_atlas >= 0) {
    s->non_color_error_drawn = true;
    char err_info[192];
    SDL_snprintf(err_info, sizeof(err_info), "[!] Broken atlas: %s",
                 s->atlases[broken_atlas].name);
    studio_ui_label(s, info_x, info_y, 0, th->stop, err_info, info_w);
  } else {
    char obj_info[192];
    const int pi = studio_active_png_index(s);
    if (sel_node && clip) {
      SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · %zu %s (%s)",
                   sel_node->name, clip->count,
                   clip->count == 1 ? "frame" : "frames",
                   clip->mode == MT_ANIM_LOOP ? "Loop" : "Once");
    } else if (sel_node && pi >= 0) {
      SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · PNG: %s",
                   sel_node->name, s->media[pi].name);
    } else if (sel_node) {
      SDL_snprintf(obj_info, sizeof(obj_info), "Object: %s · No clip",
                   sel_node->name);
    } else {
      SDL_strlcpy(obj_info, "No object selected (scene timeline)",
                  sizeof(obj_info));
    }
    studio_ui_label(s, info_x, info_y, 0,
                    sel_node ? th->text_primary : th->text_secondary, obj_info,
                    info_w);
  }

  if (!s->app.playing && s->anim_slicer_open) {
    const float sy = fmaxf(flow.y + flow.row_h, info_y + 9.0f) + 4.0f;
    FlowRow sf = {.left = rx + 8.0f,
                  .right = rx + rw - 8.0f,
                  .x = rx + 8.0f,
                  .y = sy,
                  .row_h = 22.0f,
                  .gap_x = 4.0f,
                  .gap_y = 4.0f};
    studio_ui_ui_button(s, flow_next(&sf, 72.0f), ANIM_SLICE_PNG, 0, -1,
                        "Slice PNG", false, false, BTN_PLAY);
    studio_ui_ui_button(s, flow_next(&sf, 36.0f), ANIM_SLICE_CW, -1, -1, "CW -",
                        false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 36.0f), ANIM_SLICE_CW, 1, -1, "CW +",
                        false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 36.0f), ANIM_SLICE_CH, -1, -1, "CH -",
                        false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 36.0f), ANIM_SLICE_CH, 1, -1, "CH +",
                        false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 40.0f), ANIM_SLICE_MARGIN, -1, -1,
                        "Mrg-", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 40.0f), ANIM_SLICE_MARGIN, 1, -1,
                        "Mrg+", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 40.0f), ANIM_SLICE_SPACING, -1, -1,
                        "Spc-", false, false, BTN_DEFAULT);
    studio_ui_ui_button(s, flow_next(&sf, 40.0f), ANIM_SLICE_SPACING, 1, -1,
                        "Spc+", false, false, BTN_DEFAULT);
    char sl_info[128];
    const int pi = studio_active_png_index(s);
    SDL_snprintf(sl_info, sizeof(sl_info),
                 "Grid %dx%d · margin %d · spacing %d · PNG: %s",
                 s->atlas_slice_w, s->atlas_slice_h, s->atlas_slice_margin,
                 s->atlas_slice_spacing,
                 pi >= 0 ? s->media[pi].name : "(none)");
    studio_ui_label(s, rx + 10.0f, sf.y + sf.row_h + 14.0f, 0,
                    th->text_secondary, sl_info, fmaxf(80.0f, rw - 20.0f));
    return;
  }
  const float cards_top = fmaxf(flow.y + flow.row_h, info_y + 9.0f) + 4.0f;
  const float cards_avail_h = (ry + rh) - cards_top - 4.0f;
  if (!frame_count) {
    const char *empty_msg =
        clip       ? "Clip is empty. Click + PNG or + Atlas to add frames."
        : sel_node ? "Click + PNG, + Atlas, or + Frame to add frames."
                   : "Click + Frame to add a timeline frame.";
    studio_ui_label(s, rx + 10.0f,
                    cards_top + fminf(24.0f, cards_avail_h * 0.5f), 0,
                    th->text_muted, empty_msg, fmaxf(80.0f, rw - 20.0f));
    return;
  }

  bool rt_active = false;
  size_t rt_current = 0;
  if (s->app.playing && clip) {
    for (int k = 0; k < s->anim_runtime_count; ++k) {
      if (s->anim_runtime[k].node_id == clip->node_id &&
          s->anim_runtime[k].active) {
        rt_active = true;
        rt_current = s->anim_runtime[k].state.current;
        break;
      }
    }
  }

  const float card_w = 78.0f;
  const float card_gap = 6.0f;
  const float card_h = SDL_clamp(cards_avail_h, 44.0f, 68.0f);
  const int cols =
      SDL_max(1, (int)((rw - 16.0f + card_gap) / (card_w + card_gap)));
  const int max_anim_scroll = SDL_max(0, (int)frame_count - cols);
  s->anim_scroll = SDL_clamp(s->anim_scroll, 0, max_anim_scroll);
  if (max_anim_scroll > 0) {
    const float head_y = ry - 26.0f;
    studio_ui_ui_button(
        s, studio_ui_area(rx + rw - 62.0f, head_y, 26.0f, 22.0f), ANIM_SCROLL,
        -1, ARROW_LEFT, NULL, false, s->anim_scroll <= 0, BTN_DEFAULT);
    studio_ui_ui_button(s,
                        studio_ui_area(rx + rw - 32.0f, head_y, 26.0f, 22.0f),
                        ANIM_SCROLL, 1, ARROW_RIGHT, NULL, false,
                        s->anim_scroll >= max_anim_scroll, BTN_DEFAULT);
  }
  const float thumb_h = card_h >= 64.0f ? 30.0f : 24.0f;
  const float title_dy = card_h >= 64.0f ? 42.0f : 36.0f;
  const float dur_dy = card_h >= 64.0f ? 56.0f : 49.0f;

  for (int slot = 0;
       slot < cols && (size_t)(s->anim_scroll + slot) < frame_count; ++slot) {
    const size_t j = (size_t)(s->anim_scroll + slot);
    const MtAnimFrame f = clip ? clip->frames[j] : s->timeline.frames[j];
    const MtRect card =
        studio_ui_area(rx + 8.0f + (float)slot * (card_w + card_gap), cards_top,
                       card_w, card_h);
    const bool hover = studio_ui_hot(s, card, ANIM_SELECT, (int)j);
    const bool active =
        s->app.playing ? (rt_active && rt_current == j)
                       : (s->anim_playing &&
                          ((clip && s->anim_preview_node_id == clip->node_id) ||
                           (!clip && s->anim_preview_node_id == 0)) &&
                          s->anim_state.current == j);
    const bool sel = (int)j == s->anim_selected;
    char t2[24];
    SDL_snprintf(t2, sizeof(t2), "%llu ms",
                 (unsigned long long)(f.duration_ns / UINT64_C(1000000)));
    if (clip) {
      const StudioAnimFrameSource *src = &clip->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        const StudioAtlasFrame *af = studio_atlas_find_frame(
            s, src->data.atlas.atlas_path, src->data.atlas.frame_id);
        const bool miss = !af || !af->texture.id;
        if (miss)
          s->non_color_error_drawn = true;
        studio_ui_rounded_framed(s, card, th->radius_card,
                                 active  ? th->play_tint
                                 : sel   ? th->focus_tint
                                 : hover ? th->hover
                                         : th->surface,
                                 miss     ? th->stop
                                 : active ? th->play
                                 : sel    ? th->focus
                                          : th->border);
        if (sel || active)
          studio_ui_left_accent_bar(s, card, active ? th->play : th->focus);
        studio_ui_rounded_framed(s,
                                 studio_ui_area(card.x + 5.0f, card.y + 4.0f,
                                                card_w - 10.0f, thumb_h),
                                 th->radius_control, th->background,
                                 miss ? th->stop : th->border);
        if (af)
          panel_thumbnail_region(
              s, af->texture, af->uv_min, af->uv_max, af->aspect,
              studio_ui_area(card.x + 7.0f, card.y + 6.0f, card_w - 14.0f,
                             thumb_h - 4.0f));
        else
          studio_ui_icon_sm(s, 13, card.x + (card_w - th->icon_sm) * 0.5f,
                            card.y + 4.0f + (thumb_h - th->icon_sm) * 0.5f,
                            th->stop);
        studio_ui_label(s, card.x + 6.0f, card.y + title_dy, 1,
                        miss ? th->stop : th->text_primary,
                        miss ? "[!] Missing" : af->id, card_w - 12.0f);
        studio_ui_label_numeric(
            s, card.x + card.width - 6.0f, card.y + dur_dy, 0,
            active ? th->text_primary : th->text_secondary, t2, card_w - 12.0f);
      } else {
        Media *fm = src->kind == STUDIO_ANIM_SRC_PNG_PATH
                        ? studio_find(s, src->data.png.path)
                        : NULL;
        const bool miss = src->kind == STUDIO_ANIM_SRC_PNG_PATH &&
                          (!fm || fm->broken || fm->audio || !fm->texture.id);
        if (miss)
          s->non_color_error_drawn = true;
        studio_ui_rounded_framed(s, card, th->radius_card,
                                 active  ? th->play_tint
                                 : sel   ? th->focus_tint
                                 : hover ? th->hover
                                         : th->surface,
                                 miss     ? th->stop
                                 : active ? th->play
                                 : sel    ? th->focus
                                          : th->border);
        if (sel || active)
          studio_ui_left_accent_bar(s, card, active ? th->play : th->focus);
        studio_ui_rounded_framed(s,
                                 studio_ui_area(card.x + 5.0f, card.y + 4.0f,
                                                card_w - 10.0f, thumb_h),
                                 th->radius_control, th->background,
                                 miss ? th->stop : th->border);
        panel_thumbnail(s, fm,
                        studio_ui_area(card.x + 7.0f, card.y + 6.0f,
                                       card_w - 14.0f, thumb_h - 4.0f));
        studio_ui_label(s, card.x + 6.0f, card.y + title_dy, 1,
                        miss ? th->stop : th->text_primary,
                        miss ? "[!] Missing" : (fm ? fm->name : "Frame"),
                        card_w - 12.0f);
        studio_ui_label_numeric(
            s, card.x + card.width - 6.0f, card.y + dur_dy, 0,
            active ? th->text_primary : th->text_secondary, t2, card_w - 12.0f);
      }
    } else {
      studio_ui_rounded_framed(s, card, th->radius_card,
                               active  ? th->play_tint
                               : sel   ? th->focus_tint
                               : hover ? th->hover
                                       : th->surface,
                               active ? th->play
                               : sel  ? th->focus
                                      : th->border);
      if (sel || active)
        studio_ui_left_accent_bar(s, card, active ? th->play : th->focus);
      char t1[24];
      SDL_snprintf(t1, sizeof(t1), "Frame %u", f.frame_index);
      studio_ui_label(s, card.x + 8.0f, card.y + card_h * 0.36f, 1,
                      th->text_primary, t1, card_w - 14.0f);
      studio_ui_label_numeric(
          s, card.x + card.width - 8.0f, card.y + card_h * 0.72f, 0,
          active ? th->text_primary : th->text_secondary, t2, card_w - 14.0f);
    }
  }
}

