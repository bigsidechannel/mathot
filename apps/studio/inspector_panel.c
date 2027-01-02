#include "inspector_scope.h"
#include "panels.h"
#include "rule_authoring.h"
#include "widgets.h"
#include <math.h>

/* Fixed-height rows reserve 18 px before the label, including the gap. */
static void inspector_row_icon(Studio *s, int icon, float x, float y,
                               uint32_t tint) {
  const float size = fminf(studio_metrics_current(s)->icon_sm, 14.0f);
  studio_ui_image(s, s->icons[icon], studio_ui_area(x, y, size, size), tint);
}

static bool insp_fits(float y, float h, float top, float bottom) {
  return y >= top - 0.5f && y + h <= bottom + 0.5f;
}

static const MtSdkStateSchema *inspector_hot_schema(const Studio *s) {
  return studio_hot_module_schema(&s->hot_module, (void *)&s->sdk2d_host);
}

static const char *inspector_scene_short_name(const Studio *s,
                                              const MtEditorScene *scene) {
  if (!scene || scene->count == 0U)
    return "Empty Scene";
  if (s && s->scene_path[0] != '\0') {
    const char *slash = SDL_strrchr(s->scene_path, '/');
    const char *bslash = SDL_strrchr(s->scene_path, '\\');
    const char *base = slash;
    if (bslash && (!base || bslash > base))
      base = bslash;
    base = base ? base + 1 : s->scene_path;
    if (base[0] != '\0')
      return base;
  }
  return "Untitled Scene";
}

static int inspector_visible_rule_rows(const StudioInspectorScopeSummary *sc) {
  if (!sc)
    return 0;
  return SDL_min(sc->rules.count, (int)STUDIO_INSPECTOR_RULE_ROWS_MAX);
}

static int inspector_prefab_rows(const Studio *s, float iw) {
  const float w_save = studio_ui_text_width(s, 1, "Save Prefab") + 10.0f;
  const float w_place = studio_ui_text_width(s, 1, "Place Prefab") + 10.0f;
  const float w_sync = studio_ui_text_width(s, 1, "Sync Prefabs") + 10.0f;
  if (w_save + w_place + w_sync + 8.0f <= iw)
    return 1;
  if (w_save + w_place + 4.0f <= iw && w_sync <= iw)
    return 2;
  return 3;
}

typedef struct {
  float x, y, width;
  float top, bottom;
  bool save, place, sync;
} PrefabControls;

static void inspector_draw_prefab_actions(Studio *s, PrefabControls controls) {
  const float ix = controls.x, ry = controls.y, iw = controls.width;
  const float content_top = controls.top, content_bottom = controls.bottom;
  const bool can_save = controls.save, can_place = controls.place,
             can_sync = controls.sync;
  const int rows = inspector_prefab_rows(s, iw);
  if (rows == 1) {
    if (insp_fits(ry, 24.0f, content_top, content_bottom)) {
      const float w_save = studio_ui_text_width(s, 1, "Save Prefab") + 10.0f;
      const float w_place = studio_ui_text_width(s, 1, "Place Prefab") + 10.0f;
      const float w_sync = studio_ui_text_width(s, 1, "Sync Prefabs") + 10.0f;
      const float avail = iw - 8.0f;
      const float sum = fmaxf(1.0f, w_save + w_place + w_sync);
      const float p1 = floorf(avail * (w_save / sum));
      const float p2 = floorf(avail * (w_place / sum));
      const float p3 = avail - p1 - p2;
      studio_ui_ui_button(s, studio_ui_area(ix, ry, p1, 24.0f), PREFAB_SAVE, 0,
                          -1, "Save Prefab", false, !can_save, BTN_DEFAULT);
      studio_ui_ui_button(s, studio_ui_area(ix + p1 + 4.0f, ry, p2, 24.0f),
                          PREFAB_PLACE, 0, -1, "Place Prefab", false,
                          !can_place, BTN_DEFAULT);
      studio_ui_ui_button(s, studio_ui_area(ix + p1 + p2 + 8.0f, ry, p3, 24.0f),
                          PREFAB_SYNC, 0, -1, "Sync Prefabs", false, !can_sync,
                          BTN_DEFAULT);
    }
    return;
  }
  if (rows == 2) {
    if (insp_fits(ry, 24.0f, content_top, content_bottom)) {
      const float w_save = studio_ui_text_width(s, 1, "Save Prefab") + 10.0f;
      const float w_place = studio_ui_text_width(s, 1, "Place Prefab") + 10.0f;
      const float avail = iw - 4.0f;
      const float p1 = floorf(avail * (w_save / fmaxf(1.0f, w_save + w_place)));
      const float p2 = avail - p1;
      studio_ui_ui_button(s, studio_ui_area(ix, ry, p1, 24.0f), PREFAB_SAVE, 0,
                          -1, "Save Prefab", false, !can_save, BTN_DEFAULT);
      studio_ui_ui_button(s, studio_ui_area(ix + p1 + 4.0f, ry, p2, 24.0f),
                          PREFAB_PLACE, 0, -1, "Place Prefab", false,
                          !can_place, BTN_DEFAULT);
    }
    if (insp_fits(ry + 29.0f, 24.0f, content_top, content_bottom))
      studio_ui_ui_button(s, studio_ui_area(ix, ry + 29.0f, iw, 24.0f),
                          PREFAB_SYNC, 0, -1, "Sync Prefabs", false, !can_sync,
                          BTN_DEFAULT);
    return;
  }
  if (insp_fits(ry, 24.0f, content_top, content_bottom))
    studio_ui_ui_button(s, studio_ui_area(ix, ry, iw, 24.0f), PREFAB_SAVE, 0,
                        -1, "Save Prefab", false, !can_save, BTN_DEFAULT);
  if (insp_fits(ry + 29.0f, 24.0f, content_top, content_bottom))
    studio_ui_ui_button(s, studio_ui_area(ix, ry + 29.0f, iw, 24.0f),
                        PREFAB_PLACE, 0, -1, "Place Prefab", false, !can_place,
                        BTN_DEFAULT);
  if (insp_fits(ry + 58.0f, 24.0f, content_top, content_bottom))
    studio_ui_ui_button(s, studio_ui_area(ix, ry + 58.0f, iw, 24.0f),
                        PREFAB_SYNC, 0, -1, "Sync Prefabs", false, !can_sync,
                        BTN_DEFAULT);
}

static void inspector_format_draw_order_badge(const Studio *s,
                                              const MtEditorScene *scene,
                                              float badge_avail, char *out,
                                              size_t cap) {
  const size_t pos = s->app.selected + 1, total = scene->count;
  if (!out || cap == 0U)
    return;
  SDL_snprintf(out, cap, "Draw Order %zu of %zu", pos, total);
  if (studio_ui_text_width(s, 0, out) <= badge_avail)
    return;
  SDL_snprintf(out, cap, "Draw Order %zu/%zu", pos, total);
  if (studio_ui_text_width(s, 0, out) <= badge_avail)
    return;
  SDL_snprintf(out, cap, "Order %zu/%zu", pos, total);
}

static float inspector_card_height(const Studio *s, int card,
                                   bool is_prefab_inst,
                                   const StudioInspectorScopeSummary *scope) {
  const float hdr = 24.0f;
  if (card == 5) {
    const MtSdkStateSchema *schema = inspector_hot_schema(s);
    if (!schema || schema->field_count == 0)
      return 0.0f;
    if (s->inspector_collapsed[5])
      return hdr;
    return hdr + 6.0f + (float)schema->field_count * 29.0f + 6.0f;
  }
  if (s->inspector_collapsed[card])
    return hdr;
  switch (card) {
  case 0: /* Transform */
    return hdr + 6.0f + 24.0f + 5.0f + 24.0f + 5.0f + 24.0f + 6.0f;
  case 1: /* Sprite */
    return hdr + 6.0f + 46.0f + 6.0f;
  case 2: /* Animation */
    return hdr + 6.0f + 18.0f + 5.0f + 24.0f + 6.0f;
  case 3: { /* Rules (+ Prefab) */
    const int shown_rows = inspector_visible_rule_rows(scope);
    const bool has_overflow = scope && scope->rules.count > shown_rows;
    float h = hdr + 6.0f;
    if (s->app.playing) {
      h += 18.0f; /* Score */
      h += shown_rows > 0 ? (4.0f + (float)shown_rows * 18.0f) : 20.0f;
      if (has_overflow)
        h += 16.0f;
      h += 6.0f;
    } else {
      h += shown_rows > 0 ? ((float)shown_rows * 20.0f) : 20.0f;
      if (has_overflow)
        h += 18.0f;
      h += 6.0f + 24.0f; /* Add Rule */
      if (s->has_project) {
        const float panel_w = s->layout.inspector.width > 0.0f
                                  ? s->layout.inspector.width
                                  : 204.0f;
        const float est_iw = fmaxf(120.0f, panel_w - 42.0f);
        const int pf_rows = inspector_prefab_rows(s, est_iw);
        h += (float)pf_rows * 29.0f;
        if (is_prefab_inst)
          h += 5.0f + 24.0f;
      }
      h += 6.0f;
    }
    return h;
  }
  case 4: { /* Physics */
    const MtEditorScene *sc =
        s->app.playing ? &s->app.preview.runtime : &s->app.scene;
    const StudioCollider *col =
        s->app.selected < sc->count
            ? studio_physics_bank_find_const(&s->physics_bank,
                                             sc->nodes[s->app.selected].id)
            : NULL;
    const bool has_col = col && col->shape != STUDIO_COLLIDER_NONE;
    const bool wrap_shape = s->layout.inspector.width < 236.0f;
    float h = hdr + 6.0f + 24.0f + 6.0f; /* Shape row */
    if (wrap_shape)
      h += 29.0f;
    if (has_col) {
      h += 29.0f; /* Body row */
      h += 29.0f; /* Trigger + Layer + Mask row */
      h += 29.0f; /* Size / Radius row */
      h += 29.0f; /* Offset row */
      if (col->body_type == STUDIO_BODY_DYNAMIC)
        h += 58.0f; /* Gravity + Bounce row + Character controller row */
      h += 29.0f;   /* CCD + Friction row */
    }
    return h;
  }
  default:
    return hdr;
  }
}

