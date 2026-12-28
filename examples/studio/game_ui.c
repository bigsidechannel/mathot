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

void studio_game_ui_init(StudioGameUiBank *b) {
  if (!b)
    return;
  memset(b, 0, sizeof *b);
  b->next_id = 1U;
}

void studio_game_ui_clear(StudioGameUiBank *b) {
  if (!b)
    return;
  b->count = 0;
  b->next_id = 1U;
  b->focused_id = 0U;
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
  if (!isfinite(w.max_value) || w.max_value <= 0.0f)
    w.max_value = 100.0f;
  if (!isfinite(w.value))
    w.value = 0.0f;
  if (!w.name[0])
    SDL_snprintf(w.name, sizeof w.name, "Widget_%u", w.id);
  b->items[b->count++] = w;
  return w.id;
}

bool studio_game_ui_remove(StudioGameUiBank *b, uint32_t id) {
  const int idx = studio_game_ui_find(b, id);
  if (idx < 0)
    return false;
  if (idx + 1 < b->count) {
    memmove(&b->items[idx], &b->items[idx + 1],
            (size_t)(b->count - idx - 1) * sizeof(StudioUiWidget));
  }
  b->count--;
  if (b->focused_id == id)
    b->focused_id = 0U;
  return true;
}

static MtRect place_anchored(MtRect parent, const StudioUiWidget *w) {
  if (w->anchor == STUDIO_ANCHOR_STRETCH) {
    return (MtRect){
        parent.x + w->x, parent.y + w->y,
        parent.width - 2.0f * w->x > 1.0f ? parent.width - 2.0f * w->x : 1.0f,
        parent.height - 2.0f * w->y > 1.0f ? parent.height - 2.0f * w->y
                                           : 1.0f};
  }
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
  const float x = parent.x + ax * (parent.width - w->w) + w->x;
  const float y = parent.y + ay * (parent.height - w->h) + w->y;
  return (MtRect){x, y, w->w, w->h};
}

void studio_game_ui_solve_layout(StudioGameUiBank *b, float vw, float vh) {
  if (!b || vw <= 0.0f || vh <= 0.0f)
    return;
  const MtRect root = {0.0f, 0.0f, vw, vh};
  /* Pass 1: top-level widgets */
  for (int i = 0; i < b->count; ++i) {
    if (b->items[i].parent_id == 0U)
      b->items[i].computed = place_anchored(root, &b->items[i]);
  }
  /* Pass 2: child widgets (respecting H/V containers) */
  for (int i = 0; i < b->count; ++i) {
    if (b->items[i].parent_id == 0U)
      continue;
    const int pidx = studio_game_ui_find(b, b->items[i].parent_id);
    if (pidx < 0) {
      b->items[i].computed = place_anchored(root, &b->items[i]);
      continue;
    }
    const StudioUiWidget *p = &b->items[pidx];
    if (p->kind == STUDIO_UI_CONTAINER_H || p->kind == STUDIO_UI_CONTAINER_V) {
      float offset = 0.0f;
      const float gap = 8.0f;
      for (int j = 0; j < i; ++j) {
        if (b->items[j].parent_id == p->id && b->items[j].visible) {
          offset += (p->kind == STUDIO_UI_CONTAINER_H ? b->items[j].w
                                                      : b->items[j].h) +
                    gap;
        }
      }
      if (p->kind == STUDIO_UI_CONTAINER_H) {
        b->items[i].computed = (MtRect){p->computed.x + offset, p->computed.y,
                                        b->items[i].w, b->items[i].h};
      } else {
        b->items[i].computed = (MtRect){p->computed.x, p->computed.y + offset,
                                        b->items[i].w, b->items[i].h};
      }
    } else {
      b->items[i].computed = place_anchored(p->computed, &b->items[i]);
    }
  }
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

uint64_t studio_game_ui_hash(const StudioGameUiBank *b, uint64_t seed) {
  if (!b)
    return seed;
  uint64_t h = ui_fnv(seed, &b->count, sizeof(b->count));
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
    h = ui_fnv(h, &w->max_value, sizeof(w->max_value));
    h = ui_fnv(h, &w->bg_hex, sizeof(w->bg_hex));
    h = ui_fnv(h, &w->fg_hex, sizeof(w->fg_hex));
    h = ui_fnv(h, &w->visible, sizeof(w->visible));
    h = ui_fnv(h, &w->focusable, sizeof(w->focusable));
    h = ui_fnv(h, w->name, strlen(w->name));
    h = ui_fnv(h, w->text, strlen(w->text));
    h = ui_fnv(h, w->action, strlen(w->action));
  }
  return h;
}

bool studio_game_ui_write_fp(const StudioGameUiBank *b, FILE *fp) {
  if (!b || !fp)
    return false;
  bool ok = fprintf(fp, "mathot-ui-v1\ncount=%d\n", b->count) >= 0;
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

int studio_game_ui_load(StudioGameUiBank *b, const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.ui", scene_path) >= (int)sizeof src)
    return -1;
  FILE *fp = fopen(src, "rb");
  if (!fp)
    return 0;
  char line[512];
  if (!fgets(line, sizeof line, fp) || strncmp(line, "mathot-ui-v1", 12) != 0 ||
      (line[12] != '\n' && line[12] != '\r' && line[12] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioGameUiBank parsed;
  studio_game_ui_init(&parsed);
  bool ok = true;
  while (ok && fgets(line, sizeof line, fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '#')
      continue;
    if (strncmp(line, "count=", 6) == 0)
      continue;
    if (strncmp(line, "widget=", 7) == 0) {
      const char *p = line + 7;
      char tok[96];
      StudioUiWidget w = {0};
      int kind = 0, anchor = 0, vis = 1, foc = 0;
      unsigned bg = 0, fg = 0;
      if (!split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%u", &w.id) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%u", &w.parent_id) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%d", &kind) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%d", &anchor) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%f", &w.x) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%f", &w.y) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%f", &w.w) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%f", &w.h) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%f", &w.value) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%f", &w.max_value) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%X", &bg) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%X", &fg) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%d", &vis) != 1 ||
          !split_field(&p, tok, sizeof tok, false) ||
          sscanf(tok, "%d", &foc) != 1 ||
          !split_field(&p, w.name, sizeof w.name, false) ||
          !split_field(&p, w.action, sizeof w.action, false) ||
          !split_field(&p, w.text, sizeof w.text, true)) {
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
    } else {
      ok = false;
    }
  }
  fclose(fp);
  if (!ok) {
    studio_game_ui_free(&parsed);
    return -1;
  }
  studio_game_ui_move(b, &parsed);
  return 1;
}
