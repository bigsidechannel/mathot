#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint64_t fsm_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

void studio_fsm_init(StudioFsmBank *b) {
  if (b)
    memset(b, 0, sizeof *b);
}

void studio_fsm_clear(StudioFsmBank *b) {
  if (b)
    b->count = 0;
}

void studio_fsm_free(StudioFsmBank *b) {
  if (!b)
    return;
  SDL_free(b->items);
  memset(b, 0, sizeof *b);
}

bool studio_fsm_copy(StudioFsmBank *dst, const StudioFsmBank *src) {
  if (!dst || !src)
    return false;
  if (dst == src)
    return true;
  studio_fsm_clear(dst);
  if (src->count <= 0)
    return true;
  if (src->count > dst->capacity) {
    StudioNodeFsm *next =
        SDL_realloc(dst->items, (size_t)src->count * sizeof(StudioNodeFsm));
    if (!next)
      return false;
    dst->items = next;
    dst->capacity = src->count;
  }
  memcpy(dst->items, src->items, (size_t)src->count * sizeof(StudioNodeFsm));
  dst->count = src->count;
  return true;
}

static int fsm_find(const StudioFsmBank *b, uint32_t node_id) {
  if (!b || node_id == 0U)
    return -1;
  for (int i = 0; i < b->count; ++i) {
    if (b->items[i].node_id == node_id)
      return i;
  }
  return -1;
}

int studio_fsm_get_or_add(StudioFsmBank *b, uint32_t node_id,
                          const char *initial_state) {
  if (!b || node_id == 0U || !initial_state || !initial_state[0])
    return -1;
  const int existing = fsm_find(b, node_id);
  if (existing >= 0)
    return existing;
  if (b->count >= b->capacity) {
    int cap = b->capacity > 0 ? b->capacity * 2 : 8;
    StudioNodeFsm *next =
        SDL_realloc(b->items, (size_t)cap * sizeof(StudioNodeFsm));
    if (!next)
      return -1;
    b->items = next;
    b->capacity = cap;
  }
  StudioNodeFsm *f = &b->items[b->count];
  memset(f, 0, sizeof *f);
  f->node_id = node_id;
  SDL_strlcpy(f->initial_state, initial_state, sizeof f->initial_state);
  SDL_strlcpy(f->current_state, initial_state, sizeof f->current_state);
  return b->count++;
}

bool studio_fsm_add_transition(StudioFsmBank *b, uint32_t node_id,
                               const char *from_state, const char *event_name,
                               const char *to_state) {
  const int idx = fsm_find(b, node_id);
  if (idx < 0 || !from_state || !event_name || !to_state || !from_state[0] ||
      !event_name[0] || !to_state[0])
    return false;
  StudioNodeFsm *f = &b->items[idx];
  if (f->transition_count >= 16)
    return false;
  StudioFsmTransition *t = &f->transitions[f->transition_count++];
  SDL_strlcpy(t->from_state, from_state, sizeof t->from_state);
  SDL_strlcpy(t->event_name, event_name, sizeof t->event_name);
  SDL_strlcpy(t->to_state, to_state, sizeof t->to_state);
  return true;
}

bool studio_fsm_trigger(StudioFsmBank *b, uint32_t node_id,
                        const char *event_name) {
  const int idx = fsm_find(b, node_id);
  if (idx < 0 || !event_name || !event_name[0])
    return false;
  StudioNodeFsm *f = &b->items[idx];
  for (int i = 0; i < f->transition_count; ++i) {
    const StudioFsmTransition *t = &f->transitions[i];
    if ((strcmp(t->from_state, "*") == 0 ||
         strcmp(t->from_state, f->current_state) == 0) &&
        strcmp(t->event_name, event_name) == 0) {
      SDL_strlcpy(f->current_state, t->to_state, sizeof f->current_state);
      return true;
    }
  }
  return false;
}

const char *studio_fsm_state(const StudioFsmBank *b, uint32_t node_id) {
  const int idx = fsm_find(b, node_id);
  return idx >= 0 ? b->items[idx].current_state : NULL;
}

