#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t ui_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static bool ui_reserve(StudioGameUiBank *b, int need) {
  if (need <= b->capacity)
    return true;
  int cap = b->capacity > 0 ? b->capacity * 2 : 16;
  while (cap < need)
    cap *= 2;
  StudioUiWidget *next =
      SDL_realloc(b->items, (size_t)cap * sizeof(StudioUiWidget));
  if (!next)
    return false;
  b->items = next;
  b->capacity = cap;
  return true;
}

static void seed_default_i18n(StudioGameUiBank *b) {
  (void)mt_i18n_init(&b->i18n, "en");
  (void)mt_i18n_add(&b->i18n, (MtI18nBinding){"en", "menu.play", "Play"});
  (void)mt_i18n_add(&b->i18n, (MtI18nBinding){"tr", "menu.play", "Oyna"});
  (void)mt_i18n_add(&b->i18n,
                    (MtI18nBinding){"en", "menu.settings", "Settings"});
  (void)mt_i18n_add(&b->i18n,
                    (MtI18nBinding){"tr", "menu.settings", "Ayarlar"});
  (void)mt_i18n_add(&b->i18n, (MtI18nBinding){"en", "menu.score", "Score"});
  (void)mt_i18n_add(&b->i18n, (MtI18nBinding){"tr", "menu.score", "Puan"});
  (void)mt_i18n_add(&b->i18n,
                    (MtI18nBinding){"en", "menu.continue", "Continue"});
  (void)mt_i18n_add(&b->i18n, (MtI18nBinding){"tr", "menu.continue", "Devam"});
}

const char *studio_game_ui_resolve_text(const StudioGameUiBank *b,
                                        const char *raw_text) {
  if (!raw_text)
    return "";
  if (b && raw_text[0] == '@' && raw_text[1] != '\0')
    return mt_i18n_get(&b->i18n, raw_text + 1);
  return raw_text;
}

bool studio_game_ui_set_locale(StudioGameUiBank *b, const char *locale) {
  if (!b || !locale || !locale[0])
    return false;
  return mt_i18n_set_locale(&b->i18n, locale) == MT_SUCCESS;
}

bool studio_game_ui_set_loc(StudioGameUiBank *b, const char *locale,
                            const char *key, const char *value) {
  if (!b || !locale || !key || !value)
    return false;
  return mt_i18n_add(&b->i18n, (MtI18nBinding){locale, key, value}) ==
         MT_SUCCESS;
}

void studio_game_ui_init(StudioGameUiBank *b) {
  if (!b)
    return;
  memset(b, 0, sizeof *b);
  b->next_id = 1U;
  b->text_scale = 1.0f;
  b->format_version = 1U;
  mt_hud_bank_init(&b->bindings);
  seed_default_i18n(b);
}

void studio_game_ui_clear(StudioGameUiBank *b) {
  if (!b)
    return;
  b->count = 0;
  b->next_id = 1U;
  b->focused_id = 0U;
  b->text_scale = 1.0f;
  b->format_version = 1U;
  mt_hud_bank_clear(&b->bindings);
  seed_default_i18n(b);
}

void studio_game_ui_free(StudioGameUiBank *b) {
  if (!b)
    return;
  SDL_free(b->items);
  memset(b, 0, sizeof *b);
}

bool studio_game_ui_copy(StudioGameUiBank *dst, const StudioGameUiBank *src) {
  if (!dst || !src)
    return false;
  studio_game_ui_clear(dst);
  if (src->count > 0) {
    if (!ui_reserve(dst, src->count))
      return false;
    memcpy(dst->items, src->items, (size_t)src->count * sizeof(StudioUiWidget));
    dst->count = src->count;
  }
  dst->next_id = src->next_id;
  dst->focused_id = src->focused_id;
  dst->text_scale = src->text_scale > 0.1f ? src->text_scale : 1.0f;
  dst->i18n = src->i18n;
  dst->bindings = src->bindings;
  dst->format_version = src->format_version >= 2U ? 2U : 1U;
  return true;
}

void studio_game_ui_move(StudioGameUiBank *dst, StudioGameUiBank *src) {
  if (!dst || !src || dst == src)
    return;
  studio_game_ui_free(dst);
  *dst = *src;
  memset(src, 0, sizeof *src);
}

