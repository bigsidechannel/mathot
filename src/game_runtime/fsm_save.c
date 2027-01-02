#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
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

static bool save_has_ctl(const char *s) {
  if (!s)
    return false;
  for (; *s; ++s) {
    if (*s == '\r' || *s == '\n')
      return true;
  }
  return false;
}

static bool save_parse_hex64(const char *src, uint64_t *out) {
  if (!src || !out)
    return false;
  uint64_t acc = 0ULL;
  for (int i = 0; i < 16; ++i) {
    const unsigned char c = (unsigned char)src[i];
    uint64_t nib = 0ULL;
    if (c >= '0' && c <= '9')
      nib = (uint64_t)(c - '0');
    else if (c >= 'a' && c <= 'f')
      nib = (uint64_t)(c - 'a') + 10ULL;
    else if (c >= 'A' && c <= 'F')
      nib = (uint64_t)(c - 'A') + 10ULL;
    else
      return false;
    acc = (acc << 4U) | nib;
  }
  *out = acc;
  return true;
}

static bool save_buf_append(char **buf, size_t *len, size_t *cap,
                            const char *text, size_t n) {
  if (*len + n + 1U > *cap) {
    size_t next = *cap > 0U ? *cap * 2U : 512U;
    while (next < *len + n + 1U)
      next *= 2U;
    char *grown = SDL_realloc(*buf, next);
    if (!grown)
      return false;
    *buf = grown;
    *cap = next;
  }
  if (n > 0U)
    memcpy(*buf + *len, text, n);
  *len += n;
  (*buf)[*len] = '\0';
  return true;
}

static bool save_parse_version_line(const char *line, size_t len,
                                    uint32_t *out_ver) {
  static const char kPrefix[] = "mathot-save-v";
  const size_t plen = sizeof(kPrefix) - 1U;
  if (len <= plen || strncmp(line, kPrefix, plen) != 0)
    return false;
  if (line[plen] < '1' || line[plen] > '9')
    return false;
  uint64_t ver = 0ULL;
  for (size_t i = plen; i < len; ++i) {
    if (line[i] < '0' || line[i] > '9')
      return false;
    ver = ver * 10ULL + (uint64_t)(line[i] - '0');
    if (ver > 1000000ULL)
      return false;
  }
  *out_ver = (uint32_t)ver;
  return true;
}

static bool save_parse_i64_strict(const char *s, int64_t *out) {
  if (!s || !s[0] || !out)
    return false;
  const char *p = s;
  if (*p == '-') {
    ++p;
    if (*p < '0' || *p > '9')
      return false;
  } else if (*p < '0' || *p > '9') {
    return false;
  }
  errno = 0;
  char *end = NULL;
  const long long v = strtoll(s, &end, 10);
  if (errno != 0 || !end || *end != '\0')
    return false;
  *out = (int64_t)v;
  return true;
}

static bool save_migrate_v1_to_v2(StudioSaveSlot *slot) {
  const char *points = studio_save_slot_get(slot, "points");
  if (points) {
    int64_t parsed_points = 0;
    if (!save_parse_i64_strict(points, &parsed_points))
      return false;
    if (!studio_save_slot_get(slot, "score")) {
      char copy[64];
      SDL_strlcpy(copy, points, sizeof copy);
      if (!studio_save_slot_set(slot, "score", copy))
        return false;
    }
    (void)studio_save_slot_remove(slot, "points");
  }
  const char *collected = studio_save_slot_get(slot, "collected");
  if (collected) {
    char csv[64];
    SDL_strlcpy(csv, collected, sizeof csv);
    (void)studio_save_slot_remove(slot, "collected");
    char *p = csv;
    while (*p) {
      while (*p == ',' || *p == ' ')
        ++p;
      if (!*p)
        break;
      char *endp = NULL;
      const unsigned long long id = SDL_strtoull(p, &endp, 10);
      if (endp == p || id == 0ULL ||
          (*endp != ',' && *endp != '\0' && *endp != ' '))
        return false;
      char key[32];
      SDL_snprintf(key, sizeof key, "vis_%llu", id);
      if (!studio_save_slot_set(slot, key, "0"))
        return false;
      p = endp;
    }
  }
  if (!slot->scene_name[0])
    SDL_strlcpy(slot->scene_name, "default", sizeof slot->scene_name);
  return true;
}

