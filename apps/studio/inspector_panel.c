#include "panels.h"
#include "widgets.h"
#include <math.h>

static bool insp_fits(float y, float h, float top, float bottom) {
  return y >= top - 0.5f && y + h <= bottom + 0.5f;
}

static const MtSdkStateSchema *inspector_hot_schema(const Studio *s) {
  return studio_hot_module_schema(&s->hot_module, (void *)&s->sdk2d_host);
}

static float inspector_card_height(const Studio *s, int card,
                                   bool is_prefab_inst) {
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
    float h = hdr + 6.0f + 18.0f + 6.0f;
    if (!s->app.playing) {
      h += 20.0f + 4.0f + 24.0f;
      if (s->has_project) {
        h += 5.0f + 24.0f;
        if (is_prefab_inst)
          h += 5.0f + 24.0f;
      }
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
                                    bool show_align) {
  float h = 6.0f + 26.0f + 5.0f + 24.0f + 5.0f + 24.0f + 6.0f;
  if (show_align)
    h += 56.0f + 6.0f;
  for (int c = 0; c < 6; ++c) {
    const float ch = inspector_card_height(s, c, is_prefab_inst);
    if (ch > 0.0f)
      h += ch + 6.0f;
  }
  return h + 4.0f;
}

static void inspector_card_header(Studio *s, MtRect cr, int card, int glyph,
                                  const char *title, const char *badge,
                                  uint32_t badge_color, bool expanded) {
  const StudioTheme *th = studio_theme_current();
  const MtRect hdr = studio_ui_area(cr.x, cr.y, cr.width, 24.0f);
  const bool hov = studio_ui_hot(s, hdr, INSPECTOR_CARD, card);
  if (hov)
    studio_ui_rounded_box_alpha(s, hdr, th->radius_control, th->hover, 1.0f);
  studio_ui_chevron_icon(s, hdr.x + 5.0f, hdr.y + 8.0f, expanded,
                         hov ? th->text_primary : th->text_secondary);
  studio_ui_icon_sm(s, glyph, hdr.x + 16.0f, hdr.y + 5.0f,
                    hov ? th->text_primary : th->text_secondary);
  const float title_x = hdr.x + 34.0f;
  const float right_pad = 6.0f;
  const float avail = fmaxf(0.0f, hdr.width - 34.0f - right_pad);
  const bool has_badge = badge && badge[0];
  const float title_need = studio_ui_text_width(s, 1, title);
  const float title_limit = has_badge ? fminf(title_need, avail) : avail;
  studio_ui_label_ui(s, title_x, hdr.y + 12.0f, 1, th->text_primary, title,
                     title_limit);
  if (has_badge) {
    const float badge_limit = fmaxf(0.0f, avail - title_limit - 4.0f);
    studio_ui_label_right_ui(s, hdr.x + hdr.width - right_pad, hdr.y + 12.0f, 0,
                             badge_color, badge, badge_limit);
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

  const float pad_x = 10.0f;
  const float x = r.x + pad_x;

  if (s->app.selected >= scene->count) {
    s->inspector_scroll = 0.0f;
    s->inspector_max_scroll = 0.0f;
    studio_ui_icon_md(s, 15, x, hdr_icon_y, th->text_secondary);
    studio_ui_label_ui(s, x + sm->icon_md + 6.0f, hdr_mid, 1, th->text_primary,
                       "Inspector", fmaxf(44.0f, r.width - 42.0f));
    const float w = r.width - pad_x * 2.0f;
    studio_ui_label(s, x, content_top + 28.0f, 0, th->text_muted,
                    "Select an object", w);
    if (!s->app.playing && s->has_project) {
      float py = content_top + 56.0f;
      if (s->edit->last_prefab_path[0] &&
          insp_fits(py, 26.0f, content_top, content_bottom)) {
        studio_ui_button(s, studio_ui_area(x, py, w, 26.0f), PREFAB_PLACE, 0,
                         -1, "+ Prefab", false);
        py += 32.0f;
      }
      if (s->prefab_ref_count > 0 &&
          insp_fits(py, 26.0f, content_top, content_bottom))
        studio_ui_button(s, studio_ui_area(x, py, w, 26.0f), PREFAB_SYNC, 0, -1,
                         "Sync", false);
    }
    return;
  }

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

  const int align_count = studio_selected_movable_count(s);
  const bool show_align = !s->app.playing && align_count >= 2;
  const float total_h = inspector_total_height(s, is_prefab_inst, show_align);
  s->inspector_max_scroll = fmaxf(0.0f, total_h - body_h);
  if (s->editing && s->edit_field >= STUDIO_HOT_FIELD_BASE) {
    const float row = total_h - inspector_card_height(s, 5, is_prefab_inst) -
                      10.0f + 30.0f +
                      (float)(s->edit_field - STUDIO_HOT_FIELD_BASE) * 29.0f;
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
    studio_ui_icon_sm(s, 22, x + 6.0f, cur_y + 6.0f, th->focus);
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

  /* Z-Order (çizim sırası) satırı */
  if (insp_fits(cur_y, 24.0f, content_top, content_bottom)) {
    const bool compact_z = w < 210.0f;
    const float z_lbl_w = compact_z ? 39.0f : lbl_w;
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
    studio_ui_label_ui(s, x, cur_y + 12.0f, 0, th->text_secondary, "Order",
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
            studio_ui_area(x + cell * (float)k + (k >= 3 ? 8 : 0), cur_y + 26,
                           cell, 24),
            ALIGN_NODES, ops[k], -1, NULL, false);
    }
    cur_y += ah + 6.0f;
  }

  /* Kart 0: Transform */
  {
    const bool open = !s->inspector_collapsed[0];
    const float ch = inspector_card_height(s, 0, is_prefab_inst);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    char z_badge[24];
    SDL_snprintf(z_badge, sizeof(z_badge), "Z %zu/%zu", s->app.selected + 1,
                 scene->count);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(s, cr, 0, 12, "Transform", z_badge,
                            th->text_secondary, open);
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
    const float ch = inspector_card_height(s, 1, is_prefab_inst);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          missing_asset ? th->stop : th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(
          s, cr, 1, 13, "Sprite", missing_asset ? "[!]" : NULL,
          missing_asset ? th->stop : th->text_secondary, open);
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
    const float ch = inspector_card_height(s, 2, is_prefab_inst);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(s, cr, 2, 4, "Animation", badge,
                            fcount > 0 ? th->focus : th->text_muted, open);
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

  /* Kart 3: Rules (+ Prefab araçları) */
  {
    const bool open = !s->inspector_collapsed[3];
    const size_t total = (size_t)s->studio_rule_count + s->app.rule_count;
    char badge[24];
    SDL_snprintf(badge, sizeof(badge), "%zu", total);
    const float ch = inspector_card_height(s, 3, is_prefab_inst);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(s, cr, 3, 19, "Rules", badge,
                            total > 0 ? th->focus : th->text_muted, open);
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
      } else {
        if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
          char proj_s[24];
          SDL_snprintf(proj_s, sizeof(proj_s), "%d", s->studio_rule_count);
          studio_ui_label_ui(s, ix, ry + 9.0f, 0, th->text_secondary, "Project",
                             lbl_w);
          studio_ui_label_numeric(s, ix + iw, ry + 9.0f, 0, th->text_primary,
                                  proj_s, fmaxf(40.0f, iw - lbl_w - 4.0f));
        }
        ry += 20.0f;
        if (insp_fits(ry, 18.0f, content_top, content_bottom)) {
          char built_s[24];
          SDL_snprintf(built_s, sizeof(built_s), "%zu", s->app.rule_count);
          studio_ui_label_ui(s, ix, ry + 9.0f, 0, th->text_secondary,
                             "Built-in", lbl_w);
          studio_ui_label_numeric(s, ix + iw, ry + 9.0f, 0, th->text_primary,
                                  built_s, fmaxf(40.0f, iw - lbl_w - 4.0f));
        }
        ry += 22.0f;
        if (insp_fits(ry, 24.0f, content_top, content_bottom))
          studio_ui_button(s, studio_ui_area(ix, ry, iw, 24.0f), COMMAND,
                           MT_ECMD_ADD_RULE, 0, "Add Score Rule", false);
        ry += 29.0f;
        if (s->has_project) {
          if (insp_fits(ry, 24.0f, content_top, content_bottom)) {
            const float p1 = floorf((iw - 8.0f) * 0.33f);
            const float p2 = floorf((iw - 8.0f) * 0.41f);
            const float p3 = iw - 8.0f - p1 - p2;
            studio_ui_button(s, studio_ui_area(ix, ry, p1, 24.0f), PREFAB_SAVE,
                             0, -1, "Prefab", false);
            studio_ui_button(s, studio_ui_area(ix + p1 + 4.0f, ry, p2, 24.0f),
                             PREFAB_PLACE, 0, -1, "+ Prefab", false);
            studio_ui_button(s,
                             studio_ui_area(ix + p1 + p2 + 8.0f, ry, p3, 24.0f),
                             PREFAB_SYNC, 0, -1, "Sync", false);
          }
          ry += 29.0f;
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
    const float ch = inspector_card_height(s, 4, is_prefab_inst);
    const MtRect cr = studio_ui_area(x, cur_y, w, ch);
    if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
      studio_ui_box(
          s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
          th->separator);
    if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
      inspector_card_header(s, cr, 4, 11, "Physics", pbadge, pbadge_col, open);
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
  }

  /* Kart 5: C23 Game State (yansıtılan alanlar) */
  {
    const MtSdkStateSchema *schema = inspector_hot_schema(s);
    if (schema && schema->field_count > 0) {
      const bool open = !s->inspector_collapsed[5];
      const float ch = inspector_card_height(s, 5, is_prefab_inst);
      const MtRect cr = studio_ui_area(x, cur_y, w, ch);
      if (insp_fits(cr.y + cr.height - 1.0f, 1.0f, content_top, content_bottom))
        studio_ui_box(
            s, studio_ui_area(cr.x, cr.y + cr.height - 1.0f, cr.width, 1.0f),
            th->separator);
      char badge[24];
      SDL_snprintf(badge, sizeof(badge), "%zu", schema->field_count);
      if (insp_fits(cur_y, 24.0f, content_top, content_bottom))
        inspector_card_header(s, cr, 5, 19, "Game State", badge, th->focus,
                              open);
      if (open) {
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
          const uint32_t accent = f->type == MT_SDK_FIELD_F32
                                      ? th->axis_rotation
                                  : f->type == MT_SDK_FIELD_BOOL ? th->play
                                  : f->type == MT_SDK_FIELD_U32  ? th->axis_y
                                                                 : th->axis_x;
          if (active_edit) {
            studio_ui_focus_framed(s, b, th->radius_control, th->background);
            s->focus_rect = b;
            s->focus_visible = true;
          } else {
            studio_ui_rounded_framed(s, b, th->radius_control,
                                     hover ? th->hover : th->background,
                                     th->border);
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
    }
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