int studio_game_ui_find(const StudioGameUiBank *b, uint32_t id) {
  if (!b || id == 0U)
    return -1;
  for (int i = 0; i < b->count; ++i) {
    if (b->items[i].id == id)
      return i;
  }
  return -1;
}

uint32_t studio_game_ui_add(StudioGameUiBank *b, StudioUiWidget w) {
  if (!b || (int)w.kind < 0 || w.kind >= STUDIO_UI_KIND_COUNT ||
      (int)w.anchor < 0 || w.anchor >= STUDIO_ANCHOR_COUNT)
    return 0U;
  if (!ui_reserve(b, b->count + 1))
    return 0U;
  if (w.id == 0U) {
    if (b->next_id == 0U)
      b->next_id = 1U;
    w.id = b->next_id++;
  } else if (w.id >= b->next_id) {
    b->next_id = w.id + 1U;
  }
  if (!isfinite(w.w) || w.w < 1.0f)
    w.w = 120.0f;
  if (!isfinite(w.h) || w.h < 1.0f)
    w.h = 32.0f;
  if (!isfinite(w.min_value))
    w.min_value = 0.0f;
  if (!isfinite(w.max_value) || w.max_value <= w.min_value)
    w.max_value = w.min_value + 100.0f;
  if (!isfinite(w.value))
    w.value = w.min_value;
  if (!w.name[0])
    SDL_snprintf(w.name, sizeof w.name, "Widget_%u", w.id);
  b->items[b->count++] = w;
  return w.id;
}

bool studio_game_ui_remove(StudioGameUiBank *b, uint32_t id) {
  const int idx = studio_game_ui_find(b, id);
  if (idx < 0)
    return false;
  (void)mt_hud_bank_remove_widget(&b->bindings, id);
  if (idx + 1 < b->count) {
    memmove(&b->items[idx], &b->items[idx + 1],
            (size_t)(b->count - idx - 1) * sizeof(StudioUiWidget));
  }
  b->count--;
  if (b->focused_id == id)
    b->focused_id = 0U;
  return true;
}

static MtRect place_anchored(MtRect parent, const StudioUiWidget *w, float ts) {
  if (w->anchor == STUDIO_ANCHOR_STRETCH) {
    const float x =
        SDL_clamp(parent.x + w->x, parent.x, parent.x + parent.width - 1.0f);
    const float y =
        SDL_clamp(parent.y + w->y, parent.y, parent.y + parent.height - 1.0f);
    const float max_w = fmaxf(1.0f, parent.x + parent.width - x);
    const float max_h = fmaxf(1.0f, parent.y + parent.height - y);
    const float rw = fminf(fmaxf(1.0f, parent.width - 2.0f * w->x), max_w);
    const float rh = fminf(fmaxf(1.0f, parent.height - 2.0f * w->y), max_h);
    return (MtRect){x, y, rw, rh};
  }
  const bool scale_text = ts > 1.01f && (w->kind == STUDIO_UI_BUTTON ||
                                         w->kind == STUDIO_UI_LABEL ||
                                         w->kind == STUDIO_UI_PROGRESS);
  float ew = scale_text ? w->w * ts : w->w;
  float eh = scale_text ? w->h * ts : w->h;
  if (ew > parent.width && parent.width > 1.0f)
    ew = parent.width;
  if (eh > parent.height && parent.height > 1.0f)
    eh = parent.height;
  float ax = 0.0f;
  float ay = 0.0f;
  const int col = (int)w->anchor % 3;
  const int row = (int)w->anchor / 3;
  if (col == 1)
    ax = 0.5f;
  else if (col == 2)
    ax = 1.0f;
  if (row == 1)
    ay = 0.5f;
  else if (row == 2)
    ay = 1.0f;
  float x = parent.x + ax * (parent.width - ew) + w->x;
  float y = parent.y + ay * (parent.height - eh) + w->y;
  if (x + ew > parent.x + parent.width)
    x = parent.x + parent.width - ew;
  if (x < parent.x)
    x = parent.x;
  if (y + eh > parent.y + parent.height)
    y = parent.y + parent.height - eh;
  if (y < parent.y)
    y = parent.y;
  return (MtRect){x, y, ew, eh};
}