void studio_save_slot_init(StudioSaveSlot *slot) {
  if (!slot)
    return;
  memset(slot, 0, sizeof *slot);
  mt_var_persist_init(&slot->persistent_vars);
  slot->has_persistent_vars = false;
  slot->version = STUDIO_SAVE_VERSION_V1;
  slot->source_version = 0U;
}

bool studio_save_slot_set(StudioSaveSlot *slot, const char *key,
                          const char *value) {
  if (!slot || !key || !key[0] || !value || save_has_ctl(key) ||
      save_has_ctl(value) || strlen(key) >= STUDIO_SAVE_KEY_MAX ||
      strlen(value) >= STUDIO_SAVE_VAL_MAX)
    return false;
  for (int i = 0; i < slot->var_count; ++i) {
    if (strcmp(slot->vars[i].key, key) == 0) {
      SDL_strlcpy(slot->vars[i].value, value, sizeof slot->vars[i].value);
      return true;
    }
  }
  if (slot->var_count >= STUDIO_SAVE_VAR_MAX)
    return false;
  SDL_strlcpy(slot->vars[slot->var_count].key, key,
              sizeof slot->vars[slot->var_count].key);
  SDL_strlcpy(slot->vars[slot->var_count].value, value,
              sizeof slot->vars[slot->var_count].value);
  slot->var_count++;
  return true;
}