static float inspector_total_height(const Studio *s, bool is_prefab_inst,
                                    bool show_multi_banner, bool show_align,
                                    const StudioInspectorScopeSummary *scope) {
  float h = 6.0f + 26.0f + 5.0f + 24.0f + 5.0f + 24.0f + 6.0f;
  if (show_multi_banner)
    h += 24.0f + 6.0f;
  if (show_align)
    h += 56.0f + 6.0f;
  for (int c = 0; c < 6; ++c) {
    const float ch = inspector_card_height(s, c, is_prefab_inst, scope);
    if (ch > 0.0f)
      h += ch + 6.0f;
  }
  return h + 4.0f;
}

typedef struct {
  MtRect cr;
  int card;
  int glyph;
  const char *title;
  const char *badge;
  uint32_t badge_color;
  bool expanded;
} InspectorCardHeaderSpec;

static void inspector_card_header(Studio *s, InspectorCardHeaderSpec spec) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *sm = studio_metrics_current(s);
  const MtRect cr = spec.cr;
  const MtRect hdr = studio_ui_area(cr.x, cr.y, cr.width, 24.0f);
  const bool hov = studio_ui_hot(s, hdr, INSPECTOR_CARD, spec.card);
  if (hov)
    studio_ui_rounded_box_alpha(s, hdr, th->radius_control, th->hover, 1.0f);
  studio_ui_chevron_icon(s, hdr.x + 5.0f, hdr.y + 8.0f, spec.expanded,
                         hov ? th->text_primary : th->text_secondary);
  const float icon_s = fminf(sm->icon_sm, 16.0f);
  studio_ui_image(s, s->icons[spec.glyph],
                  studio_ui_area(roundf(hdr.x + 16.0f),
                                 roundf(hdr.y + (hdr.height - icon_s) * 0.5f),
                                 icon_s, icon_s),
                  hov ? th->text_primary : th->text_secondary);
  const float title_x = hdr.x + 16.0f + icon_s + 4.0f;
  const float right_pad = 6.0f;
  const float avail = fmaxf(0.0f, hdr.width - (title_x - hdr.x) - right_pad);
  const bool has_badge = spec.badge && spec.badge[0];
  const float title_need = studio_ui_text_width(s, 1, spec.title);
  const float title_limit = has_badge ? fminf(title_need, avail) : avail;
  studio_ui_label_ui(s, title_x, hdr.y + 12.0f, 1, th->text_primary, spec.title,
                     title_limit);
  if (has_badge) {
    const float badge_limit = fmaxf(0.0f, avail - title_limit - 4.0f);
    studio_ui_label_right_ui(s, hdr.x + hdr.width - right_pad, hdr.y + 12.0f, 0,
                             spec.badge_color, spec.badge, badge_limit);
  }
}

typedef struct {
  float x;
  float w;
  float lbl_w;
  float cur_y;
  float content_top;
  float content_bottom;
} InspectorHotCardGeom;

static void inspector_draw_hot_state_card(Studio *s, InspectorHotCardGeom geom,
                                          const StudioInspectorScopeSummary *sc,
                                          bool is_prefab_inst) {
  const StudioTheme *th = studio_theme_current();
  const MtSdkStateSchema *schema = inspector_hot_schema(s);
  if (!schema || schema->field_count == 0)
    return;
  const float x = geom.x;
  const float w = geom.w;
  const float lbl_w = geom.lbl_w;
  const float cur_y = geom.cur_y;
  const float content_top = geom.content_top;
  const float content_bottom = geom.content_bottom;
  const bool open = !s->inspector_collapsed[5];
  const float ch = inspector_card_height(s, 5, is_prefab_inst, sc);
  const MtRect cr = studio_ui_area(x, cur_y, w, ch);
  if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
    studio_ui_box(s,
                  studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
                  th->separator);
  char badge[24];
  SDL_snprintf(badge, sizeof(badge), "%zu", schema->field_count);
  if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
    inspector_card_header(s, (InspectorCardHeaderSpec){.cr = cr,
                                                       .card = 5,
                                                       .glyph = 19,
                                                       .title = "Game State",
                                                       .badge = badge,
                                                       .badge_color = th->focus,
                                                       .expanded = open});
  if (!open)
    return;
  const float ix = x + 8.0f;
  const float iw = w - 16.0f;
  const float val_x = ix + lbl_w + 6.0f;
  const float val_w = fmaxf(80.0f, iw - lbl_w - 6.0f);
  for (size_t fi = 0; fi < schema->field_count; ++fi) {
    const float fy = cur_y + 30.0f + (float)fi * 29.0f;
    if (!insp_fits(fy, 24.0f, content_top, content_bottom))
      continue;
    const MtSdkFieldDesc *f = &schema->fields[fi];
    studio_ui_label_ui(s, ix, fy + 12.0f, 0, th->text_secondary, f->name,
                       lbl_w);
    const MtRect b = studio_ui_area(val_x, fy, val_w, 24.0f);
    const bool hover = studio_ui_hot(s, b, HOT_FIELD, (int)fi);
    const bool active_edit =
        s->editing && s->edit_field == STUDIO_HOT_FIELD_BASE + (int)fi;
    const uint32_t accent = f->type == MT_SDK_FIELD_F32    ? th->axis_rotation
                            : f->type == MT_SDK_FIELD_BOOL ? th->play
                            : f->type == MT_SDK_FIELD_U32  ? th->axis_y
                                                           : th->axis_x;
    if (active_edit) {
      studio_ui_focus_framed(s, b, th->radius_control, th->background);
      s->focus_rect = b;
      s->focus_visible = true;
    } else {
      studio_ui_rounded_framed(s, b, th->radius_control,
                               hover ? th->hover : th->background, th->border);
    }
    studio_ui_left_accent_bar(s, b, accent);
    const char *tag = f->type == MT_SDK_FIELD_I32    ? "i32"
                      : f->type == MT_SDK_FIELD_U32  ? "u32"
                      : f->type == MT_SDK_FIELD_F32  ? "f32"
                      : f->type == MT_SDK_FIELD_BOOL ? "bool"
                                                     : "?";
    studio_ui_label_ui(s, b.x + 7.0f, fy + 12.0f, 1, accent, tag, 30.0f);
    char value[64];
    if (active_edit) {
      SDL_strlcpy(value, s->input, sizeof(value));
    } else {
      MtSdkFieldValue fv = {0};
      if (studio_hot_schema_read(schema, fi, &fv)) {
        switch (fv.type) {
        case MT_SDK_FIELD_I32:
          SDL_snprintf(value, sizeof(value), "%d", (int)fv.as.i32);
          break;
        case MT_SDK_FIELD_U32:
          SDL_snprintf(value, sizeof(value), "%u", (unsigned)fv.as.u32);
          break;
        case MT_SDK_FIELD_F32:
          SDL_snprintf(value, sizeof(value), "%.7g", (double)fv.as.f32);
          break;
        case MT_SDK_FIELD_BOOL:
          SDL_strlcpy(value, fv.as.b ? "true" : "false", sizeof(value));
          break;
        default:
          SDL_strlcpy(value, "?", sizeof(value));
          break;
        }
      } else {
        SDL_strlcpy(value, "?", sizeof(value));
      }
    }
    studio_ui_label_numeric(s, b.x + b.width - 6.0f, fy + 12.0f, 0,
                            th->text_primary, value,
                            fmaxf(20.0f, b.width - 38.0f));
  }
}