static bool widget_scales_text(const StudioUiWidget *w, float ts) {
  return ts > 1.01f &&
         (w->kind == STUDIO_UI_BUTTON || w->kind == STUDIO_UI_LABEL ||
          w->kind == STUDIO_UI_PROGRESS);
}

void studio_game_ui_solve_layout(StudioGameUiBank *b, float vw, float vh) {
  if (!b || vw <= 0.0f || vh <= 0.0f)
    return;
  const float ts =
      SDL_clamp(b->text_scale > 0.1f ? b->text_scale : 1.0f, 0.75f, 2.0f);
  const MtRect root = {0.0f, 0.0f, vw, vh};
  /* Pass 1: top-level widgets */
  for (int i = 0; i < b->count; ++i) {
    if (b->items[i].parent_id == 0U)
      b->items[i].computed = place_anchored(root, &b->items[i], ts);
  }
  /* Pass 2: H/V container children laid out with viewport clamping */
  for (int pi = 0; pi < b->count; ++pi) {
    const StudioUiWidget *p = &b->items[pi];
    if (p->kind != STUDIO_UI_CONTAINER_H && p->kind != STUDIO_UI_CONTAINER_V)
      continue;
    const bool horiz = p->kind == STUDIO_UI_CONTAINER_H;
    int vis_count = 0;
    float sum_main = 0.0f;
    for (int i = 0; i < b->count; ++i) {
      const StudioUiWidget *c = &b->items[i];
      if (c->parent_id != p->id || !c->visible)
        continue;
      const float sc = widget_scales_text(c, ts) ? ts : 1.0f;
      sum_main += (horiz ? c->w : c->h) * sc;
      ++vis_count;
    }
    if (vis_count == 0)
      continue;
    const float avail_main =
        fmaxf(1.0f, horiz ? fminf(p->computed.width, vw - p->computed.x)
                          : (vh - p->computed.y));
    float gap = 8.0f;
    float total_main = sum_main + (float)(vis_count - 1) * gap;
    float fit_scale = 1.0f;
    if (total_main > avail_main) {
      gap = vis_count > 1 ? fmaxf(0.0f, fminf(4.0f, (avail_main - sum_main) /
                                                        (float)(vis_count - 1)))
                          : 0.0f;
      const float budget =
          fmaxf(1.0f, avail_main - (float)(vis_count - 1) * gap);
      if (sum_main > budget && sum_main > 0.001f)
        fit_scale = budget / sum_main;
    }
    float offset = 0.0f;
    for (int i = 0; i < b->count; ++i) {
      StudioUiWidget *c = &b->items[i];
      if (c->parent_id != p->id)
        continue;
      if (!c->visible) {
        c->computed = (MtRect){p->computed.x, p->computed.y, c->w, c->h};
        continue;
      }
      const float sc = widget_scales_text(c, ts) ? ts : 1.0f;
      if (horiz) {
        const float cw = fmaxf(1.0f, c->w * sc * fit_scale);
        const float ch =
            fmaxf(1.0f, fminf(c->h * sc, fmaxf(1.0f, vh - p->computed.y)));
        const float cx =
            SDL_clamp(p->computed.x + offset, 0.0f, fmaxf(0.0f, vw - cw));
        const float cy = SDL_clamp(p->computed.y, 0.0f, fmaxf(0.0f, vh - ch));
        c->computed = (MtRect){cx, cy, cw, ch};
        offset += cw + gap;
      } else {
        const float cw =
            fmaxf(1.0f, fminf(c->w * sc,
                              fminf(p->computed.width, vw - p->computed.x)));
        const float ch = fmaxf(1.0f, c->h * sc * fit_scale);
        const float cx = SDL_clamp(p->computed.x, 0.0f, fmaxf(0.0f, vw - cw));
        const float cy =
            SDL_clamp(p->computed.y + offset, 0.0f, fmaxf(0.0f, vh - ch));
        c->computed = (MtRect){cx, cy, cw, ch};
        offset += ch + gap;
      }
    }
  }
  /* Pass 3: non-container child widgets */
  for (int i = 0; i < b->count; ++i) {
    if (b->items[i].parent_id == 0U)
      continue;
    const int pidx = studio_game_ui_find(b, b->items[i].parent_id);
    if (pidx < 0) {
      b->items[i].computed = place_anchored(root, &b->items[i], ts);
      continue;
    }
    const StudioUiWidget *p = &b->items[pidx];
    if (p->kind != STUDIO_UI_CONTAINER_H && p->kind != STUDIO_UI_CONTAINER_V)
      b->items[i].computed = place_anchored(p->computed, &b->items[i], ts);
  }
}

