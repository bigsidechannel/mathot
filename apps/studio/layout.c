#include "staging.h"
#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

float studio_drawer_nav_width(float bottom_w) {
  return bottom_w >= 680.0f ? 196.0f : 176.0f;
}

const StudioMetrics *studio_metrics_current(const Studio *s) {
  if (s && s->metrics.ui_scale >= 1.0f && s->metrics.toolbar_h > 0.0f)
    return &s->metrics;
  static StudioMetrics fallback = {0};
  if (fallback.ui_scale < 1.0f)
    (void)studio_metrics_resolve(
        studio_theme_current(),
        (StudioMetricsQuery){.ui_scale = 1.0f, .width = 1360U, .height = 824U},
        &fallback);
  return &fallback;
}

void studio_set_ui_scale(Studio *s, float ui_scale) {
  if (!s)
    return;
  const float next = studio_ui_scale_sanitize(ui_scale);
  if (s->ui_scale != next)
    s->reveal_tree_selection = true;
  s->ui_scale = next;
  studio_apply_layout(s);
}

static float layout_bottom_max_h(const StudioMetrics *m, float body_h) {
  const float min_bh = m->bottom_min_h;
  const float by_vp = body_h - m->viewport_min_h;
  const float by_ratio = body_h * 0.62f;
  return fmaxf(min_bh, floorf(fminf(by_vp, by_ratio)));
}

void studio_layout_drag_bounds(const Studio *s, int split, float *out_min,
                               float *out_max) {
  float lo = 0.0f;
  float hi = 0.0f;
  if (!s) {
    if (out_min)
      *out_min = lo;
    if (out_max)
      *out_max = hi;
    return;
  }
  const StudioMetrics *m = studio_metrics_current(s);
  const float w = (float)s->app.width;
  const float top = s->layout.toolbar.y + s->layout.toolbar.height;
  const float body_h = fmaxf(0.0f, s->layout.statusbar.y - top);
  const float eff_lw = s->hide_left ? 0.0f : s->layout.hierarchy.width;
  const float eff_rw = s->hide_right ? 0.0f : s->layout.inspector.width;
  const float ratio_max_w = floorf(w * 0.45f);

  if (split == 1) {
    lo = m->outliner_min_w;
    float cap = fminf(ratio_max_w, w - eff_rw - m->viewport_min_w);
    if (s->swap_sides && !s->hide_bottom)
      cap = fminf(cap, w - m->bottom_min_w);
    hi = fmaxf(lo, floorf(cap));
  } else if (split == 2) {
    lo = m->inspector_min_w;
    float cap = fminf(ratio_max_w, w - eff_lw - m->viewport_min_w);
    if (!s->swap_sides && !s->hide_bottom)
      cap = fminf(cap, w - m->bottom_min_w);
    hi = fmaxf(lo, floorf(cap));
  } else if (split == 3) {
    lo = m->bottom_min_h;
    hi = layout_bottom_max_h(m, body_h);
  }
  if (out_min)
    *out_min = lo;
  if (out_max)
    *out_max = hi;
}