uint64_t studio_fsm_hash(const StudioFsmBank *b, uint64_t seed) {
  if (!b)
    return seed;
  uint64_t h = fsm_fnv(seed, &b->count, sizeof b->count);
  for (int i = 0; i < b->count; ++i)
    h = fsm_fnv(h, &b->items[i], sizeof b->items[i]);
  return h;
}

bool studio_fsm_write_fp(const StudioFsmBank *b, FILE *fp) {
  if (!b || !fp)
    return false;
  bool ok = fprintf(fp, "mathot-fsm-v1\ncount=%d\n", b->count) >= 0;
  for (int i = 0; ok && i < b->count; ++i) {
    const StudioNodeFsm *f = &b->items[i];
    ok = fprintf(fp, "node=%u %s\n", f->node_id, f->initial_state) >= 0;
    for (int j = 0; ok && j < f->transition_count; ++j) {
      ok = fprintf(fp, "tr=%u %s %s %s\n", f->node_id,
                   f->transitions[j].from_state, f->transitions[j].event_name,
                   f->transitions[j].to_state) >= 0;
    }
  }
  return ok;
}

bool studio_fsm_save(const StudioFsmBank *b, const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return false;
  char dst[1100], tmp[1120];
  if (SDL_snprintf(dst, sizeof dst, "%s.fsm", scene_path) >= (int)sizeof dst ||
      SDL_snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = studio_fsm_write_fp(b, fp);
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

int studio_fsm_load(StudioFsmBank *b, const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.fsm", scene_path) >= (int)sizeof src)
    return -1;
  FILE *fp = fopen(src, "rb");
  if (!fp)
    return 0;
  char line[256];
  if (!fgets(line, sizeof line, fp) ||
      strncmp(line, "mathot-fsm-v1", 13) != 0 ||
      (line[13] != '\n' && line[13] != '\r' && line[13] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioFsmBank parsed;
  studio_fsm_init(&parsed);
  bool ok = true;
  while (ok && fgets(line, sizeof line, fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '#' ||
        strncmp(line, "count=", 6) == 0)
      continue;
    if (strncmp(line, "node=", 5) == 0) {
      unsigned nid = 0;
      char st[32];
      ok = sscanf(line + 5, "%u %31s", &nid, st) == 2 &&
           studio_fsm_get_or_add(&parsed, nid, st) >= 0;
    } else if (strncmp(line, "tr=", 3) == 0) {
      unsigned nid = 0;
      char fr[32], ev[32], to[32];
      ok = sscanf(line + 3, "%u %31s %31s %31s", &nid, fr, ev, to) == 4 &&
           studio_fsm_add_transition(&parsed, nid, fr, ev, to);
    } else {
      ok = false;
    }
  }
  fclose(fp);
  if (!ok) {
    studio_fsm_free(&parsed);
    return -1;
  }
  studio_fsm_free(b);
  *b = parsed;
  return 1;
}

/* ---- Timers ---- */

void studio_timers_init(StudioTimerBank *tb) {
  if (tb)
    memset(tb, 0, sizeof *tb);
}

int studio_timers_start(StudioTimerBank *tb, const char *name, float duration,
                        bool repeat) {
  if (!tb || !name || !name[0] || !isfinite(duration) || duration <= 0.0f)
    return -1;
  for (int i = 0; i < tb->count; ++i) {
    if (strcmp(tb->items[i].name, name) == 0) {
      tb->items[i].duration = duration;
      tb->items[i].elapsed = 0.0f;
      tb->items[i].repeat = repeat;
      tb->items[i].active = true;
      return i;
    }
  }
  if (tb->count >= 32)
    return -1;
  StudioTimerItem *it = &tb->items[tb->count];
  memset(it, 0, sizeof *it);
  SDL_strlcpy(it->name, name, sizeof it->name);
  it->duration = duration;
  it->repeat = repeat;
  it->active = true;
  return tb->count++;
}

int studio_timers_step(StudioTimerBank *tb, float dt) {
  if (!tb || !isfinite(dt) || dt <= 0.0f)
    return 0;
  int fired_total = 0;
  for (int i = 0; i < tb->count; ++i) {
    StudioTimerItem *it = &tb->items[i];
    if (!it->active)
      continue;
    it->elapsed += dt;
    while (it->elapsed >= it->duration) {
      it->fired_count++;
      fired_total++;
      if (it->repeat) {
        it->elapsed -= it->duration;
      } else {
        it->elapsed = it->duration;
        it->active = false;
        break;
      }
    }
  }
  return fired_total;
}

int studio_timers_fired(const StudioTimerBank *tb, const char *name) {
  if (!tb || !name)
    return 0;
  for (int i = 0; i < tb->count; ++i) {
    if (strcmp(tb->items[i].name, name) == 0)
      return tb->items[i].fired_count;
  }
  return 0;
}

/* ---- Save/Load Slots ---- */

void studio_save_slot_init(StudioSaveSlot *slot) {
  if (slot)
    memset(slot, 0, sizeof *slot);
}

bool studio_save_slot_set(StudioSaveSlot *slot, const char *key,
                          const char *value) {
  if (!slot || !key || !key[0] || !value)
    return false;
  for (int i = 0; i < slot->var_count; ++i) {
    if (strcmp(slot->vars[i].key, key) == 0) {
      SDL_strlcpy(slot->vars[i].value, value, sizeof slot->vars[i].value);
      return true;
    }
  }
  if (slot->var_count >= 32)
    return false;
  SDL_strlcpy(slot->vars[slot->var_count].key, key,
              sizeof slot->vars[slot->var_count].key);
  SDL_strlcpy(slot->vars[slot->var_count].value, value,
              sizeof slot->vars[slot->var_count].value);
  slot->var_count++;
  return true;
}

const char *studio_save_slot_get(const StudioSaveSlot *slot, const char *key) {
  if (!slot || !key)
    return NULL;
  for (int i = 0; i < slot->var_count; ++i) {
    if (strcmp(slot->vars[i].key, key) == 0)
      return slot->vars[i].value;
  }
  return NULL;
}

bool studio_save_slot_write(const StudioSaveSlot *slot, const char *file_path) {
  if (!slot || !file_path || !file_path[0])
    return false;
  char tmp[1120];
  if (SDL_snprintf(tmp, sizeof tmp, "%s.tmp", file_path) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok =
      fprintf(fp, "mathot-save-v1\nscene=%s\npos=%.3f %.3f\n",
              slot->scene_name[0] ? slot->scene_name : "default",
              (double)slot->player_pos.x, (double)slot->player_pos.y) >= 0;
  for (int i = 0; ok && i < slot->var_count; ++i)
    ok =
        fprintf(fp, "var=%s=%s\n", slot->vars[i].key, slot->vars[i].value) >= 0;
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, file_path)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

int studio_save_slot_read(StudioSaveSlot *slot, const char *file_path) {
  if (!slot || !file_path || !file_path[0])
    return -1;
  FILE *fp = fopen(file_path, "rb");
  if (!fp)
    return 0;
  char line[256];
  if (!fgets(line, sizeof line, fp) ||
      strncmp(line, "mathot-save-v1", 14) != 0 ||
      (line[14] != '\n' && line[14] != '\r' && line[14] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioSaveSlot parsed;
  studio_save_slot_init(&parsed);
  bool ok = true;
  while (ok && fgets(line, sizeof line, fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '#')
      continue;
    char *nl = strpbrk(line, "\r\n");
    if (nl)
      *nl = '\0';
    if (strncmp(line, "scene=", 6) == 0) {
      SDL_strlcpy(parsed.scene_name, line + 6, sizeof parsed.scene_name);
    } else if (strncmp(line, "pos=", 4) == 0) {
      ok = sscanf(line + 4, "%f %f", &parsed.player_pos.x,
                  &parsed.player_pos.y) == 2;
    } else if (strncmp(line, "var=", 4) == 0) {
      char *eq = strchr(line + 4, '=');
      if (!eq || eq == line + 4) {
        ok = false;
      } else {
        *eq = '\0';
        ok = studio_save_slot_set(&parsed, line + 4, eq + 1);
      }
    } else {
      ok = false;
    }
  }
  fclose(fp);
  if (!ok)
    return -1;
  *slot = parsed;
  return 1;
}