bool studio_game_ui_has_focusable(const StudioGameUiBank *b) {
  if (!b)
    return false;
  for (int i = 0; i < b->count; ++i) {
    if (b->items[i].visible && b->items[i].focusable)
      return true;
  }
  return false;
}

int studio_game_ui_check_layout_overflow(const StudioGameUiBank *b, float vw,
                                         float vh) {
  if (!b || vw <= 0.0f || vh <= 0.0f)
    return 0;
  int overflows = 0;
  for (int i = 0; i < b->count; ++i) {
    const StudioUiWidget *w = &b->items[i];
    if (!w->visible)
      continue;
    const MtRect r = w->computed;
    if (!isfinite(r.x) || !isfinite(r.y) || !isfinite(r.width) ||
        !isfinite(r.height) || r.width <= 0.0f || r.height <= 0.0f ||
        r.x < -0.5f || r.y < -0.5f || r.x + r.width > vw + 0.5f ||
        r.y + r.height > vh + 0.5f) {
      ++overflows;
    }
    if (!w->focusable)
      continue;
    for (int j = i + 1; j < b->count; ++j) {
      const StudioUiWidget *o = &b->items[j];
      if (!o->visible || !o->focusable || o->parent_id != w->parent_id)
        continue;
      const MtRect q = o->computed;
      const bool ox = r.x + r.width > q.x + 0.5f && q.x + q.width > r.x + 0.5f;
      const bool oy =
          r.y + r.height > q.y + 0.5f && q.y + q.height > r.y + 0.5f;
      if (ox && oy)
        ++overflows;
    }
  }
  return overflows;
}

uint32_t studio_game_ui_focus_step(StudioGameUiBank *b, int delta) {
  if (!b || b->count <= 0)
    return 0U;
  int focus_indices[128];
  int fn = 0;
  int cur = -1;
  for (int i = 0; i < b->count && fn < 128; ++i) {
    if (b->items[i].visible && b->items[i].focusable) {
      if (b->items[i].id == b->focused_id)
        cur = fn;
      focus_indices[fn++] = i;
    }
  }
  if (fn == 0) {
    b->focused_id = 0U;
    return 0U;
  }
  int next = 0;
  if (cur < 0) {
    next = delta < 0 ? fn - 1 : 0;
  } else {
    next = (cur + delta) % fn;
    if (next < 0)
      next += fn;
  }
  b->focused_id = b->items[focus_indices[next]].id;
  return b->focused_id;
}

const char *studio_game_ui_activate_focused(const StudioGameUiBank *b) {
  const int idx = studio_game_ui_find(b, b ? b->focused_id : 0U);
  if (idx < 0 || !b->items[idx].visible || !b->items[idx].focusable)
    return NULL;
  return b->items[idx].action[0] ? b->items[idx].action : b->items[idx].name;
}

uint32_t studio_game_ui_hit_test(const StudioGameUiBank *b, MtRect viewport,
                                 MtVec2 mouse_px) {
  if (!b || b->count <= 0)
    return 0U;
  for (int i = b->count - 1; i >= 0; --i) {
    const StudioUiWidget *w = &b->items[i];
    if (!w->visible || !w->focusable)
      continue;
    const float rx = viewport.x + w->computed.x;
    const float ry = viewport.y + w->computed.y;
    if (mouse_px.x >= rx && mouse_px.x <= rx + w->computed.width &&
        mouse_px.y >= ry && mouse_px.y <= ry + w->computed.height)
      return w->id;
  }
  return 0U;
}

const char *studio_ui_anchor_name(StudioUiAnchor anchor) {
  static const char *const kNames[STUDIO_ANCHOR_COUNT] = {
      "TopLeft",  "TopCenter", "TopRight",  "MidLeft",  "Center",
      "MidRight", "BotLeft",   "BotCenter", "BotRight", "Stretch"};
  if ((int)anchor < 0 || anchor >= STUDIO_ANCHOR_COUNT)
    return "TopLeft";
  return kNames[anchor];
}