static void inspector_draw_project_scope(Studio *s, const MtEditorScene *scene,
                                         const StudioInspectorScopeSummary *sc,
                                         MtRect r, float content_top,
                                         float content_bottom) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *sm = studio_metrics_current(s);
  const float hdr_h = sm->section_header_h;
  const float hdr_mid = r.y + floorf(hdr_h * 0.5f);
  const float hdr_icon_y = r.y + floorf((hdr_h - sm->icon_md) * 0.5f);
  const float body_h = fmaxf(1.0f, content_bottom - content_top);
  const float pad_x = 10.0f;
  const float x = r.x + pad_x;

  const bool show_prefab_actions = !s->app.playing && s->has_project;
  const bool can_place_prefab =
      show_prefab_actions && s->edit->last_prefab_path[0] != '\0';
  const bool can_sync_prefab = show_prefab_actions && s->prefab_ref_count > 0;
  const float est_iw = fmaxf(120.0f, r.width - pad_x * 2.0f - 22.0f);
  const int pf_rows =
      show_prefab_actions ? inspector_prefab_rows(s, est_iw) : 0;
  const float hot_h = inspector_card_height(s, 5, false, sc);

  const float overview_h = 24.0f + 6.0f + 5.0f * 20.0f + 6.0f;
  float rules_h =
      24.0f + 6.0f + 2.0f * 20.0f + 4.0f + 24.0f + 5.0f + 24.0f + 6.0f;
  if (pf_rows > 0)
    rules_h += (float)pf_rows * 29.0f;

  float total_h = 6.0f + 24.0f + 6.0f + overview_h + 6.0f + rules_h + 6.0f;
  if (hot_h > 0.0f)
    total_h += hot_h + 6.0f;
  total_h += 4.0f;

  s->inspector_max_scroll = fmaxf(0.0f, total_h - body_h);
  s->inspector_scroll =
      SDL_clamp(s->inspector_scroll, 0.0f, s->inspector_max_scroll);
  const bool scrollable = s->inspector_max_scroll > 0.5f;

  studio_ui_icon_md(s, 15, x, hdr_icon_y, th->text_secondary);
  const float title_x = x + sm->icon_md + 6.0f;
  const float right_edge = r.x + r.width - (scrollable ? 54.0f : 10.0f);
  const float title_w = studio_ui_text_width(s, 1, "Inspector");
  studio_ui_label_ui(s, title_x, hdr_mid, 1, th->text_primary, "Inspector",
                     fmaxf(44.0f, right_edge - title_x));
  const float badge_avail = right_edge - (title_x + title_w + 8.0f);
  const char *hdr_scope =
      badge_avail >= studio_ui_text_width(s, 0, "Project / Scene")
          ? "Project / Scene"
          : (badge_avail >= studio_ui_text_width(s, 0, "Scene") ? "Scene"
                                                                : NULL);
  if (hdr_scope)
    studio_ui_label_right_ui(s, right_edge, hdr_mid, 0, th->focus, hdr_scope,
                             badge_avail);
  if (scrollable) {
    const float sc_y = r.y + floorf((hdr_h - 20.0f) * 0.5f);
    studio_ui_ui_button(
        s, studio_ui_area(r.x + r.width - 50.0f, sc_y, 20.0f, 20.0f),
        INSPECTOR_SCROLL, -1, ARROW_UP, NULL, false,
        s->inspector_scroll <= 0.5f, BTN_DEFAULT);
    studio_ui_ui_button(
        s, studio_ui_area(r.x + r.width - 26.0f, sc_y, 20.0f, 20.0f),
        INSPECTOR_SCROLL, 1, ARROW_DOWN, NULL, false,
        s->inspector_scroll >= s->inspector_max_scroll - 0.5f, BTN_DEFAULT);
  }

  const float w = r.width - pad_x * 2.0f - (scrollable ? 6.0f : 0.0f);
  const float lbl_w = w >= 220.0f ? 62.0f : 54.0f;
  float cur_y = content_top + 6.0f - s->inspector_scroll;

  /* Explicit Project / Scene Scope banner */
  if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
    const MtRect br = studio_ui_area(x, cur_y, w, 24.0f);
    studio_ui_rounded_framed(s, br, th->radius_control, th->focus_tint,
                             th->focus);
    studio_ui_left_accent_bar(s, br, th->focus);
    const char *banner =
        w >= studio_ui_text_width(s, 1, "Project / Scene Scope") + 16.0f
            ? "Project / Scene Scope"
            : "Project / Scene";
    studio_ui_label_ui(s, br.x + 8.0f, br.y + 12.0f, 1, th->text_primary,
                       banner, fmaxf(24.0f, br.width - 14.0f));
  }
  cur_y += 30.0f;

  /* Card A: Project & Scene overview */
  {
    const MtRect cr = studio_ui_area(x, cur_y, w, overview_h);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
      inspector_row_icon(s, 6, cr.x + 6.0f, cur_y + 5.0f, th->text_secondary);
      studio_ui_label_ui(s, cr.x + 24.0f, cur_y + 12.0f, 1, th->text_primary,
                         "Scene", fmaxf(40.0f, cr.width - 80.0f));
      studio_ui_label_right_ui(
          s, cr.x + cr.width - 6.0f, cur_y + 12.0f, 0,
          sc->scene_node_count == 0U ? th->text_muted : th->text_secondary,
          sc->scene_node_count == 0U ? "Empty" : "Active", 52.0f);
    }
    const float ix = x + 8.0f;
    const float iw = w - 16.0f;
    const float val_lim = fmaxf(32.0f, iw - lbl_w - 6.0f);
    const char *proj_name = (s->has_project && s->project.name[0] != '\0')
                                ? s->project.name
                                : "Workspace";
    const char *scene_name = inspector_scene_short_name(s, scene);
    char obj_s[32], asset_s[24], var_s[24];
    if (sc->scene_node_count == 0U)
      SDL_strlcpy(obj_s, "0 (Empty)", sizeof(obj_s));
    else
      SDL_snprintf(obj_s, sizeof(obj_s), "%zu", sc->scene_node_count);
    SDL_snprintf(asset_s, sizeof(asset_s), "%d", sc->asset_count);
    SDL_snprintf(var_s, sizeof(var_s), "%zu", sc->var_count);

    static const char *const kRowNames[5] = {"Project", "Scene", "Objects",
                                             "Assets", "Vars"};
    const char *row_vals[5] = {proj_name, scene_name, obj_s, asset_s, var_s};
    for (int row = 0; row < 5; ++row) {
      const float ry = cur_y + 30.0f + (float)row * 20.0f;
      if (!insp_fits(ry, 18.0f, content_top, content_bottom))
        continue;
      studio_ui_label_ui(s, ix, ry + 9.0f, 0, th->text_secondary,
                         kRowNames[row], lbl_w);
      if (row >= 2 && sc->scene_node_count > 0U)
        studio_ui_label_numeric(s, ix + iw, ry + 9.0f, 0, th->text_primary,
                                row_vals[row], val_lim);
      else
        studio_ui_label_right(s, ix + iw, ry + 9.0f, 0,
                              (row == 2 && sc->scene_node_count == 0U)
                                  ? th->text_muted
                                  : th->text_primary,
                              row_vals[row], val_lim);
    }
    cur_y += overview_h + 6.0f;
  }

  /* Card B: Scene Rules & Safe Scope Actions */
  {
    const MtRect cr = studio_ui_area(x, cur_y, w, rules_h);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
      char rbadge[24];
      SDL_snprintf(rbadge, sizeof(rbadge), "%d", sc->rules.total_project_rules);
      inspector_row_icon(s, 19, cr.x + 6.0f, cur_y + 5.0f, th->text_secondary);
      studio_ui_label_ui(s, cr.x + 24.0f, cur_y + 12.0f, 1, th->text_primary,
                         "Scene Rules", fmaxf(56.0f, cr.width - 54.0f));
      studio_ui_label_right_ui(
          s, cr.x + cr.width - 6.0f, cur_y + 12.0f, 0,
          sc->rules.total_project_rules > 0 ? th->focus : th->text_muted,
          rbadge, 36.0f);
    }
    const float ix = x + 8.0f;
    const float iw = w - 16.0f;
    const float val_lim = fmaxf(32.0f, iw - lbl_w - 6.0f);
    float ry = cur_y + 30.0f;
    if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
      char tot_s[24];
      SDL_snprintf(tot_s, sizeof(tot_s), "%d", sc->rules.total_project_rules);
      studio_ui_label_ui(s, ix, ry + 9.0f, 0, th->text_secondary, "Project",
                         lbl_w);
      studio_ui_label_numeric(s, ix + iw, ry + 9.0f, 0, th->text_primary, tot_s,
                              val_lim);
    }
    ry += 20.0f;
    if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
      char sw_s[24];
      SDL_snprintf(sw_s, sizeof(sw_s), "%d", sc->rules.scene_wide_count);
      studio_ui_label_ui(s, ix, ry + 9.0f, 0, th->text_secondary, "Scene",
                         lbl_w);
      studio_ui_label_numeric(s, ix + iw, ry + 9.0f, 0, th->text_primary, sw_s,
                              val_lim);
    }
    ry += 24.0f;
    if (insp_fits(ry, 24.0f, content_top, content_bottom)) {
      studio_ui_ui_button(s, studio_ui_area(ix, ry, iw, 24.0f), COMMAND,
                          MT_ECMD_ADD_NODE, 0, "Add Object", false,
                          s->app.playing, BTN_DEFAULT);
    }
    ry += 29.0f;
    if (insp_fits(ry, 24.0f, content_top, content_bottom)) {
      const float half_w = floorf((iw - 4.0f) * 0.5f);
      const float right_w = iw - 4.0f - half_w;
      studio_ui_ui_button(s, studio_ui_area(ix, ry, half_w, 24.0f),
                          INSPECTOR_OPEN_RULES, 0, -1, "Rules",
                          !s->hide_bottom && !s->show_log && s->filter == 6,
                          false, BTN_DEFAULT);
      studio_ui_ui_button(
          s, studio_ui_area(ix + half_w + 4.0f, ry, right_w, 24.0f),
          SYS_OPEN_PANEL, 0, -1, "Systems",
          !s->hide_bottom && !s->show_log && s->filter == 5 &&
              s->fx_subtab == 3,
          false, BTN_DEFAULT);
    }
    if (show_prefab_actions) {
      ry += 29.0f;
      inspector_draw_prefab_actions(s,
                                    (PrefabControls){.x = ix,
                                                     .y = ry,
                                                     .width = iw,
                                                     .top = content_top,
                                                     .bottom = content_bottom,
                                                     .save = false,
                                                     .place = can_place_prefab,
                                                     .sync = can_sync_prefab});
    }
    cur_y += rules_h + 6.0f;
  }

  /* Optional C23 Game State card (project-scoped runtime state). */
  if (hot_h > 0.0f) {
    inspector_draw_hot_state_card(
        s,
        (InspectorHotCardGeom){.x = x,
                               .w = w,
                               .lbl_w = lbl_w,
                               .cur_y = cur_y,
                               .content_top = content_top,
                               .content_bottom = content_bottom},
        sc, false);
  }

  if (scrollable) {
    const float track_h = fmaxf(20.0f, body_h - 8.0f);
    const float thumb_h = fmaxf(22.0f, track_h * (body_h / total_h));
    const float ratio = s->inspector_max_scroll > 0.0f
                            ? (s->inspector_scroll / s->inspector_max_scroll)
                            : 0.0f;
    const float thumb_y = content_top + 4.0f + (track_h - thumb_h) * ratio;
    studio_ui_box(
        s,
        studio_ui_area(r.x + r.width - 5.0f, content_top + 4.0f, 3.0f, track_h),
        th->background);
    studio_ui_box(s,
                  studio_ui_area(r.x + r.width - 5.0f, thumb_y, 3.0f, thumb_h),
                  th->border);
  }
}