bool studio_save_slot_remove(StudioSaveSlot *slot, const char *key) {
  if (!slot || !key || !key[0])
    return false;
  for (int i = 0; i < slot->var_count; ++i) {
    if (strcmp(slot->vars[i].key, key) == 0) {
      for (int k = i; k + 1 < slot->var_count; ++k)
        slot->vars[k] = slot->vars[k + 1];
      slot->var_count--;
      return true;
    }
  }
  return false;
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

bool studio_save_slot_write_versioned(const StudioSaveSlot *slot,
                                      uint32_t version, const char *file_path) {
  if (!slot || !file_path || !file_path[0] ||
      (version != STUDIO_SAVE_VERSION_V1 &&
       version != STUDIO_SAVE_VERSION_V2) ||
      slot->var_count < 0 || slot->var_count > STUDIO_SAVE_VAR_MAX ||
      slot->persistent_vars.count > (size_t)MT_VAR_PERSIST_MAX ||
      !isfinite(slot->player_pos.x) || !isfinite(slot->player_pos.y) ||
      save_has_ctl(slot->scene_name))
    return false;
  if (version == STUDIO_SAVE_VERSION_V1 && slot->persistent_vars.count > 0U)
    return false;
  char *body = NULL;
  size_t blen = 0U, bcap = 0U;
  char line[512];
  int n = SDL_snprintf(line, sizeof line, "scene=%s\npos=%.6f %.6f\n",
                       slot->scene_name[0] ? slot->scene_name : "default",
                       (double)slot->player_pos.x, (double)slot->player_pos.y);
  bool ok = n > 0 && (size_t)n < sizeof line &&
            save_buf_append(&body, &blen, &bcap, line, (size_t)n);
  for (int i = 0; ok && i < slot->var_count; ++i) {
    if (save_has_ctl(slot->vars[i].key) || save_has_ctl(slot->vars[i].value)) {
      ok = false;
      break;
    }
    n = SDL_snprintf(line, sizeof line, "var=%s=%s\n", slot->vars[i].key,
                     slot->vars[i].value);
    ok = n > 0 && (size_t)n < sizeof line &&
         save_buf_append(&body, &blen, &bcap, line, (size_t)n);
  }
  if (ok && version >= STUDIO_SAVE_VERSION_V2 &&
      (slot->has_persistent_vars || slot->persistent_vars.count > 0U)) {
    n = SDL_snprintf(line, sizeof line, "pvars=%zu\n",
                     slot->persistent_vars.count);
    ok = n > 0 && (size_t)n < sizeof line &&
         save_buf_append(&body, &blen, &bcap, line, (size_t)n);
    for (size_t pi = 0U; ok && pi < slot->persistent_vars.count; ++pi) {
      char rec_buf[448];
      size_t rec_len = 0U;
      if (mt_var_persist_format_record(&slot->persistent_vars.items[pi],
                                       rec_buf, sizeof rec_buf,
                                       &rec_len) != MT_SUCCESS) {
        ok = false;
        break;
      }
      n = SDL_snprintf(line, sizeof line, "pvar=%s\n", rec_buf);
      ok = n > 0 && (size_t)n < sizeof line &&
           save_buf_append(&body, &blen, &bcap, line, (size_t)n);
    }
  }
  if (!ok) {
    SDL_free(body);
    return false;
  }
  char tmp[1120];
  if (SDL_snprintf(tmp, sizeof tmp, "%s.tmp", file_path) >= (int)sizeof tmp) {
    SDL_free(body);
    return false;
  }
  FILE *fp = fopen(tmp, "wb");
  if (!fp) {
    SDL_free(body);
    return false;
  }
  if (version == STUDIO_SAVE_VERSION_V1) {
    ok = fprintf(fp, "mathot-save-v1\n") >= 0;
  } else {
    const uint64_t sum =
        fsm_fnv(14695981039346656037ULL, body ? body : "", blen);
    ok = fprintf(fp, "mathot-save-v2\nchecksum=%016llx\n",
                 (unsigned long long)sum) >= 0;
  }
  if (ok && blen > 0U)
    ok = fwrite(body, 1, blen, fp) == blen;
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  SDL_free(body);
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

bool studio_save_slot_write(const StudioSaveSlot *slot, const char *file_path) {
  if (!slot)
    return false;
  const uint32_t ver = slot->version >= STUDIO_SAVE_VERSION_V2
                           ? STUDIO_SAVE_VERSION_V2
                           : STUDIO_SAVE_VERSION_V1;
  return studio_save_slot_write_versioned(slot, ver, file_path);
}

int studio_save_slot_read_migrated(StudioSaveSlot *slot, const char *file_path,
                                   uint32_t max_version) {
  if (!slot || !file_path || !file_path[0] || max_version < 1U ||
      max_version > STUDIO_SAVE_VERSION_V2)
    return -1;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(file_path, &info))
    return 0;
  if (info.type != SDL_PATHTYPE_FILE || info.size == 0 ||
      info.size > 1024 * 1024)
    return -1;
  size_t raw_len = 0U;
  char *raw = SDL_LoadFile(file_path, &raw_len);
  if (!raw || raw_len == 0U || memchr(raw, '\0', raw_len) != NULL) {
    SDL_free(raw);
    return -1;
  }

  const char *nl1 = memchr(raw, '\n', raw_len);
  if (!nl1) {
    SDL_free(raw);
    return -1;
  }
  size_t len1 = (size_t)(nl1 - raw);
  if (len1 > 0U && raw[len1 - 1U] == '\r')
    len1--;
  uint32_t file_ver = 0U;
  if (!save_parse_version_line(raw, len1, &file_ver) ||
      file_ver > max_version) {
    SDL_free(raw);
    return -1;
  }

  const char *body = nl1 + 1;
  size_t body_len = raw_len - (size_t)(body - raw);
  if (file_ver == STUDIO_SAVE_VERSION_V2) {
    if (body_len < 26U || strncmp(body, "checksum=", 9) != 0 ||
        body[25] != '\n') {
      SDL_free(raw);
      return -1;
    }
    uint64_t expected = 0ULL;
    if (!save_parse_hex64(body + 9, &expected)) {
      SDL_free(raw);
      return -1;
    }
    body += 26;
    body_len -= 26U;
    const uint64_t actual = fsm_fnv(14695981039346656037ULL, body, body_len);
    if (actual != expected) {
      SDL_free(raw);
      return -1;
    }
  }

  StudioSaveSlot parsed;
  studio_save_slot_init(&parsed);
  bool ok = true;
  bool saw_pvars = false;
  size_t expected_pvars = 0U;
  size_t pos = 0U;
  while (ok && pos < body_len) {
    size_t line_len = 0U;
    while (pos + line_len < body_len && body[pos + line_len] != '\n')
      ++line_len;
    size_t trimmed = line_len;
    if (trimmed > 0U && body[pos + trimmed - 1U] == '\r')
      trimmed--;
    if (trimmed == 0U || body[pos] == '#') {
      pos += line_len + (pos + line_len < body_len ? 1U : 0U);
      continue;
    }
    if (trimmed >= 512U) {
      ok = false;
      break;
    }
    char line[512];
    memcpy(line, body + pos, trimmed);
    line[trimmed] = '\0';
    if (strncmp(line, "scene=", 6) == 0) {
      SDL_strlcpy(parsed.scene_name, line + 6, sizeof parsed.scene_name);
    } else if (strncmp(line, "pos=", 4) == 0) {
      float px = 0.0f;
      float py = 0.0f;
      int nread = 0;
      ok = sscanf(line + 4, "%f %f%n", &px, &py, &nread) == 2 &&
           line[4 + nread] == '\0' && isfinite(px) && isfinite(py);
      if (ok)
        parsed.player_pos = (MtVec2){px, py};
    } else if (strncmp(line, "var=", 4) == 0) {
      char *eq = strchr(line + 4, '=');
      if (!eq || eq == line + 4) {
        ok = false;
      } else {
        *eq = '\0';
        if (studio_save_slot_get(&parsed, line + 4) != NULL)
          ok = false;
        else
          ok = studio_save_slot_set(&parsed, line + 4, eq + 1);
      }
    } else if (strncmp(line, "pvars=", 6) == 0) {
      int64_t cnt = -1;
      if (file_ver < STUDIO_SAVE_VERSION_V2 || saw_pvars ||
          !save_parse_i64_strict(line + 6, &cnt) || cnt < 0 ||
          cnt > (int64_t)MT_VAR_PERSIST_MAX) {
        ok = false;
      } else {
        saw_pvars = true;
        expected_pvars = (size_t)cnt;
        parsed.has_persistent_vars = true;
      }
    } else if (strncmp(line, "pvar=", 5) == 0) {
      MtVarPersistRecord rec;
      if (file_ver < STUDIO_SAVE_VERSION_V2 ||
          parsed.persistent_vars.count >= (size_t)MT_VAR_PERSIST_MAX ||
          mt_var_persist_parse_record(line + 5, trimmed - 5U, &rec, NULL) !=
              MT_SUCCESS) {
        ok = false;
      } else {
        for (size_t pi = 0U; pi < parsed.persistent_vars.count; ++pi) {
          if (parsed.persistent_vars.items[pi].id == rec.id) {
            ok = false;
            break;
          }
        }
        if (ok) {
          parsed.persistent_vars.items[parsed.persistent_vars.count++] = rec;
          parsed.has_persistent_vars = true;
        }
      }
    } else {
      ok = false;
    }
    pos += line_len + (pos + line_len < body_len ? 1U : 0U);
  }
  SDL_free(raw);
  if (ok && saw_pvars && parsed.persistent_vars.count != expected_pvars)
    ok = false;
  if (!ok)
    return -1;
  parsed.source_version = file_ver;
  parsed.version = file_ver;
  if (file_ver == STUDIO_SAVE_VERSION_V1 &&
      max_version >= STUDIO_SAVE_VERSION_V2) {
    if (!save_migrate_v1_to_v2(&parsed))
      return -1;
    parsed.version = STUDIO_SAVE_VERSION_V2;
  }
  *slot = parsed;
  return 1;
}

int studio_save_slot_read(StudioSaveSlot *slot, const char *file_path) {
  return studio_save_slot_read_migrated(slot, file_path,
                                        STUDIO_SAVE_VERSION_V2);
}