void studio_apply_layout(Studio *s) {
  if (!s)
    return;
  const float req_scale = s->ui_scale > 0.0f ? s->ui_scale : 1.0f;
  if (!studio_metrics_resolve(studio_theme_current(),
                              (StudioMetricsQuery){.ui_scale = req_scale,
                                                   .width = s->app.width,
                                                   .height = s->app.height},
                              &s->metrics))
    return;
  s->ui_scale = s->metrics.ui_scale;
  const StudioMetrics *m = &s->metrics;

  mt_editor_app_layout(s->app.width, s->app.height, &s->layout);
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  s->layout.toolbar =
      studio_metric_snap_rect((MtRect){0.0f, 0.0f, w, m->toolbar_h});
  s->layout.statusbar = studio_metric_snap_rect(
      (MtRect){0.0f, h - m->statusbar_h, w, m->statusbar_h});
  s->layout_overflow = false;

  const float top = s->layout.toolbar.y + s->layout.toolbar.height;
  const float body_h = fmaxf(0.0f, s->layout.statusbar.y - top);
  const float def_lw = m->outliner_default_w;
  const float def_rw = m->inspector_default_w;
  const float default_bh = m->bottom_default_h;
  const float min_lw = m->outliner_min_w;
  const float min_rw = m->inspector_min_w;
  const float min_bh = m->bottom_min_h;
  const float max_bh = layout_bottom_max_h(m, body_h);
  const float max_side = fmaxf(min_rw, floorf(w * 0.45f));

  if (!s->layout_custom && !s->hide_left && !s->hide_right && !s->hide_bottom &&
      !s->swap_sides) {
    const float vp_h = fmaxf(0.0f, body_h - default_bh);
    s->layout.hierarchy =
        studio_metric_snap_rect((MtRect){0.0f, top, def_lw, vp_h});
    s->layout.viewport = studio_metric_snap_rect(
        (MtRect){def_lw, top, fmaxf(0.0f, w - def_lw - def_rw), vp_h});
    s->layout.inspector =
        studio_metric_snap_rect((MtRect){w - def_rw, top, def_rw, body_h});
    return;
  }

  float lw = s->layout_custom ? s->panel_left_w : def_lw;
  float rw = s->layout_custom ? s->panel_right_w : def_rw;
  float bh = s->layout_custom ? s->panel_bottom_h : default_bh;

  if (s->layout_custom) {
    const bool finite_ok = isfinite(lw) && isfinite(rw) && isfinite(bh);
    const float raw_eff_lw = s->hide_left ? 0.0f : lw;
    const float raw_eff_rw = s->hide_right ? 0.0f : rw;
    const float raw_eff_bh = s->hide_bottom ? m->tab_bar_h : bh;
    const float raw_adj = s->swap_sides ? raw_eff_lw : raw_eff_rw;
    const bool min_bad =
        (!s->hide_left && lw < min_lw) || (!s->hide_right && rw < min_rw) ||
        (!s->hide_bottom && bh < min_bh) || (s->hide_left && lw < 0.0f) ||
        (s->hide_right && rw < 0.0f) || (s->hide_bottom && bh < 0.0f);
    const bool max_bad =
        (raw_eff_lw + raw_eff_rw + m->viewport_min_w > w + 0.5f) ||
        (!s->hide_bottom && (raw_eff_bh > max_bh + 0.5f ||
                             raw_eff_bh + m->viewport_min_h > body_h + 0.5f ||
                             w - raw_adj < m->bottom_min_w - 0.5f));
    if (!finite_ok || min_bad || max_bad)
      s->layout_overflow = true;
  }

  /* Kullanıcı tercihleri (panel_*) korunur; yalnız anlık çizim dikdörtgenleri
   * güvenli min/max sınırlarına sıkıştırılır (küçültme/geri yükleme uyumu). */
  lw = isfinite(lw) ? lw : def_lw;
  rw = isfinite(rw) ? rw : def_rw;
  bh = isfinite(bh) ? bh : default_bh;
  lw = fminf(fmaxf(lw, min_lw), fmaxf(min_lw, max_side));
  rw = fminf(fmaxf(rw, min_rw), max_side);
  bh = fminf(fmaxf(bh, min_bh), max_bh);

  if (!s->hide_bottom) {
    const float max_adj =
        fmaxf(s->swap_sides ? min_lw : min_rw, w - m->bottom_min_w);
    if (!s->swap_sides && !s->hide_right && rw > max_adj)
      rw = max_adj;
    if (s->swap_sides && !s->hide_left && lw > max_adj)
      lw = max_adj;
  }

  const float avail_sides = fmaxf(0.0f, w - m->viewport_min_w);
  if (!s->hide_left && !s->hide_right && lw + rw > avail_sides) {
    const float min_sum = min_lw + min_rw;
    if (avail_sides <= min_sum) {
      lw = min_lw;
      rw = min_rw;
    } else {
      const float extra_l = fmaxf(0.0f, lw - min_lw);
      const float extra_r = fmaxf(0.0f, rw - min_rw);
      const float extra_sum = extra_l + extra_r;
      const float budget = avail_sides - min_sum;
      if (extra_sum > 0.0f) {
        const float k = budget / extra_sum;
        lw = floorf(min_lw + extra_l * k);
        rw = floorf(min_rw + extra_r * k);
      }
    }
  } else if (!s->hide_left && s->hide_right && lw > avail_sides) {
    lw = fmaxf(min_lw, avail_sides);
  } else if (s->hide_left && !s->hide_right && rw > avail_sides) {
    rw = fmaxf(min_rw, avail_sides);
  }

  const float eff_lw = s->hide_left ? 0.0f : floorf(lw);
  const float eff_rw = s->hide_right ? 0.0f : floorf(rw);
  const float eff_bh = s->hide_bottom ? m->tab_bar_h : floorf(bh);
  const float vp_y = top;
  const float vp_h = fmaxf(0.0f, body_h - eff_bh);
  if (s->swap_sides) {
    s->layout.inspector =
        studio_metric_snap_rect((MtRect){0.0f, top, eff_rw, vp_h});
    s->layout.viewport = studio_metric_snap_rect(
        (MtRect){eff_rw, vp_y, fmaxf(0.0f, w - eff_lw - eff_rw), vp_h});
    s->layout.hierarchy =
        studio_metric_snap_rect((MtRect){w - eff_lw, top, eff_lw, body_h});
  } else {
    s->layout.hierarchy =
        studio_metric_snap_rect((MtRect){0.0f, top, eff_lw, vp_h});
    s->layout.viewport = studio_metric_snap_rect(
        (MtRect){eff_lw, vp_y, fmaxf(0.0f, w - eff_lw - eff_rw), vp_h});
    s->layout.inspector =
        studio_metric_snap_rect((MtRect){w - eff_rw, top, eff_rw, body_h});
  }
}