static const char *game_ui_resolve_hook(void *ud, const char *raw) {
  return studio_game_ui_resolve_text((const StudioGameUiBank *)ud, raw);
}

static void game_ui_apply_eval(const MtHudEvalOut *eval, void *ud) {
  StudioGameUiBank *b = (StudioGameUiBank *)ud;
  if (!b || !eval || !eval->ok)
    return;
  const int idx = studio_game_ui_find(b, eval->widget_id);
  if (idx < 0)
    return;
  StudioUiWidget *w = &b->items[idx];
  if (eval->kind == MT_HUD_BIND_TEXT) {
    SDL_strlcpy(w->text, eval->text, sizeof w->text);
  } else if (eval->kind == MT_HUD_BIND_BAR) {
    w->min_value = eval->bar_min;
    w->max_value = eval->bar_max;
    w->value = eval->bar_value;
  } else if (eval->kind == MT_HUD_BIND_VISIBLE) {
    w->visible = eval->visible;
  }
}

size_t studio_game_ui_eval_bindings(StudioGameUiBank *b,
                                    const MtVarStore *vars) {
  if (!b)
    return 0U;
  /* Upgrade any legacy bind:<var> actions in memory without touching disk. */
  for (int i = 0; i < b->count; ++i) {
    const StudioUiWidget *w = &b->items[i];
    if (SDL_strncmp(w->action, "bind:", 5) != 0)
      continue;
    const bool has_text =
        mt_hud_bank_find(&b->bindings, w->id, MT_HUD_BIND_TEXT) != NULL;
    const bool has_bar =
        w->kind != STUDIO_UI_PROGRESS ||
        mt_hud_bank_find(&b->bindings, w->id, MT_HUD_BIND_BAR) != NULL;
    if (!has_text || !has_bar) {
      const MtHudLegacySpec spec = {
          .widget_id = w->id,
          .widget_kind = w->kind == STUDIO_UI_PROGRESS ? MT_HUD_LEGACY_BAR
                                                       : MT_HUD_LEGACY_LABEL,
          .action = w->action,
          .fallback_label = w->text,
          .bar_range = {.min_value = w->min_value, .max_value = w->max_value}};
      (void)mt_hud_bank_upgrade_legacy(&b->bindings, spec, vars);
    }
  }
  if (vars)
    (void)mt_hud_bank_resolve_ids(&b->bindings, vars);
  const MtHudEvalHooks hooks = {.resolve_text = game_ui_resolve_hook,
                                .user_data = b};
  return mt_hud_bank_eval_all(&b->bindings, vars, &hooks, game_ui_apply_eval,
                              b);
}

uint64_t studio_game_ui_hash(const StudioGameUiBank *b, uint64_t seed) {
  if (!b)
    return seed;
  uint64_t h = ui_fnv(seed, &b->count, sizeof(b->count));
  h = ui_fnv(h, &b->text_scale, sizeof(b->text_scale));
  h = ui_fnv(h, b->i18n.active_locale, strlen(b->i18n.active_locale));
  h = ui_fnv(h, &b->i18n.count, sizeof(b->i18n.count));
  for (size_t e = 0; e < b->i18n.count && e < MT_I18N_MAX_ENTRIES; ++e) {
    const MtI18nEntry *en = &b->i18n.entries[e];
    h = ui_fnv(h, en->locale, strlen(en->locale));
    h = ui_fnv(h, en->key, strlen(en->key));
    h = ui_fnv(h, en->value, strlen(en->value));
  }
  for (int i = 0; i < b->count; ++i) {
    const StudioUiWidget *w = &b->items[i];
    h = ui_fnv(h, &w->id, sizeof(w->id));
    h = ui_fnv(h, &w->parent_id, sizeof(w->parent_id));
    h = ui_fnv(h, &w->kind, sizeof(w->kind));
    h = ui_fnv(h, &w->anchor, sizeof(w->anchor));
    h = ui_fnv(h, &w->x, sizeof(w->x));
    h = ui_fnv(h, &w->y, sizeof(w->y));
    h = ui_fnv(h, &w->w, sizeof(w->w));
    h = ui_fnv(h, &w->h, sizeof(w->h));
    h = ui_fnv(h, &w->value, sizeof(w->value));
    h = ui_fnv(h, &w->min_value, sizeof(w->min_value));
    h = ui_fnv(h, &w->max_value, sizeof(w->max_value));
    h = ui_fnv(h, &w->bg_hex, sizeof(w->bg_hex));
    h = ui_fnv(h, &w->fg_hex, sizeof(w->fg_hex));
    h = ui_fnv(h, &w->visible, sizeof(w->visible));
    h = ui_fnv(h, &w->focusable, sizeof(w->focusable));
    h = ui_fnv(h, w->name, strlen(w->name));
    h = ui_fnv(h, w->text, strlen(w->text));
    h = ui_fnv(h, w->action, strlen(w->action));
  }
  h = mt_hud_bank_hash(&b->bindings, h);
  return h;
}