void panel_inspector(Studio *s, MtEditorScene *scene) {
  const StudioTheme *th = studio_theme_current();
  const StudioMetrics *sm = studio_metrics_current(s);
  const MtRect r = s->layout.inspector;
  const float bx = s->swap_sides ? r.x : r.x + 1.0f;
  const float bw_bar = r.width - 1.0f;
  const float hdr_h = sm->section_header_h;
  const float hdr_mid = r.y + floorf(hdr_h * 0.5f);
  const float hdr_icon_y = r.y + floorf((hdr_h - sm->icon_md) * 0.5f);
  const float content_top = r.y + hdr_h;
  const float content_bottom = r.y + r.height;
  const float body_h = fmaxf(1.0f, content_bottom - content_top);

  studio_ui_box(s, r, th->panel);
  studio_ui_box(s, studio_ui_area(bx, r.y, bw_bar, hdr_h), th->panel);
  studio_ui_box(s, studio_ui_area(r.x, r.y, r.width, 1.0f), th->separator);
  studio_ui_box(s, studio_ui_area(r.x, content_top, r.width, 1.0f),
                th->separator);
  studio_ui_box(s,
                studio_ui_area(s->swap_sides ? r.x + r.width - 1.0f : r.x, r.y,
                               1.0f, r.height),
                th->separator);

  StudioInspectorScopeSummary scope = {0};
  (void)studio_inspector_resolve_scope(s, scene, &scope);
  s->edit->inspector_scope_mode = (int)scope.mode;
  s->edit->inspector_selected_count = scope.selected_count;
  s->edit->inspector_bound_rule_count = scope.rules.bound_rule_count;
  s->edit->inspector_rendered_rule_rows = 0;
  s->edit->inspector_project_scope_drawn = false;
  s->edit->inspector_object_cards_drawn = false;
  s->edit->inspector_zorder_badge[0] = '\0';

  const float pad_x = 10.0f;
  const float x = r.x + pad_x;

  if (scope.mode == STUDIO_INSPECTOR_SCOPE_PROJECT_SCENE ||
      s->app.selected >= scene->count) {
    s->edit->inspector_project_scope_drawn = true;
    inspector_draw_project_scope(s, scene, &scope, r, content_top,
                                 content_bottom);
    return;
  }

  s->edit->inspector_object_cards_drawn = true;
  const MtEditorNode *n = &scene->nodes[s->app.selected];
  const MtTransform2 t = n->transform;
  Media *m = studio_find(s, n->asset);
  bool is_prefab_inst = false;
  for (int k = 0; k < s->prefab_ref_count; ++k) {
    if (s->prefab_refs[k].node_id == n->id) {
      is_prefab_inst = true;
      break;
    }
  }

  const bool show_multi_banner = scope.mode == STUDIO_INSPECTOR_SCOPE_MULTI;
  const int align_count = studio_selected_movable_count(s);
  const bool show_align = !s->app.playing && align_count >= 2;
  const float total_h = inspector_total_height(
      s, is_prefab_inst, show_multi_banner, show_align, &scope);
  s->inspector_max_scroll = fmaxf(0.0f, total_h - body_h);
  if (s->editing && s->edit_field >= STUDIO_HOT_FIELD_BASE) {
    const float row =
        total_h - inspector_card_height(s, 5, is_prefab_inst, &scope) - 10.0f +
        30.0f + (float)(s->edit_field - STUDIO_HOT_FIELD_BASE) * 29.0f;
    if (row < s->inspector_scroll)
      s->inspector_scroll = row;
    else if (row + 24.0f > s->inspector_scroll + body_h)
      s->inspector_scroll = row + 24.0f - body_h;
  }
  s->inspector_scroll =
      SDL_clamp(s->inspector_scroll, 0.0f, s->inspector_max_scroll);
  const bool scrollable = s->inspector_max_scroll > 0.5f;

  studio_ui_icon_md(s, 15, x, hdr_icon_y, th->text_secondary);
  studio_ui_label_ui(s, x + sm->icon_md + 6.0f, hdr_mid, 1, th->text_primary,
                     "Inspector",
                     fmaxf(44.0f, r.width - (scrollable ? 88.0f : 42.0f)));
  if (scrollable) {
    const float sc_y = r.y + floorf((hdr_h - 20.0f) * 0.5f);
    studio_ui_ui_button(
        s, studio_ui_area(r.x + r.width - 50.0f, sc_y, 20.0f, 20.0f),
        INSPECTOR_SCROLL, -1, ARROW_UP, NULL, false,
        s->inspector_scroll <= 0.5f, BTN_DEFAULT);
    studio_ui_ui_button(
        s, studio_ui_area(r.x + r.width - 26.0f, sc_y, 20.0f, 20.0f),
        INSPECTOR_SCROLL, 1, ARROW_DOWN, NULL, false,
        s->inspector_scroll >= s->inspector_max_scroll - 0.5f, BTN_DEFAULT);
  }

  const float w = r.width - pad_x * 2.0f - (scrollable ? 6.0f : 0.0f);
  const float lbl_w = w >= 220.0f ? 62.0f : 56.0f;
  float cur_y = content_top + 6.0f - s->inspector_scroll;

  /* Nesne adı + Copy (ikon) + Delete satırı */
  if (insp_fits(cur_y, 26.0f, content_top, content_bottom)) {
    const MtRect field =
        studio_ui_area(x, cur_y, fmaxf(48.0f, w - 60.0f), 26.0f);
    const bool hover = studio_ui_hot(s, field, RENAME, 0);
    const bool renaming = s->editing && s->edit_field < 0;
    if (renaming) {
      studio_ui_focus_framed(s, field, th->radius_control, th->background);
      s->focus_rect = field;
      s->focus_visible = true;
    } else
      studio_ui_rounded_framed(s, field, th->radius_control,
                               hover ? th->hover : th->background, th->border);
    inspector_row_icon(s, 22, x + 6.0f, cur_y + 6.0f, th->focus);
    studio_ui_label(s, x + 24.0f, cur_y + 13.0f, 1, th->text_primary,
                    renaming ? s->input : n->name,
                    fmaxf(16.0f, field.width - 28.0f));
    const MtRect copy_r = studio_ui_area(x + w - 56.0f, cur_y, 26.0f, 26.0f);
    studio_ui_button(s, copy_r, DUPLICATE_NODE, 0, -1, NULL, false);
    studio_ui_copy_icon(s, copy_r.x + 6.0f, copy_r.y + 6.0f, th->text_primary);
    studio_ui_button(s, studio_ui_area(x + w - 26.0f, cur_y, 26.0f, 26.0f),
                     COMMAND, MT_ECMD_DELETE_NODE, 16, NULL, false);
  }
  cur_y += 31.0f;

  /* Parent satırı */
  if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
    const int pindex = panel_find_node_index(scene, n->parent_id);
    const char *pname = s->picking_parent ? "Pick in Outliner..."
                        : pindex >= 0     ? scene->nodes[pindex].name
                                          : "Root";
    studio_ui_label_ui(s, x, cur_y + 12.0f, 0, th->text_secondary, "Parent",
                       lbl_w);
    const bool has_parent = n->parent_id != 0;
    const float pw = fmaxf(40.0f, w - lbl_w - (has_parent ? 32.0f : 4.0f));
    const MtRect pbox = studio_ui_area(x + lbl_w + 4.0f, cur_y, pw, 24.0f);
    const bool hover = studio_ui_hot(s, pbox, PARENT_PICK, 0);
    if (s->picking_parent)
      studio_ui_focus_framed(s, pbox, th->radius_control, th->focus_tint);
    else
      studio_ui_rounded_framed(s, pbox, th->radius_control,
                               hover ? th->hover : th->background, th->border);
    studio_ui_label(s, pbox.x + 8.0f, cur_y + 12.0f, s->picking_parent ? 1 : 0,
                    s->picking_parent ? th->text_primary
                    : has_parent      ? th->text_primary
                                      : th->text_muted,
                    pname, fmaxf(16.0f, pw - 12.0f));
    if (has_parent)
      studio_ui_button(s, studio_ui_area(x + w - 24.0f, cur_y, 24.0f, 24.0f),
                       PARENT_CLEAR, 0, -1, "×", false);
  }
  cur_y += 29.0f;

  /* Draw Order (Z-Order) controls row */
  if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
    const char *order_lbl =
        w >= 256.0f && studio_ui_text_width(s, 0, "Draw Order") <= 72.0f
            ? "Draw Order"
            : "Order";
    const bool compact_z = w < 210.0f;
    const float z_lbl_w =
        order_lbl[0] == 'D' ? 72.0f : (compact_z ? 39.0f : lbl_w);
    const float z_gap = compact_z ? 2.0f : 4.0f;
    const float z_x = x + z_lbl_w + (compact_z ? 2.0f : 4.0f);
    const float z_bw = fmaxf(120.0f, x + w - z_x);
    const float z_avail = z_bw - z_gap * 3.0f;
    const float w0 = floorf(z_avail * 0.31f);
    const float w1 = floorf(z_avail * 0.18f);
    const float w2 = floorf(z_avail * 0.18f);
    const float w3 = z_avail - w0 - w1 - w2;
    const bool can_back = studio_can_reorder_selected(s, STUDIO_ZORDER_BACK);
    const bool can_bwd = studio_can_reorder_selected(s, STUDIO_ZORDER_BACKWARD);
    const bool can_fwd = studio_can_reorder_selected(s, STUDIO_ZORDER_FORWARD);
    const bool can_front = studio_can_reorder_selected(s, STUDIO_ZORDER_FRONT);
    studio_ui_label_ui(s, x, cur_y + 12.0f, 0, th->text_secondary, order_lbl,
                       z_lbl_w);
    float bx = z_x;
    studio_ui_ui_button(s, studio_ui_area(bx, cur_y, w0, 24.0f), ZORDER_NODE,
                        STUDIO_ZORDER_BACK, -1, "Back", false, !can_back,
                        BTN_DEFAULT);
    bx += w0 + z_gap;
    studio_ui_ui_button(s, studio_ui_area(bx, cur_y, w1, 24.0f), ZORDER_NODE,
                        STUDIO_ZORDER_BACKWARD, ARROW_UP, NULL, false, !can_bwd,
                        BTN_DEFAULT);
    bx += w1 + z_gap;
    studio_ui_ui_button(s, studio_ui_area(bx, cur_y, w2, 24.0f), ZORDER_NODE,
                        STUDIO_ZORDER_FORWARD, ARROW_DOWN, NULL, false,
                        !can_fwd, BTN_DEFAULT);
    bx += w2 + z_gap;
    studio_ui_ui_button(s, studio_ui_area(bx, cur_y, w3, 24.0f), ZORDER_NODE,
                        STUDIO_ZORDER_FRONT, -1, "Front", false, !can_front,
                        BTN_DEFAULT);
  }
  cur_y += 30.0f;

  /* Multi-selection scope banner (always visible when >= 2 objects selected) */
  if (show_multi_banner) {
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
      const MtRect mr = studio_ui_area(x, cur_y, w, 24.0f);
      studio_ui_rounded_framed(s, mr, th->radius_control, th->focus_tint,
                               th->focus);
      studio_ui_left_accent_bar(s, mr, th->focus);
      char mtxt[64];
      SDL_snprintf(mtxt, sizeof(mtxt), "%d selected · Primary",
                   scope.selected_count);
      if (studio_ui_text_width(s, 1, mtxt) > fmaxf(24.0f, mr.width - 14.0f))
        SDL_snprintf(mtxt, sizeof(mtxt), "%d selected", scope.selected_count);
      studio_ui_label_ui(s, mr.x + 8.0f, mr.y + 12.0f, 1, th->text_primary,
                         mtxt, fmaxf(24.0f, mr.width - 14.0f));
    }
    cur_y += 30.0f;
  }

  /* Çoklu seçimde görünür 6 hizalama eylemi (Left/Center/Right,
   * Top/Middle/Bottom) */
  if (show_align) {
    const float ah = 56.0f;
    const MtRect acr = studio_ui_area(x, cur_y, w, ah);
    if (insp_fits(acr.y + acr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(acr.x, acr.y + acr.height - 1.0f, acr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
      const MtRect hdr = studio_ui_area(acr.x, acr.y, acr.width, 24.0f);

      studio_ui_label_ui(s, hdr.x + 8.0f, hdr.y + 12.0f, 1, th->text_primary,
                         "Align", 48.0f);
      char sel_badge[32];
      SDL_snprintf(sel_badge, sizeof(sel_badge), "%d selected", align_count);
      studio_ui_label_right_ui(s, hdr.x + hdr.width - 6.0f, hdr.y + 12.0f, 0,
                               th->focus, sel_badge,
                               fmaxf(44.0f, hdr.width - 68.0f));
    }
    if (insp_fits(cur_y + 26, 24, content_top, content_bottom)) {
      const int ops[] = {0, 4, 2, 1, 5, 3};
      const float cell = floorf((w - 8) / 6);
      studio_ui_box(s, studio_ui_area(x + cell * 3 + 3, cur_y + 30, 1, 16),
                    th->border);
      for (int k = 0; k < 6; ++k)
        studio_ui_ghost_button(
            s,
            studio_ui_area(x + cell * (float)k + (k >= 3 ? 8.0f : 0.0f),
                           cur_y + 26.0f, cell, 24.0f),
            ALIGN_NODES, ops[k], -1, NULL, false);
    }
    cur_y += ah + 6.0f;
  }

  /* Kart 0: Transform */
  {
    const bool open = !s->inspector_collapsed[0];
    const float ch = inspector_card_height(s, 0, is_prefab_inst, &scope);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    const float icon_s = fminf(sm->icon_sm, 16.0f);
    const float title_need = studio_ui_text_width(s, 1, "Transform");
    const float badge_avail = fmaxf(0.0f, cr.width - (16.0f + icon_s + 4.0f) -
                                              6.0f - title_need - 4.0f);
    char z_badge[48];
    inspector_format_draw_order_badge(s, scene, badge_avail, z_badge,
                                      sizeof(z_badge));
    SDL_strlcpy(s->edit->inspector_zorder_badge, z_badge,
                sizeof(s->edit->inspector_zorder_badge));
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(
          s, (InspectorCardHeaderSpec){.cr = cr,
                                       .card = 0,
                                       .glyph = 12,
                                       .title = "Transform",
                                       .badge = z_badge,
                                       .badge_color = th->text_secondary,
                                       .expanded = open});
    if (open) {
      static const char *const kNames[3] = {"Position", "Scale", "Rotation"};
      const float vals[5] = {t.translation.x, t.translation.y, t.scale.x,
                             t.scale.y, t.radians * 57.29578f};
      const float ix = x + 8.0f;
      const float iw = w - 16.0f;
      const float val_x = ix + lbl_w + 6.0f;
      const float val_w = fmaxf(80.0f, iw - lbl_w - 6.0f);
      const float half_w = floorf((val_w - 4.0f) * 0.5f);
      for (int row = 0; row < 3; ++row) {
        const float fy = cur_y + 30.0f + (float)row * 29.0f;
        if (!insp_fits(fy, 24.0f, content_top, content_bottom))
          continue;
        studio_ui_label_ui(s, ix, fy + 12.0f, 0, th->text_secondary,
                           kNames[row], lbl_w);
        const int cols = row == 2 ? 1 : 2;
        for (int c = 0; c < cols; ++c) {
          const int fi = row * 2 + c;
          const float fx = c == 0 ? val_x : val_x + half_w + 4.0f;
          const float fw = row == 2 ? val_w
                           : c == 0 ? half_w
                                    : (val_w - half_w - 4.0f);
          const MtRect b = studio_ui_area(fx, fy, fw, 24.0f);
          const bool hover = studio_ui_hot(s, b, PROPERTY, fi);
          const bool active_edit = s->editing && s->edit_field == fi;
          const bool focused = active_edit || s->field == fi;
          const uint32_t axis = fi == 4  ? th->axis_rotation
                                : fi % 2 ? th->axis_y
                                         : th->axis_x;
          if (focused)
            studio_ui_focus_framed(s, b, th->radius_control, th->background);
          else
            studio_ui_rounded_framed(s, b, th->radius_control,
                                     hover ? th->hover : th->background,
                                     th->border);
          studio_ui_left_accent_bar(s, b, axis);
          studio_ui_label_ui(s, fx + 7.0f, fy + 12.0f, 1, axis,
                             fi == 4 ? "°" : (fi % 2 ? "Y" : "X"), 14.0f);
          char value[40];
          if (active_edit) {
            s->focus_rect = b;
            s->focus_visible = true;
            SDL_strlcpy(value, s->input, sizeof(value));
          } else
            SDL_snprintf(value, sizeof(value), "%.2f", (double)vals[fi]);
          studio_ui_label_numeric(s, b.x + b.width - 6.0f, fy + 12.0f, 0,
                                  th->text_primary, value,
                                  fmaxf(20.0f, b.width - 22.0f));
        }
      }
    }
    cur_y += ch + 6.0f;
  }

  /* Kart 1: Sprite */
  {
    const bool open = !s->inspector_collapsed[1];
    const bool missing_asset = !m || m->broken;
    if (missing_asset)
      s->non_color_error_drawn = true;
    const float ch = inspector_card_height(s, 1, is_prefab_inst, &scope);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          missing_asset ? th->stop : th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(
          s, (InspectorCardHeaderSpec){
                 .cr = cr,
                 .card = 1,
                 .glyph = 13,
                 .title = "Sprite",
                 .badge = missing_asset ? "[!]" : NULL,
                 .badge_color = missing_asset ? th->stop : th->text_secondary,
                 .expanded = open});
    if (open) {
      const float by = cur_y + 30.0f;
      if (insp_fits(by, 46.0f, content_top, content_bottom)) {
        const float ix = x + 8.0f;
        const float iw = w - 16.0f;
        studio_ui_rounded_framed(s, studio_ui_area(ix, by, 46.0f, 46.0f),
                                 th->radius_control, th->background,
                                 missing_asset ? th->stop : th->border);
        panel_thumbnail(s, m,
                        studio_ui_area(ix + 4.0f, by + 4.0f, 38.0f, 38.0f));
        const float info_x = ix + 54.0f;
        const float info_w = fmaxf(40.0f, iw - 54.0f);
        char asset_lbl[MT_SCENE_ASSET_PATH_MAX + 8];
        SDL_snprintf(asset_lbl, sizeof(asset_lbl), "%s%s",
                     missing_asset ? "[!] " : "", n->asset);
        studio_ui_label(s, info_x, by + 10.0f, 0,
                        missing_asset ? th->stop : th->text_primary, asset_lbl,
                        info_w);
        if (missing_asset && !s->app.playing) {
          studio_ui_button(
              s,
              studio_ui_area(info_x, by + 22.0f, fminf(68.0f, info_w), 24.0f),
              REBIND_ASSET, 0, -1, "Rebind", false);
        } else {
          const char *hint =
              info_w >= studio_ui_text_width(s, 0, "Drop PNG to assign")
                  ? "Drop PNG to assign"
                  : "Drop PNG here";
          studio_ui_label(s, info_x, by + 32.0f, 0, th->text_muted, hint,
                          info_w);
        }
      }
    }
    cur_y += ch + 6.0f;
  }

  /* Kart 2: Animation */
  {
    const bool open = !s->inspector_collapsed[2];
    const StudioAnimClip *clip =
        studio_anim_bank_find_const(&s->anim_bank, n->id);
    const size_t fcount = clip ? clip->count : s->timeline.count;
    const MtAnimMode amode = clip ? clip->mode : s->timeline.mode;
    char badge[24];
    if (fcount > 0)
      SDL_snprintf(badge, sizeof(badge), "%zu %s", fcount,
                   fcount == 1 ? "frame" : "frames");
    else
      SDL_strlcpy(badge, "None", sizeof(badge));
    const float ch = inspector_card_height(s, 2, is_prefab_inst, &scope);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(
          s, (InspectorCardHeaderSpec){
                 .cr = cr,
                 .card = 2,
                 .glyph = 4,
                 .title = "Animation",
                 .badge = badge,
                 .badge_color = fcount > 0 ? th->focus : th->text_muted,
                 .expanded = open});
    if (open) {
      const float ix = x + 8.0f;
      const float iw = w - 16.0f;
      const float r1 = cur_y + 30.0f;
      if (insp_fits(r1, 18.0f, content_top, content_bottom)) {
        const float clip_lbl_w = 28.0f;
        studio_ui_label_ui(s, ix, r1 + 9.0f, 0, th->text_secondary, "Clip",
                           clip_lbl_w);
        char desc[64];
        if (clip && clip->count > 0)
          SDL_snprintf(desc, sizeof(desc), "%zu %s · %s", clip->count,
                       clip->count == 1 ? "frame" : "frames",
                       amode == MT_ANIM_LOOP ? "Loop" : "Once");
        else if (s->timeline.count > 0)
          SDL_snprintf(desc, sizeof(desc), "Timeline · %zu %s",
                       s->timeline.count,
                       s->timeline.count == 1 ? "frame" : "frames");
        else
          SDL_strlcpy(desc, "No clip bound", sizeof(desc));
        studio_ui_label_right_ui(s, ix + iw, r1 + 9.0f, 0,
                                 fcount > 0 ? th->text_primary : th->text_muted,
                                 desc, fmaxf(40.0f, iw - clip_lbl_w - 2.0f));
      }
      const float r2 = r1 + 23.0f;
      if (insp_fits(r2, 24.0f, content_top, content_bottom)) {
        const float b1 = floorf((iw - 8.0f) * 0.33f);
        const float b2 = floorf((iw - 8.0f) * 0.38f);
        const float b3 = iw - 8.0f - b1 - b2;
        const bool can_prev = !s->app.playing && fcount > 0;
        studio_ui_ui_button(s, studio_ui_area(ix, r2, b1, 24.0f), ANIM_PLAY, 1,
                            -1, s->anim_playing ? "Stop" : "Play",
                            s->anim_playing, !can_prev,
                            s->anim_playing ? BTN_STOP : BTN_PLAY);
        studio_ui_ui_button(s, studio_ui_area(ix + b1 + 4.0f, r2, b2, 24.0f),
                            ANIM_MODE, 1, -1,
                            amode == MT_ANIM_LOOP ? "Loop" : "Once",
                            amode == MT_ANIM_LOOP, s->app.playing, BTN_DEFAULT);
        studio_ui_button(s, studio_ui_area(ix + b1 + b2 + 8.0f, r2, b3, 24.0f),
                         INSPECTOR_ANIM_EDIT, 0, -1, "Edit",
                         s->filter == 4 && !s->hide_bottom && !s->show_log);
      }
    }
    cur_y += ch + 6.0f;
  }

  /* Kart 3: Rules (scoped exclusively to the selected object) */
  {
    const bool open = !s->inspector_collapsed[3];
    const int bound_total = scope.rules.bound_rule_count;
    const int shown_rows = inspector_visible_rule_rows(&scope);
    const bool has_overflow = scope.rules.count > shown_rows;
    char badge[24];
    SDL_snprintf(badge, sizeof(badge), "%d", bound_total);
    const float ch = inspector_card_height(s, 3, is_prefab_inst, &scope);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(
          s, (InspectorCardHeaderSpec){
                 .cr = cr,
                 .card = 3,
                 .glyph = 19,
                 .title = "Rules",
                 .badge = badge,
                 .badge_color = bound_total > 0 ? th->focus : th->text_muted,
                 .expanded = open});
    if (open) {
      const float ix = x + 8.0f;
      const float iw = w - 16.0f;
      float ry = cur_y + 30.0f;
      if (s->app.playing) {
        if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
          studio_ui_label_ui(s, ix, ry + 9.0f, 0, th->text_secondary, "Score",
                             lbl_w);
          char score_s[32];
          SDL_snprintf(score_s, sizeof(score_s), "%lld",
                       (long long)s->app.preview_score);
          studio_ui_label_numeric(s, ix + iw, ry + 9.0f, 1, th->pause, score_s,
                                  fmaxf(40.0f, iw - lbl_w - 4.0f));
        }
        ry += 22.0f;
        if (shown_rows == 0) {
          if (insp_fits(ry, 18.0f, content_top, content_bottom))
            studio_ui_label(s, ix, ry + 9.0f, 0, th->text_muted,
                            "No rules on this object", iw);
        } else {
          for (int k = 0; k < shown_rows; ++k) {
            const StudioRule *rule = &s->studio_rules[scope.rules.indices[k]];
            char rsum[96];
            studio_inspector_format_rule_summary(rule, scene, n->id, rsum,
                                                 sizeof(rsum));
            const bool rerr = SDL_strncmp(rsum, "[!]", 3) == 0;
            if (rerr)
              s->non_color_error_drawn = true;
            if (insp_fits(ry, 16.0f, content_top, content_bottom))
              studio_ui_label(s, ix, ry + 8.0f, 0,
                              rerr ? th->stop : th->text_primary, rsum, iw);
            ++s->edit->inspector_rendered_rule_rows;
            ry += 18.0f;
          }
          if (has_overflow &&
              insp_fits(ry, 16.0f, content_top, content_bottom)) {
            char more_s[32];
            SDL_snprintf(more_s, sizeof(more_s), "+%d more in Rules",
                         scope.rules.count - shown_rows);
            studio_ui_label(s, ix, ry + 8.0f, 0, th->text_secondary, more_s,
                            iw);
          }
        }
      } else {
        if (shown_rows == 0) {
          if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
            const char *empty_lbl = bound_total > 0 ? "Built-in rules bound"
                                                    : "No rules on this object";
            studio_ui_label(s, ix, ry + 9.0f, 0, th->text_muted, empty_lbl, iw);
          }
          ry += 20.0f;
        } else {
          for (int k = 0; k < shown_rows; ++k) {
            const int ridx = scope.rules.indices[k];
            const StudioRule *rule = &s->studio_rules[ridx];
            char rsum[96];
            studio_inspector_format_rule_summary(rule, scene, n->id, rsum,
                                                 sizeof(rsum));
            StudioRuleDiag rdiag = {0};
            const bool rerr = !studio_rule_validate(s, scene, rule, &rdiag) ||
                              SDL_strncmp(rsum, "[!]", 3) == 0;
            if (rerr) {
              s->non_color_error_drawn = true;
              if (SDL_strncmp(rsum, "[!]", 3) != 0)
                SDL_strlcpy(rsum, rdiag.summary, sizeof(rsum));
            }
            if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
              const MtRect rr = studio_ui_area(ix, ry, iw, 18.0f);
              const bool rhov = studio_ui_hot(s, rr, RULE_SELECT, ridx);
              studio_ui_rounded_framed(s, rr, th->radius_control,
                                       rerr   ? th->stop_tint
                                       : rhov ? th->hover
                                              : th->background,
                                       rerr ? th->stop : th->border);
              studio_ui_left_accent_bar(s, rr, rerr ? th->stop : th->focus);
              studio_ui_label(s, rr.x + 7.0f, rr.y + 9.0f, 0,
                              rerr ? th->stop : th->text_primary, rsum,
                              fmaxf(20.0f, rr.width - 12.0f));
            }
            ++s->edit->inspector_rendered_rule_rows;
            ry += 20.0f;
          }
          if (has_overflow) {
            if (insp_fits(ry, 16.0f, content_top, content_bottom)) {
              char more_s[32];
              SDL_snprintf(more_s, sizeof(more_s), "+%d more in Rules",
                           scope.rules.count - shown_rows);
              studio_ui_label(s, ix, ry + 8.0f, 0, th->text_secondary, more_s,
                              iw);
            }
            ry += 18.0f;
          }
        }
        ry += 6.0f;
        if (insp_fits(ry, 24.0f, content_top, content_bottom))
          studio_ui_button(s, studio_ui_area(ix, ry, iw, 24.0f), COMMAND,
                           MT_ECMD_ADD_RULE, 0, "Add Rule", false);
        ry += 29.0f;
        if (s->has_project) {
          const bool can_save =
              !s->app.playing && s->app.selected < scene->count;
          const bool can_place =
              !s->app.playing && s->edit->last_prefab_path[0] != '\0';
          const bool can_sync = !s->app.playing && s->prefab_ref_count > 0;
          const int pf_rows = inspector_prefab_rows(s, iw);
          inspector_draw_prefab_actions(
              s, (PrefabControls){.x = ix,
                                  .y = ry,
                                  .width = iw,
                                  .top = content_top,
                                  .bottom = content_bottom,
                                  .save = can_save,
                                  .place = can_place,
                                  .sync = can_sync});
          ry += (float)pf_rows * 29.0f;
          if (is_prefab_inst &&
              insp_fits(ry, 24.0f, content_top, content_bottom)) {
            const float b1 = floorf((iw - 8.0f) * 0.34f);
            const float b2 = floorf((iw - 8.0f) * 0.33f);
            const float b3 = iw - 8.0f - b1 - b2;
            studio_ui_button(s, studio_ui_area(ix, ry, b1, 24.0f), PREFAB_APPLY,
                             0, -1, "Apply", false);
            studio_ui_button(s, studio_ui_area(ix + b1 + 4.0f, ry, b2, 24.0f),
                             PREFAB_RESET, 0, -1, "Reset", false);
            studio_ui_button(s,
                             studio_ui_area(ix + b1 + b2 + 8.0f, ry, b3, 24.0f),
                             PREFAB_DETACH, 0, -1, "Detach", false);
          }
        }
      }
    }
    cur_y += ch + 6.0f;
  }

  /* Kart 4: Physics & Collider */
  {
    const bool open = !s->inspector_collapsed[4];
    const StudioCollider *col =
        studio_physics_bank_find_const(&s->physics_bank, n->id);
    const StudioColliderShape shape = col ? col->shape : STUDIO_COLLIDER_NONE;
    const bool has_col = shape != STUDIO_COLLIDER_NONE;
    const char *pbadge = shape == STUDIO_COLLIDER_BOX       ? "Box"
                         : shape == STUDIO_COLLIDER_CIRCLE  ? "Circle"
                         : shape == STUDIO_COLLIDER_POLYGON ? "Poly"
                                                            : "None";
    const uint32_t pbadge_col = !has_col          ? th->text_muted
                                : col->is_trigger ? th->pause
                                                  : th->play;
    const float ch = inspector_card_height(s, 4, is_prefab_inst, &scope);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(s,
                            (InspectorCardHeaderSpec){.cr = cr,
                                                      .card = 4,
                                                      .glyph = 11,
                                                      .title = "Physics",
                                                      .badge = pbadge,
                                                      .badge_color = pbadge_col,
                                                      .expanded = open});
    if (open) {
      const float ix = x + 8.0f;
      const float iw = w - 16.0f;
      float py = cur_y + 30.0f;
      /* Satır 1: Shape (None / Box / Circle / Poly; dar panelde 2x2) */
      const bool wrap_shape = s->layout.inspector.width < 236.0f;
      if (wrap_shape) {
        const float half_w = floorf((iw - 4.0f) * 0.5f);
        const float right_w = iw - 4.0f - half_w;
        if (insp_fits(py, 24.0f, content_top, content_bottom)) {
          studio_ui_ui_button(s, studio_ui_area(ix, py, half_w, 24.0f),
                              PHYSICS_SHAPE, STUDIO_COLLIDER_NONE, -1, "None",
                              shape == STUDIO_COLLIDER_NONE, s->app.playing,
                              BTN_DEFAULT);
          studio_ui_ui_button(
              s, studio_ui_area(ix + half_w + 4.0f, py, right_w, 24.0f),
              PHYSICS_SHAPE, STUDIO_COLLIDER_BOX, -1, "Box",
              shape == STUDIO_COLLIDER_BOX, s->app.playing, BTN_DEFAULT);
        }
        py += 29.0f;
        if (insp_fits(py, 24.0f, content_top, content_bottom)) {
          studio_ui_ui_button(s, studio_ui_area(ix, py, half_w, 24.0f),
                              PHYSICS_SHAPE, STUDIO_COLLIDER_CIRCLE, -1,
                              "Circle", shape == STUDIO_COLLIDER_CIRCLE,
                              s->app.playing, BTN_DEFAULT);
          studio_ui_ui_button(
              s, studio_ui_area(ix + half_w + 4.0f, py, right_w, 24.0f),
              PHYSICS_SHAPE, STUDIO_COLLIDER_POLYGON, -1, "Poly",
              shape == STUDIO_COLLIDER_POLYGON, s->app.playing, BTN_DEFAULT);
        }
      } else if (insp_fits(py, 24.0f, content_top, content_bottom)) {
        const float b1 = floorf((iw - 12.0f) * 0.24f);
        const float b2 = floorf((iw - 12.0f) * 0.21f);
        const float b3 = floorf((iw - 12.0f) * 0.30f);
        const float b4 = iw - 12.0f - b1 - b2 - b3;
        studio_ui_ui_button(s, studio_ui_area(ix, py, b1, 24.0f), PHYSICS_SHAPE,
                            STUDIO_COLLIDER_NONE, -1, "None",
                            shape == STUDIO_COLLIDER_NONE, s->app.playing,
                            BTN_DEFAULT);
        studio_ui_ui_button(s, studio_ui_area(ix + b1 + 4.0f, py, b2, 24.0f),
                            PHYSICS_SHAPE, STUDIO_COLLIDER_BOX, -1, "Box",
                            shape == STUDIO_COLLIDER_BOX, s->app.playing,
                            BTN_DEFAULT);
        studio_ui_ui_button(
            s, studio_ui_area(ix + b1 + b2 + 8.0f, py, b3, 24.0f),
            PHYSICS_SHAPE, STUDIO_COLLIDER_CIRCLE, -1, "Circle",
            shape == STUDIO_COLLIDER_CIRCLE, s->app.playing, BTN_DEFAULT);
        studio_ui_ui_button(
            s, studio_ui_area(ix + b1 + b2 + b3 + 12.0f, py, b4, 24.0f),
            PHYSICS_SHAPE, STUDIO_COLLIDER_POLYGON, -1, "Poly",
            shape == STUDIO_COLLIDER_POLYGON, s->app.playing, BTN_DEFAULT);
      }
      if (has_col) {
        py += 29.0f;
        /* Satır 2: Body (Static / Dynamic / Kinematic) */
        if (insp_fits(py, 24.0f, content_top, content_bottom)) {
          const float b1 = floorf((iw - 8.0f) * 0.27f);
          const float b2 = floorf((iw - 8.0f) * 0.34f);
          const float b3 = iw - 8.0f - b1 - b2;
          studio_ui_ui_button(s, studio_ui_area(ix, py, b1, 24.0f),
                              PHYSICS_BODY, STUDIO_BODY_STATIC, -1, "Static",
                              col->body_type == STUDIO_BODY_STATIC,
                              s->app.playing, BTN_DEFAULT);
          studio_ui_ui_button(s, studio_ui_area(ix + b1 + 4.0f, py, b2, 24.0f),
                              PHYSICS_BODY, STUDIO_BODY_DYNAMIC, -1, "Dynamic",
                              col->body_type == STUDIO_BODY_DYNAMIC,
                              s->app.playing, BTN_DEFAULT);
          studio_ui_ui_button(
              s, studio_ui_area(ix + b1 + b2 + 8.0f, py, b3, 24.0f),
              PHYSICS_BODY, STUDIO_BODY_KINEMATIC, -1, "Kinematic",
              col->body_type == STUDIO_BODY_KINEMATIC, s->app.playing,
              BTN_DEFAULT);
        }
        py += 29.0f;
        /* Satır 3: Trigger + Layer + Mask */
        if (insp_fits(py, 24.0f, content_top, content_bottom)) {
          const float b1 = floorf((iw - 8.0f) * 0.33f);
          const float b2 = floorf((iw - 8.0f) * 0.32f);
          const float b3 = iw - 8.0f - b1 - b2;
          char lbuf[16], mbuf[16];
          int lnum = 1;
          for (int bit = 0; bit < 4; ++bit) {
            if (col->layer & (1U << bit)) {
              lnum = bit + 1;
              break;
            }
          }
          SDL_snprintf(lbuf, sizeof(lbuf), "Layer %d", lnum);
          if ((col->mask & 0xFU) == 0xFU)
            SDL_strlcpy(mbuf, "Mask All", sizeof(mbuf));
          else {
            int mnum = 1;
            for (int bit = 0; bit < 4; ++bit) {
              if (col->mask & (1U << bit)) {
                mnum = bit + 1;
                break;
              }
            }
            SDL_snprintf(mbuf, sizeof(mbuf), "Mask L%d", mnum);
          }
          studio_ui_ui_button(s, studio_ui_area(ix, py, b1, 24.0f),
                              PHYSICS_TRIGGER, 0, -1, "Trigger",
                              col->is_trigger, s->app.playing, BTN_DEFAULT);
          studio_ui_ui_button(s, studio_ui_area(ix + b1 + 4.0f, py, b2, 24.0f),
                              PHYSICS_LAYER, 0, -1, lbuf, false, s->app.playing,
                              BTN_DEFAULT);
          studio_ui_ui_button(
              s, studio_ui_area(ix + b1 + b2 + 8.0f, py, b3, 24.0f),
              PHYSICS_MASK, 0, -1, mbuf, false, s->app.playing, BTN_DEFAULT);
        }
        py += 29.0f;
        /* Satır 4: Size (Box) veya Radius (Circle) */
        const float pval_x = ix + lbl_w + 6.0f;
        const float pval_w = fmaxf(80.0f, iw - lbl_w - 6.0f);
        const float phalf_w = floorf((pval_w - 4.0f) * 0.5f);
        if (insp_fits(py, 24.0f, content_top, content_bottom)) {
          if (shape == STUDIO_COLLIDER_BOX) {
            studio_ui_label_ui(s, ix, py + 12.0f, 0, th->text_secondary, "Size",
                               lbl_w);
            const float svals[2] = {col->size.x, col->size.y};
            for (int c = 0; c < 2; ++c) {
              const float fx = c == 0 ? pval_x : pval_x + phalf_w + 4.0f;
              const float fw = c == 0 ? phalf_w : (pval_w - phalf_w - 4.0f);
              const MtRect b = studio_ui_area(fx, py, fw, 24.0f);
              const bool hov = studio_ui_hot(s, b, PHYSICS_PROP, c);
              const bool foc = s->field == 10 + c;
              const uint32_t axis = c == 0 ? th->axis_x : th->axis_y;
              if (foc)
                studio_ui_focus_framed(s, b, th->radius_control,
                                       th->background);
              else
                studio_ui_rounded_framed(s, b, th->radius_control,
                                         hov ? th->hover : th->background,
                                         th->border);
              studio_ui_left_accent_bar(s, b, axis);
              studio_ui_label_ui(s, fx + 7.0f, py + 12.0f, 1, axis,
                                 c == 0 ? "W" : "H", 14.0f);
              char vstr[32];
              SDL_snprintf(vstr, sizeof(vstr), "%.2f", (double)svals[c]);
              studio_ui_label_numeric(s, b.x + b.width - 6.0f, py + 12.0f, 0,
                                      th->text_primary, vstr,
                                      fmaxf(20.0f, b.width - 22.0f));
            }
          } else if (shape == STUDIO_COLLIDER_POLYGON) {
            studio_ui_label_ui(s, ix, py + 12.0f, 0, th->text_secondary,
                               "Verts", lbl_w);
            const MtRect b = studio_ui_area(pval_x, py, pval_w, 24.0f);
            studio_ui_rounded_framed(s, b, th->radius_control, th->background,
                                     th->border);
            studio_ui_left_accent_bar(s, b, th->play);
            char vstr[32];
            SDL_snprintf(vstr, sizeof(vstr), "%d pts", col->poly_count);
            studio_ui_label_numeric(s, b.x + b.width - 6.0f, py + 12.0f, 0,
                                    th->text_primary, vstr,
                                    fmaxf(24.0f, b.width - 14.0f));
          } else {
            studio_ui_label_ui(s, ix, py + 12.0f, 0, th->text_secondary,
                               "Radius", lbl_w);
            const MtRect b = studio_ui_area(pval_x, py, pval_w, 24.0f);
            const bool hov = studio_ui_hot(s, b, PHYSICS_PROP, 0);
            const bool foc = s->field == 10;
            if (foc)
              studio_ui_focus_framed(s, b, th->radius_control, th->background);
            else
              studio_ui_rounded_framed(s, b, th->radius_control,
                                       hov ? th->hover : th->background,
                                       th->border);
            studio_ui_left_accent_bar(s, b, th->play);
            studio_ui_label_ui(s, pval_x + 7.0f, py + 12.0f, 1, th->play, "R",
                               14.0f);
            char vstr[32];
            SDL_snprintf(vstr, sizeof(vstr), "%.2f", (double)col->radius);
            studio_ui_label_numeric(s, b.x + b.width - 6.0f, py + 12.0f, 0,
                                    th->text_primary, vstr,
                                    fmaxf(20.0f, b.width - 22.0f));
          }
        }
        py += 29.0f;
        /* Satır 5: Offset X / Y */
        if (insp_fits(py, 24.0f, content_top, content_bottom)) {
          studio_ui_label_ui(s, ix, py + 12.0f, 0, th->text_secondary, "Offset",
                             lbl_w);
          const float ovals[2] = {col->offset.x, col->offset.y};
          for (int c = 0; c < 2; ++c) {
            const float fx = c == 0 ? pval_x : pval_x + phalf_w + 4.0f;
            const float fw = c == 0 ? phalf_w : (pval_w - phalf_w - 4.0f);
            const MtRect b = studio_ui_area(fx, py, fw, 24.0f);
            const bool hov = studio_ui_hot(s, b, PHYSICS_PROP, 2 + c);
            const bool foc = s->field == 12 + c;
            const uint32_t axis = c == 0 ? th->axis_x : th->axis_y;
            if (foc)
              studio_ui_focus_framed(s, b, th->radius_control, th->background);
            else
              studio_ui_rounded_framed(s, b, th->radius_control,
                                       hov ? th->hover : th->background,
                                       th->border);
            studio_ui_left_accent_bar(s, b, axis);
            studio_ui_label_ui(s, fx + 7.0f, py + 12.0f, 1, axis,
                               c == 0 ? "X" : "Y", 14.0f);
            char vstr[32];
            SDL_snprintf(vstr, sizeof(vstr), "%.2f", (double)ovals[c]);
            studio_ui_label_numeric(s, b.x + b.width - 6.0f, py + 12.0f, 0,
                                    th->text_primary, vstr,
                                    fmaxf(20.0f, b.width - 22.0f));
          }
        }
        if (col->body_type == STUDIO_BODY_DYNAMIC) {
          py += 29.0f;
          /* Satır 6: Gravity / Bounce */
          if (insp_fits(py, 24.0f, content_top, content_bottom)) {
            studio_ui_label_ui(s, ix, py + 12.0f, 0, th->text_secondary,
                               "Gravity", lbl_w);
            const float dvals[2] = {col->gravity_scale, col->restitution};
            for (int c = 0; c < 2; ++c) {
              const float fx = c == 0 ? pval_x : pval_x + phalf_w + 4.0f;
              const float fw = c == 0 ? phalf_w : (pval_w - phalf_w - 4.0f);
              const MtRect b = studio_ui_area(fx, py, fw, 24.0f);
              const bool hov = studio_ui_hot(s, b, PHYSICS_PROP, 4 + c);
              const bool foc = s->field == 14 + c;
              const uint32_t axis = c == 0 ? th->axis_rotation : th->pause;
              if (foc)
                studio_ui_focus_framed(s, b, th->radius_control,
                                       th->background);
              else
                studio_ui_rounded_framed(s, b, th->radius_control,
                                         hov ? th->hover : th->background,
                                         th->border);
              studio_ui_left_accent_bar(s, b, axis);
              studio_ui_label_ui(s, fx + 7.0f, py + 12.0f, 1, axis,
                                 c == 0 ? "G" : "B", 14.0f);
              char vstr[32];
              SDL_snprintf(vstr, sizeof(vstr), "%.2f", (double)dvals[c]);
              studio_ui_label_numeric(s, b.x + b.width - 6.0f, py + 12.0f, 0,
                                      th->text_primary, vstr,
                                      fmaxf(20.0f, b.width - 22.0f));
            }
          }
          py += 29.0f;
          /* Satır 7: Karakter kontrolcüsü (Off / Platf / TopDn) */
          if (insp_fits(py, 24.0f, content_top, content_bottom)) {
            const float b1 = floorf((iw - 8.0f) * 0.30f);
            const float b2 = floorf((iw - 8.0f) * 0.35f);
            const float b3 = iw - 8.0f - b1 - b2;
            studio_ui_ui_button(s, studio_ui_area(ix, py, b1, 24.0f),
                                PHYSICS_CHAR_MODE, STUDIO_CHAR_NONE, -1, "Off",
                                col->char_mode == STUDIO_CHAR_NONE,
                                s->app.playing, BTN_DEFAULT);
            studio_ui_ui_button(
                s, studio_ui_area(ix + b1 + 4.0f, py, b2, 24.0f),
                PHYSICS_CHAR_MODE, STUDIO_CHAR_PLATFORMER, -1, "Platf",
                col->char_mode == STUDIO_CHAR_PLATFORMER, s->app.playing,
                BTN_DEFAULT);
            studio_ui_ui_button(
                s, studio_ui_area(ix + b1 + b2 + 8.0f, py, b3, 24.0f),
                PHYSICS_CHAR_MODE, STUDIO_CHAR_TOPDOWN, -1, "TopDn",
                col->char_mode == STUDIO_CHAR_TOPDOWN, s->app.playing,
                BTN_DEFAULT);
          }
        }
        py += 29.0f;
        /* CCD + Friction satırı */
        if (insp_fits(py, 24.0f, content_top, content_bottom)) {
          const float b_ccd = floorf((iw - 12.0f) * 0.32f);
          const float b_fm = floorf((iw - 12.0f) * 0.22f);
          const float b_val = floorf((iw - 12.0f) * 0.24f);
          const float b_fp = iw - 12.0f - b_ccd - b_fm - b_val;
          char fbuf[16];
          SDL_snprintf(fbuf, sizeof(fbuf), "F%.2f", (double)col->friction);
          studio_ui_ui_button(s, studio_ui_area(ix, py, b_ccd, 24.0f),
                              PHYSICS_CCD, 0, -1, "CCD", col->ccd,
                              s->app.playing, BTN_DEFAULT);
          studio_ui_ui_button(
              s, studio_ui_area(ix + b_ccd + 4.0f, py, b_fm, 24.0f),
              PHYSICS_FRIC_DEC, 0, -1, "Fr-", false, s->app.playing,
              BTN_DEFAULT);
          studio_ui_label_numeric(s, ix + b_ccd + b_fm + 8.0f + b_val - 2.0f,
                                  py + 12.0f, 0, th->text_secondary, fbuf,
                                  fmaxf(20.0f, b_val));
          studio_ui_ui_button(s,
                              studio_ui_area(ix + b_ccd + b_fm + b_val + 12.0f,
                                             py, b_fp, 24.0f),
                              PHYSICS_FRIC_INC, 0, -1, "Fr+", false,
                              s->app.playing, BTN_DEFAULT);
        }
      }
    }
    cur_y += ch + 6.0f;
  }

  /* Kart 5: C23 Game State (yansıtılan alanlar) */
  inspector_draw_hot_state_card(
      s,
      (InspectorHotCardGeom){.x = x,
                             .w = w,
                             .lbl_w = lbl_w,
                             .cur_y = cur_y,
                             .content_top = content_top,
                             .content_bottom = content_bottom},
      &scope, is_prefab_inst);

  if (scrollable) {
    const float track_h = fmaxf(20.0f, body_h - 8.0f);
    const float thumb_h = fmaxf(22.0f, track_h * (body_h / total_h));
    const float ratio = s->inspector_max_scroll > 0.0f
                            ? (s->inspector_scroll / s->inspector_max_scroll)
                            : 0.0f;
    const float thumb_y = content_top + 4.0f + (track_h - thumb_h) * ratio;
    studio_ui_box(
        s,
        studio_ui_area(r.x + r.width - 5.0f, content_top + 4.0f, 3.0f, track_h),
        th->background);
    studio_ui_box(s,
                  studio_ui_area(r.x + r.width - 5.0f, thumb_y, 3.0f, thumb_h),
                  th->border);
  }
}