bool studio_splitter_rect(const Studio *s, int split, MtRect *out) {
  if (!s || !out)
    return false;
  const MtRect v = s->layout.viewport;
  const MtRect insp = s->layout.inspector;
  const MtRect hier = s->layout.hierarchy;
  if (split == 1) {
    if (s->hide_left || hier.width <= 0.0f || hier.height <= 0.0f)
      return false;
    const float h_edge = s->swap_sides ? hier.x : v.x;
    *out = (MtRect){h_edge, hier.y, 1.0f, hier.height};
    return true;
  }
  if (split == 2) {
    if (s->hide_right || insp.width <= 0.0f || insp.height <= 0.0f)
      return false;
    const float i_edge = s->swap_sides ? v.x : insp.x;
    *out = (MtRect){i_edge, insp.y, 1.0f, insp.height};
    return true;
  }
  if (split == 3) {
    if (s->hide_bottom)
      return false;
    const float b_right = s->swap_sides ? hier.x : insp.x;
    const float split_y = v.y + v.height;
    if (b_right <= 0.0f || split_y >= s->layout.statusbar.y)
      return false;
    *out = (MtRect){0.0f, split_y, b_right, 1.0f};
    return true;
  }
  return false;
}

int studio_splitter_hit(const Studio *s, MtVec2 pt) {
  if (!s || s->shell_menu != 0 || s->edit->pending != PENDING_NONE)
    return 0;
  /* Tüm UI yerleşimi, görünür 3 px ayırıcı şeritleri, viewport kapsülleri
   * (v.x + 8) ve alt panel sekmeleri (split_y + 4) ham piksel uzayında sabit
   * ölçülüdür; tutma payı yoğunlukla çarpılmaz. */
  const float v_pad = 5.0f;
  const float h_pad_up = 5.0f;
  const float h_pad_down = 3.5f;
  MtRect sr = {0};
  if (studio_splitter_rect(s, 1, &sr) && fabsf(pt.x - sr.x) <= v_pad &&
      pt.y >= sr.y && pt.y <= sr.y + sr.height)
    return 1;
  if (studio_splitter_rect(s, 2, &sr) && fabsf(pt.x - sr.x) <= v_pad &&
      pt.y >= sr.y && pt.y <= sr.y + sr.height)
    return 2;
  if (studio_splitter_rect(s, 3, &sr) && pt.y >= sr.y - h_pad_up &&
      pt.y <= sr.y + h_pad_down && pt.x >= sr.x && pt.x <= sr.x + sr.width)
    return 3;
  return 0;
}

void studio_layout_reset(Studio *s) {
  if (!s)
    return;
  s->layout_custom = false;
  s->layout_overflow = false;
  s->hide_left = false;
  s->hide_right = false;
  s->hide_bottom = true;
  s->swap_sides = false;
  s->show_log = false;
  s->panel_left_w = 0.0f;
  s->panel_right_w = 0.0f;
  s->panel_bottom_h = 0.0f;
  s->inspector_scroll = 0.0f;
  studio_apply_layout(s);
}