bool studio_game_ui_write_fp(const StudioGameUiBank *b, FILE *fp) {
  if (!b || !fp)
    return false;
  const char *loc = b->i18n.active_locale[0] ? b->i18n.active_locale : "en";
  const float ts =
      SDL_clamp(b->text_scale > 0.1f ? b->text_scale : 1.0f, 0.75f, 2.0f);
  const bool use_v2 = b->bindings.count > 0U || b->format_version >= 2U;
  bool ok = fprintf(fp, "%s\ncount=%d\nlocale=%s\ntext_scale=%.2f\n",
                    use_v2 ? "mathot-ui-v2" : "mathot-ui-v1", b->count, loc,
                    (double)ts) >= 0;
  for (size_t e = 0; ok && e < b->i18n.count && e < MT_I18N_MAX_ENTRIES; ++e) {
    const MtI18nEntry *en = &b->i18n.entries[e];
    ok = fprintf(fp, "loc=%s|%s|%s\n", en->locale, en->key, en->value) >= 0;
  }
  for (int i = 0; ok && i < b->count; ++i) {
    const StudioUiWidget *w = &b->items[i];
    ok = fprintf(fp,
                 "widget=%u|%u|%d|%d|%.2f|%.2f|%.2f|%.2f|%.2f|%.2f|%06X|%06X|"
                 "%d|%d|%s|%s|%s\n",
                 w->id, w->parent_id, (int)w->kind, (int)w->anchor,
                 (double)w->x, (double)w->y, (double)w->w, (double)w->h,
                 (double)w->value, (double)w->max_value, w->bg_hex & 0xFFFFFFU,
                 w->fg_hex & 0xFFFFFFU, w->visible ? 1 : 0,
                 w->focusable ? 1 : 0, w->name, w->action, w->text) >= 0;
  }
  for (size_t bi = 0U; ok && use_v2 && bi < b->bindings.count; ++bi) {
    char bbuf[384];
    if (mt_hud_format_binding(
            &b->bindings.items[bi],
            (MtHudTextOut){.buf = bbuf, .cap = sizeof(bbuf)}) != MT_SUCCESS) {
      ok = false;
      break;
    }
    ok = fprintf(fp, "%s\n", bbuf) >= 0;
  }
  return ok;
}