bool studio_layout_save(const Studio *s, const char *path) {
  if (!s || !path || !path[0])
    return false;
  SDL_PathInfo info;
  if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
    return false;
  char tmp[1128];
  FILE *fp = NULL;
  if (!studio_reserve_stage_file(path, tmp, sizeof(tmp), &fp))
    return false;
  const bool written =
      fprintf(fp,
              "mathot-layout-v1\ncustom=%d\nleft_w=%.2f\nright_w=%.2f\n"
              "bottom_h=%.2f\nhide=%d,%d,%d\nswap=%d\nconsole=%d\n",
              s->layout_custom ? 1 : 0, (double)s->panel_left_w,
              (double)s->panel_right_w, (double)s->panel_bottom_h,
              s->hide_left ? 1 : 0, s->hide_right ? 1 : 0,
              s->hide_bottom ? 1 : 0, s->swap_sides ? 1 : 0,
              s->show_log ? 1 : 0) > 0 &&
      !ferror(fp) && fflush(fp) == 0;
  const bool closed = fclose(fp) == 0;
  if (written && closed && SDL_RenamePath(tmp, path))
    return true;
  (void)SDL_RemovePath(tmp);
  return false;
}

static bool read_line_trimmed(FILE *fp, char *buf, size_t cap) {
  if (!fgets(buf, (int)cap, fp))
    return false;
  size_t len = SDL_strlen(buf);
  while (len > 0 && (buf[len - 1] == '\n' || buf[len - 1] == '\r'))
    buf[--len] = '\0';
  return true;
}

int studio_layout_load(Studio *s, const char *path) {
  if (!s || !path || !path[0])
    return -1;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(path, &info))
    return 0;
  if (info.type != SDL_PATHTYPE_FILE) {
    s->layout_overflow = true;
    return -1;
  }
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    s->layout_overflow = true;
    return -1;
  }
  char line[128];
  int custom = 0;
  float lw = 0.0f, rw = 0.0f, bh = 0.0f;
  int hl = 0, hr = 0, hb = 0, swap = 0, console = 0;
  char extra = '\0';

  bool ok = read_line_trimmed(fp, line, sizeof(line)) &&
            SDL_strcmp(line, "mathot-layout-v1") == 0;
  ok = ok && read_line_trimmed(fp, line, sizeof(line)) &&
       sscanf(line, "custom=%d%c", &custom, &extra) == 1 &&
       (custom == 0 || custom == 1);
  ok = ok && read_line_trimmed(fp, line, sizeof(line)) &&
       sscanf(line, "left_w=%f%c", &lw, &extra) == 1 && isfinite(lw) &&
       lw >= 0.0f;
  ok = ok && read_line_trimmed(fp, line, sizeof(line)) &&
       sscanf(line, "right_w=%f%c", &rw, &extra) == 1 && isfinite(rw) &&
       rw >= 0.0f;
  ok = ok && read_line_trimmed(fp, line, sizeof(line)) &&
       sscanf(line, "bottom_h=%f%c", &bh, &extra) == 1 && isfinite(bh) &&
       bh >= 0.0f;
  if (ok && custom == 1 && (lw <= 0.0f || rw <= 0.0f || bh <= 0.0f))
    ok = false;

  if (ok) {
    while (read_line_trimmed(fp, line, sizeof(line))) {
      if (!line[0])
        continue;
      if (SDL_strncmp(line, "hide=", 5) == 0) {
        if (sscanf(line, "hide=%d,%d,%d%c", &hl, &hr, &hb, &extra) != 3 ||
            (hl != 0 && hl != 1) || (hr != 0 && hr != 1) ||
            (hb != 0 && hb != 1)) {
          ok = false;
          break;
        }
      } else if (SDL_strncmp(line, "swap=", 5) == 0) {
        if (sscanf(line, "swap=%d%c", &swap, &extra) != 1 ||
            (swap != 0 && swap != 1)) {
          ok = false;
          break;
        }
      } else if (SDL_strncmp(line, "console=", 8) == 0) {
        if (sscanf(line, "console=%d%c", &console, &extra) != 1 ||
            (console != 0 && console != 1)) {
          ok = false;
          break;
        }
      } else {
        ok = false;
        break;
      }
    }
  }
  fclose(fp);
  if (!ok) {
    s->layout_overflow = true;
    return -1;
  }
  s->layout_custom = custom != 0;
  s->panel_left_w = lw;
  s->panel_right_w = rw;
  s->panel_bottom_h = bh;
  s->hide_left = hl != 0;
  s->hide_right = hr != 0;
  s->hide_bottom = hb != 0;
  s->swap_sides = swap != 0;
  s->show_log = console != 0;
  studio_apply_layout(s);
  return 1;
}