bool studio_game_ui_save(const StudioGameUiBank *b, const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return false;
  char dst[1100], tmp[1120];
  if (SDL_snprintf(dst, sizeof dst, "%s.ui", scene_path) >= (int)sizeof dst ||
      SDL_snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = studio_game_ui_write_fp(b, fp);
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, dst)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

static bool split_field(const char **p, char *out, size_t cap, bool last) {
  if (!p || !*p)
    return false;
  const char *s = *p;
  const char *end = last ? strpbrk(s, "\r\n") : strchr(s, '|');
  if (!end) {
    if (!last)
      return false;
    end = s + strlen(s);
  }
  const size_t n = (size_t)(end - s);
  if (n >= cap)
    return false;
  memcpy(out, s, n);
  out[n] = '\0';
  *p = last ? end : end + 1;
  return true;
}

static bool ui_only_ws(const char *p) {
  if (!p)
    return false;
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
    ++p;
  return *p == '\0';
}

static bool ui_parse_u32(const char *tok, uint32_t *out) {
  int nread = 0;
  return tok[0] >= '0' && tok[0] <= '9' &&
         sscanf(tok, "%u%n", out, &nread) == 1 && ui_only_ws(tok + nread);
}

static bool ui_parse_int(const char *tok, int *out) {
  int nread = 0;
  return sscanf(tok, "%d%n", out, &nread) == 1 && ui_only_ws(tok + nread);
}

static bool ui_parse_float(const char *tok, float *out) {
  int nread = 0;
  return sscanf(tok, "%f%n", out, &nread) == 1 && ui_only_ws(tok + nread) &&
         isfinite(*out);
}

static bool ui_parse_hex(const char *tok, unsigned *out) {
  int nread = 0;
  return tok[0] != '\0' && sscanf(tok, "%X%n", out, &nread) == 1 &&
         ui_only_ws(tok + nread) && *out <= 0xFFFFFFU;
}

int studio_game_ui_load(StudioGameUiBank *b, const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.ui", scene_path) >= (int)sizeof src)
    return -1;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(src, &info))
    return 0;
  if (info.type != SDL_PATHTYPE_FILE || info.size == 0 ||
      info.size > 1024 * 1024)
    return -1;
  size_t raw_len = 0U;
  char *raw = SDL_LoadFile(src, &raw_len);
  if (!raw || raw_len == 0U || memchr(raw, '\0', raw_len) != NULL) {
    SDL_free(raw);
    return -1;
  }
  size_t pos = 0U;
  size_t line_len = 0U;
  while (pos + line_len < raw_len && raw[pos + line_len] != '\n')
    ++line_len;
  if (line_len >= 511U) {
    SDL_free(raw);
    return -1;
  }
  char line[512];
  memcpy(line, raw + pos, line_len);
  line[line_len] = '\0';
  pos += line_len + (pos + line_len < raw_len ? 1U : 0U);

  uint32_t file_ver = 0U;
  if (strncmp(line, "mathot-ui-v1", 12) == 0 && ui_only_ws(line + 12)) {
    file_ver = 1U;
  } else if (strncmp(line, "mathot-ui-v2", 12) == 0 && ui_only_ws(line + 12)) {
    file_ver = 2U;
  } else {
    SDL_free(raw);
    return -1;
  }
  StudioGameUiBank parsed;
  studio_game_ui_init(&parsed);
  parsed.format_version = file_ver;
  bool ok = true;
  bool has_count = false;
  int declared_count = 0;
  while (ok && pos < raw_len) {
    line_len = 0U;
    while (pos + line_len < raw_len && raw[pos + line_len] != '\n')
      ++line_len;
    if (line_len >= 511U) {
      ok = false;
      break;
    }
    memcpy(line, raw + pos, line_len);
    line[line_len] = '\0';
    pos += line_len + (pos + line_len < raw_len ? 1U : 0U);
    if (line[0] == '\0' || line[0] == '\n' || line[0] == '\r' || line[0] == '#')
      continue;
    if (strncmp(line, "count=", 6) == 0) {
      int cnt = -1;
      if (has_count || !ui_parse_int(line + 6, &cnt) || cnt < 0 || cnt > 4096)
        ok = false;
      else {
        has_count = true;
        declared_count = cnt;
      }
      continue;
    }
    if (strncmp(line, "locale=", 7) == 0) {
      char lbuf[MT_I18N_LOCALE_MAX];
      const char *p = line + 7;
      if (!split_field(&p, lbuf, sizeof lbuf, true) || !lbuf[0] ||
          !studio_game_ui_set_locale(&parsed, lbuf))
        ok = false;
      continue;
    }
    if (strncmp(line, "text_scale=", 11) == 0) {
      float ts = 1.0f;
      if (!ui_parse_float(line + 11, &ts) || ts < 0.75f || ts > 2.0f)
        ok = false;
      else
        parsed.text_scale = ts;
      continue;
    }
    if (strncmp(line, "loc=", 4) == 0) {
      const char *p = line + 4;
      char lbuf[MT_I18N_LOCALE_MAX];
      char kbuf[MT_I18N_KEY_MAX];
      char vbuf[MT_I18N_VALUE_MAX];
      if (!split_field(&p, lbuf, sizeof lbuf, false) ||
          !split_field(&p, kbuf, sizeof kbuf, false) ||
          !split_field(&p, vbuf, sizeof vbuf, true) ||
          !studio_game_ui_set_loc(&parsed, lbuf, kbuf, vbuf))
        ok = false;
      continue;
    }
    if (strncmp(line, "widget=", 7) == 0) {
      const char *p = line + 7;
      char tok[96];
      StudioUiWidget w = {0};
      int kind = 0, anchor = 0, vis = 1, foc = 0;
      unsigned bg = 0, fg = 0;
      if (!split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_u32(tok, &w.id) || w.id == 0U ||
          studio_game_ui_find(&parsed, w.id) >= 0 ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_u32(tok, &w.parent_id) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_int(tok, &kind) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_int(tok, &anchor) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_float(tok, &w.x) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_float(tok, &w.y) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_float(tok, &w.w) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_float(tok, &w.h) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_float(tok, &w.value) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_float(tok, &w.max_value) ||
          !split_field(&p, tok, sizeof tok, false) || !ui_parse_hex(tok, &bg) ||
          !split_field(&p, tok, sizeof tok, false) || !ui_parse_hex(tok, &fg) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_int(tok, &vis) ||
          !split_field(&p, tok, sizeof tok, false) ||
          !ui_parse_int(tok, &foc) ||
          !split_field(&p, w.name, sizeof w.name, false) ||
          !split_field(&p, w.action, sizeof w.action, false) ||
          !split_field(&p, w.text, sizeof w.text, true) || kind < 0 ||
          kind >= STUDIO_UI_KIND_COUNT || anchor < 0 ||
          anchor >= STUDIO_ANCHOR_COUNT || w.w <= 0.0f || w.h <= 0.0f ||
          w.max_value <= 0.0f || (vis != 0 && vis != 1) ||
          (foc != 0 && foc != 1)) {
        ok = false;
        break;
      }
      w.kind = (StudioUiWidgetKind)kind;
      w.anchor = (StudioUiAnchor)anchor;
      w.bg_hex = bg;
      w.fg_hex = fg;
      w.visible = vis != 0;
      w.focusable = foc != 0;
      if (studio_game_ui_add(&parsed, w) == 0U)
        ok = false;
    } else if (file_ver >= 2U && strncmp(line, "bind=", 5) == 0) {
      MtHudBinding bind = {0};
      if (mt_hud_parse_binding(line, &bind) != MT_SUCCESS ||
          mt_hud_bank_set(&parsed.bindings, &bind) != MT_SUCCESS)
        ok = false;
    } else {
      ok = false;
    }
  }
  SDL_free(raw);
  if (ok && file_ver >= 2U) {
    for (size_t bi = 0U; bi < parsed.bindings.count; ++bi) {
      if (studio_game_ui_find(&parsed, parsed.bindings.items[bi].widget_id) < 0)
        ok = false;
    }
  }
  if (ok) {
    /* In-memory UI v1 bind:score / bind:<var> upgrade without writing disk. */
    for (int i = 0; ok && i < parsed.count; ++i) {
      const StudioUiWidget *w = &parsed.items[i];
      if (SDL_strncmp(w->action, "bind:", 5) != 0)
        continue;
      const bool has_text =
          mt_hud_bank_find(&parsed.bindings, w->id, MT_HUD_BIND_TEXT) != NULL;
      const bool has_bar =
          w->kind != STUDIO_UI_PROGRESS ||
          mt_hud_bank_find(&parsed.bindings, w->id, MT_HUD_BIND_BAR) != NULL;
      if (!has_text || !has_bar) {
        const MtHudLegacySpec spec = {
            .widget_id = w->id,
            .widget_kind = w->kind == STUDIO_UI_PROGRESS ? MT_HUD_LEGACY_BAR
                                                         : MT_HUD_LEGACY_LABEL,
            .action = w->action,
            .fallback_label = w->text,
            .bar_range = {.min_value = w->min_value,
                          .max_value = w->max_value}};
        if (mt_hud_bank_upgrade_legacy(&parsed.bindings, spec, NULL) !=
            MT_SUCCESS)
          ok = false;
      }
    }
  }
  if (!ok || (has_count && parsed.count != declared_count)) {
    studio_game_ui_free(&parsed);
    return -1;
  }
  studio_game_ui_move(b, &parsed);
  return 1;
}
