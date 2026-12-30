#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t fnv_bytes(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static float clamp_dz(float dz) {
  if (!isfinite(dz) || dz < 0.0f)
    return 0.0f;
  if (dz > 0.95f)
    return 0.95f;
  return dz;
}

static bool valid_action_name(const char *name) {
  if (!name || !name[0])
    return false;
  size_t len = 0;
  for (const unsigned char *p = (const unsigned char *)name; *p; ++p) {
    if (*p <= 32 || *p == '|' || *p == '=')
      return false;
    if (++len >= 32)
      return false;
  }
  return true;
}

static void recompute_action(StudioInputAction *a) {
  const bool now = a->key_down || a->gp_btn_down || a->gp_axis_val > 0.5f;
  a->pressed = a->pressed || (now && !a->held);
  a->released = a->released || (!now && a->held);
  a->held = now;
  float v = a->gp_axis_val;
  if (a->key_down || a->gp_btn_down)
    v = 1.0f;
  a->value = v;
}

void studio_input_map_init(StudioInputMap *m) {
  if (!m)
    return;
  memset(m, 0, sizeof *m);
}

void studio_input_map_clear(StudioInputMap *m) {
  if (!m)
    return;
  m->count = 0;
  if (m->mt_input) {
    mt_input_destroy(m->mt_input);
    m->mt_input = NULL;
  }
}

void studio_input_map_free(StudioInputMap *m) {
  if (!m)
    return;
  if (m->mt_input) {
    mt_input_destroy(m->mt_input);
    m->mt_input = NULL;
  }
  SDL_free(m->items);
  memset(m, 0, sizeof *m);
}

static bool reserve_actions(StudioInputMap *m, int need) {
  if (need <= m->capacity)
    return true;
  int cap = m->capacity > 0 ? m->capacity * 2 : 16;
  while (cap < need)
    cap *= 2;
  StudioInputAction *next =
      SDL_realloc(m->items, (size_t)cap * sizeof(StudioInputAction));
  if (!next)
    return false;
  m->items = next;
  m->capacity = cap;
  return true;
}

void studio_input_map_defaults(StudioInputMap *m) {
  if (!m)
    return;
  studio_input_map_clear(m);
  (void)studio_input_map_add(m, "MoveLeft", SDL_SCANCODE_A, SDL_SCANCODE_LEFT,
                             MT_PAD_DPAD_LEFT, STUDIO_GPAXIS_LX_NEG, 0.20f);
  (void)studio_input_map_add(m, "MoveRight", SDL_SCANCODE_D, SDL_SCANCODE_RIGHT,
                             MT_PAD_DPAD_RIGHT, STUDIO_GPAXIS_LX_POS, 0.20f);
  (void)studio_input_map_add(m, "MoveUp", SDL_SCANCODE_W, SDL_SCANCODE_UP,
                             MT_PAD_DPAD_UP, STUDIO_GPAXIS_LY_NEG, 0.20f);
  (void)studio_input_map_add(m, "MoveDown", SDL_SCANCODE_S, SDL_SCANCODE_DOWN,
                             MT_PAD_DPAD_DOWN, STUDIO_GPAXIS_LY_POS, 0.20f);
  (void)studio_input_map_add(m, "Jump", SDL_SCANCODE_SPACE, SDL_SCANCODE_Z,
                             MT_PAD_SOUTH, STUDIO_GPAXIS_NONE, 0.20f);
  (void)studio_input_map_add(m, "Attack", SDL_SCANCODE_J, SDL_SCANCODE_X,
                             MT_PAD_WEST, STUDIO_GPAXIS_RT, 0.20f);
  (void)studio_input_map_add(m, "Interact", SDL_SCANCODE_E, SDL_SCANCODE_RETURN,
                             MT_PAD_NORTH, STUDIO_GPAXIS_NONE, 0.20f);
  (void)studio_input_map_add(m, "Pause", SDL_SCANCODE_ESCAPE, SDL_SCANCODE_P,
                             MT_PAD_START, STUDIO_GPAXIS_NONE, 0.20f);
}

bool studio_input_map_copy(StudioInputMap *dst, const StudioInputMap *src) {
  if (!dst || !src)
    return false;
  studio_input_map_clear(dst);
  if (src->count <= 0)
    return true;
  if (!reserve_actions(dst, src->count))
    return false;
  memcpy(dst->items, src->items,
         (size_t)src->count * sizeof(StudioInputAction));
  dst->count = src->count;
  return true;
}

void studio_input_map_move(StudioInputMap *dst, StudioInputMap *src) {
  if (!dst || !src || dst == src)
    return;
  studio_input_map_free(dst);
  *dst = *src;
  memset(src, 0, sizeof *src);
}

static bool action_name_eq(const char *a, const char *b) {
  while (*a || *b) {
    while (*a == '_')
      ++a;
    while (*b == '_')
      ++b;
    const unsigned char ca = (unsigned char)SDL_tolower((unsigned char)*a);
    const unsigned char cb = (unsigned char)SDL_tolower((unsigned char)*b);
    if (ca != cb)
      return false;
    if (*a)
      ++a;
    if (*b)
      ++b;
  }
  return true;
}

int studio_input_map_find(const StudioInputMap *m, const char *name) {
  if (!m || !name || !name[0])
    return -1;
  for (int i = 0; i < m->count; ++i) {
    if (action_name_eq(m->items[i].name, name))
      return i;
  }
  return -1;
}

int studio_input_map_add(StudioInputMap *m, const char *name,
                         uint32_t key_primary, uint32_t key_secondary,
                         int gamepad_button, int gamepad_axis, float deadzone) {
  if (!m || !valid_action_name(name))
    return -1;
  int idx = studio_input_map_find(m, name);
  if (idx < 0) {
    if (!reserve_actions(m, m->count + 1))
      return -1;
    idx = m->count++;
    memset(&m->items[idx], 0, sizeof(StudioInputAction));
    SDL_strlcpy(m->items[idx].name, name, sizeof(m->items[idx].name));
  }
  StudioInputAction *a = &m->items[idx];
  a->key_primary = key_primary;
  a->key_secondary = key_secondary;
  a->gamepad_button = (gamepad_button >= (int)MT_PAD_SOUTH &&
                       gamepad_button <= (int)MT_PAD_DPAD_RIGHT)
                          ? gamepad_button
                          : -1;
  a->gamepad_axis = (gamepad_axis >= 0 && gamepad_axis < STUDIO_GPAXIS_COUNT)
                        ? gamepad_axis
                        : STUDIO_GPAXIS_NONE;
  a->deadzone = clamp_dz(deadzone);
  return idx;
}

bool studio_input_map_remove(StudioInputMap *m, int index) {
  if (!m || index < 0 || index >= m->count)
    return false;
  if (index + 1 < m->count) {
    memmove(&m->items[index], &m->items[index + 1],
            (size_t)(m->count - index - 1) * sizeof(StudioInputAction));
  }
  m->count--;
  return true;
}

bool studio_input_map_rebind_key(StudioInputMap *m, int index, uint32_t key,
                                 bool secondary) {
  if (!m || index < 0 || index >= m->count ||
      key >= (uint32_t)SDL_SCANCODE_COUNT)
    return false;
  if (key != 0U) {
    for (int i = 0; i < m->count; ++i) {
      if (m->items[i].key_primary == key && !(i == index && !secondary)) {
        m->items[i].key_primary = 0U;
        m->items[i].key_prim_down = false;
      }
      if (m->items[i].key_secondary == key && !(i == index && secondary)) {
        m->items[i].key_secondary = 0U;
        m->items[i].key_sec_down = false;
      }
      m->items[i].key_down =
          m->items[i].key_prim_down || m->items[i].key_sec_down;
      recompute_action(&m->items[i]);
    }
  }
  if (secondary) {
    m->items[index].key_secondary = key;
    m->items[index].key_sec_down = false;
  } else {
    m->items[index].key_primary = key;
    m->items[index].key_prim_down = false;
  }
  m->items[index].key_down =
      m->items[index].key_prim_down || m->items[index].key_sec_down;
  recompute_action(&m->items[index]);
  return true;
}

bool studio_input_map_rebind_gamepad(StudioInputMap *m, int index, int button,
                                     int axis, float deadzone) {
  if (!m || index < 0 || index >= m->count)
    return false;
  StudioInputAction *a = &m->items[index];
  a->gamepad_button =
      (button >= (int)MT_PAD_SOUTH && button <= (int)MT_PAD_DPAD_RIGHT) ? button
                                                                        : -1;
  a->gamepad_axis =
      (axis >= 0 && axis < STUDIO_GPAXIS_COUNT) ? axis : STUDIO_GPAXIS_NONE;
  a->deadzone = clamp_dz(deadzone);
  return true;
}

void studio_input_map_begin_frame(StudioInputMap *m) {
  if (!m)
    return;
  for (int i = 0; i < m->count; ++i) {
    m->items[i].prev_held = m->items[i].held;
    m->items[i].pressed = false;
    m->items[i].released = false;
  }
}

void studio_input_map_apply_key(StudioInputMap *m, uint32_t scancode,
                                bool down) {
  if (!m || scancode == 0U || scancode >= (uint32_t)SDL_SCANCODE_COUNT)
    return;
  for (int i = 0; i < m->count; ++i) {
    StudioInputAction *a = &m->items[i];
    bool changed = false;
    if (a->key_primary == scancode) {
      a->key_prim_down = down;
      changed = true;
    }
    if (a->key_secondary == scancode) {
      a->key_sec_down = down;
      changed = true;
    }
    if (changed) {
      a->key_down = a->key_prim_down || a->key_sec_down;
      recompute_action(a);
    }
  }
}

void studio_input_map_apply_gamepad_button(StudioInputMap *m, int button,
                                           bool down) {
  if (!m || button < (int)MT_PAD_SOUTH || button > (int)MT_PAD_DPAD_RIGHT)
    return;
  for (int i = 0; i < m->count; ++i) {
    StudioInputAction *a = &m->items[i];
    if (a->gamepad_button == button) {
      a->gp_btn_down = down;
      recompute_action(a);
    }
  }
}

static float apply_deadzone(float v, float dz) {
  if (!isfinite(v) || v <= dz)
    return 0.0f;
  if (v >= 1.0f)
    return 1.0f;
  return (v - dz) / (1.0f - dz);
}

void studio_input_map_apply_gamepad_axis(StudioInputMap *m, int sdl_axis,
                                         float raw_value) {
  if (!m || !isfinite(raw_value))
    return;
  for (int i = 0; i < m->count; ++i) {
    StudioInputAction *a = &m->items[i];
    float mag = -1.0f;
    if (sdl_axis == SDL_GAMEPAD_AXIS_LEFTX) {
      if (a->gamepad_axis == STUDIO_GPAXIS_LX_NEG)
        mag = raw_value < 0.0f ? -raw_value : 0.0f;
      else if (a->gamepad_axis == STUDIO_GPAXIS_LX_POS)
        mag = raw_value > 0.0f ? raw_value : 0.0f;
    } else if (sdl_axis == SDL_GAMEPAD_AXIS_LEFTY) {
      if (a->gamepad_axis == STUDIO_GPAXIS_LY_NEG)
        mag = raw_value < 0.0f ? -raw_value : 0.0f;
      else if (a->gamepad_axis == STUDIO_GPAXIS_LY_POS)
        mag = raw_value > 0.0f ? raw_value : 0.0f;
    } else if (sdl_axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER &&
               a->gamepad_axis == STUDIO_GPAXIS_LT) {
      mag = raw_value > 0.0f ? raw_value : 0.0f;
    } else if (sdl_axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER &&
               a->gamepad_axis == STUDIO_GPAXIS_RT) {
      mag = raw_value > 0.0f ? raw_value : 0.0f;
    }
    if (mag >= 0.0f) {
      a->gp_axis_val = apply_deadzone(mag, a->deadzone);
      recompute_action(a);
    }
  }
}

void studio_input_map_release_gamepad(StudioInputMap *m) {
  if (!m)
    return;
  for (int i = 0; i < m->count; ++i) {
    StudioInputAction *a = &m->items[i];
    a->gp_btn_down = false;
    a->gp_axis_val = 0.0f;
    recompute_action(a);
  }
}

void studio_input_map_reset_runtime(StudioInputMap *m) {
  if (!m)
    return;
  for (int i = 0; i < m->count; ++i) {
    m->items[i].held = false;
    m->items[i].prev_held = false;
    m->items[i].pressed = false;
    m->items[i].released = false;
    m->items[i].value = 0.0f;
    m->items[i].key_down = false;
    m->items[i].key_prim_down = false;
    m->items[i].key_sec_down = false;
    m->items[i].gp_btn_down = false;
    m->items[i].gp_axis_val = 0.0f;
  }
}

bool studio_input_map_held(const StudioInputMap *m, const char *name) {
  const int idx = studio_input_map_find(m, name);
  return idx >= 0 ? m->items[idx].held : false;
}

bool studio_input_map_pressed(const StudioInputMap *m, const char *name) {
  const int idx = studio_input_map_find(m, name);
  return idx >= 0 ? m->items[idx].pressed : false;
}

bool studio_input_map_released(const StudioInputMap *m, const char *name) {
  const int idx = studio_input_map_find(m, name);
  return idx >= 0 ? m->items[idx].released : false;
}

float studio_input_map_value(const StudioInputMap *m, const char *name) {
  const int idx = studio_input_map_find(m, name);
  return idx >= 0 ? m->items[idx].value : 0.0f;
}

MtVec2 studio_input_map_axis2d(const StudioInputMap *m, const char *neg_x,
                               const char *pos_x, const char *neg_y,
                               const char *pos_y) {
  float x = studio_input_map_value(m, pos_x) - studio_input_map_value(m, neg_x);
  float y = studio_input_map_value(m, pos_y) - studio_input_map_value(m, neg_y);
  const float len2 = x * x + y * y;
  if (len2 > 1.0f) {
    const float inv = 1.0f / sqrtf(len2);
    x *= inv;
    y *= inv;
  }
  return (MtVec2){x, y};
}

static float action_axis_value_kb(const StudioInputMap *m, const bool *kb_state,
                                  int kb_count, const char *name) {
  const int idx = studio_input_map_find(m, name);
  if (idx < 0)
    return 0.0f;
  const StudioInputAction *a = &m->items[idx];
  float v = a->value;
  if (kb_state && kb_count > 0) {
    if (a->key_primary != 0U && a->key_primary < (uint32_t)kb_count &&
        kb_state[a->key_primary])
      v = 1.0f;
    if (a->key_secondary != 0U && a->key_secondary < (uint32_t)kb_count &&
        kb_state[a->key_secondary])
      v = 1.0f;
  }
  return v;
}

MtVec2 studio_input_map_axis2d_kb(const StudioInputMap *m, const bool *kb_state,
                                  int kb_count, StudioInputAxisSpec spec) {
  if (!m || m->count <= 0)
    return (MtVec2){0.0f, 0.0f};
  float x = action_axis_value_kb(m, kb_state, kb_count, spec.pos_x) -
            action_axis_value_kb(m, kb_state, kb_count, spec.neg_x);
  float y = action_axis_value_kb(m, kb_state, kb_count, spec.pos_y) -
            action_axis_value_kb(m, kb_state, kb_count, spec.neg_y);
  const float len2 = x * x + y * y;
  if (len2 > 1.0f) {
    const float inv = 1.0f / sqrtf(len2);
    x *= inv;
    y *= inv;
  }
  return (MtVec2){x, y};
}

bool studio_input_map_sync_mt_input(StudioInputMap *m, uint64_t interval_ns) {
  if (!m || interval_ns == 0U)
    return false;
  if (m->mt_input) {
    mt_input_destroy(m->mt_input);
    m->mt_input = NULL;
  }
  if (mt_input_create(interval_ns, &m->mt_input) != MT_SUCCESS)
    return false;
  const int limit = m->count < MT_ACTIONS ? m->count : MT_ACTIONS;
  for (int i = 0; i < limit; ++i) {
    const StudioInputAction *a = &m->items[i];
    if (a->key_primary != 0U)
      (void)mt_input_bind(m->mt_input, a->key_primary, (unsigned)i);
    if (a->key_secondary != 0U && a->key_secondary != a->key_primary)
      (void)mt_input_bind(m->mt_input, a->key_secondary, (unsigned)i);
    if (a->gamepad_button >= (int)MT_PAD_SOUTH &&
        a->gamepad_button <= (int)MT_PAD_DPAD_RIGHT) {
      (void)mt_input_bind_gamepad(
          m->mt_input, (MtGamepadButton)a->gamepad_button, (unsigned)i);
    }
  }
  return true;
}

bool studio_input_map_is_default(const StudioInputMap *m) {
  if (!m || m->count != 8)
    return m == NULL || m->count == 0;
  StudioInputMap def;
  studio_input_map_init(&def);
  studio_input_map_defaults(&def);
  const bool same = studio_input_map_hash(m, 14695981039346656037ULL) ==
                    studio_input_map_hash(&def, 14695981039346656037ULL);
  studio_input_map_free(&def);
  return same;
}

uint64_t studio_input_map_hash(const StudioInputMap *m, uint64_t seed) {
  if (!m)
    return seed;
  uint64_t h = fnv_bytes(seed, &m->count, sizeof(m->count));
  for (int i = 0; i < m->count; ++i) {
    const StudioInputAction *a = &m->items[i];
    h = fnv_bytes(h, a->name, strlen(a->name));
    h = fnv_bytes(h, &a->key_primary, sizeof(a->key_primary));
    h = fnv_bytes(h, &a->key_secondary, sizeof(a->key_secondary));
    h = fnv_bytes(h, &a->gamepad_button, sizeof(a->gamepad_button));
    h = fnv_bytes(h, &a->gamepad_axis, sizeof(a->gamepad_axis));
    h = fnv_bytes(h, &a->deadzone, sizeof(a->deadzone));
  }
  return h;
}

bool studio_input_map_write_fp(const StudioInputMap *m, FILE *fp) {
  if (!m || !fp)
    return false;
  bool ok = fprintf(fp, "mathot-input-v1\ncount=%d\n", m->count) >= 0;
  for (int i = 0; ok && i < m->count; ++i) {
    const StudioInputAction *a = &m->items[i];
    ok = fprintf(fp, "action=%s %u %u %d %d %.3f\n", a->name, a->key_primary,
                 a->key_secondary, a->gamepad_button, a->gamepad_axis,
                 (double)a->deadzone) >= 0;
  }
  return ok;
}

bool studio_input_map_save(const StudioInputMap *m, const char *scene_path) {
  if (!m || !scene_path || !scene_path[0])
    return false;
  char dst[1100], tmp[1120];
  if (SDL_snprintf(dst, sizeof dst, "%s.input", scene_path) >= (int)sizeof dst)
    return false;
  if (SDL_snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = studio_input_map_write_fp(m, fp);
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

static bool only_trailing_ws(const char *p) {
  if (!p)
    return false;
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
    ++p;
  return *p == '\0';
}

int studio_input_map_load(StudioInputMap *m, const char *scene_path) {
  if (!m || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.input", scene_path) >= (int)sizeof src)
    return -1;
  FILE *fp = fopen(src, "rb");
  if (!fp)
    return 0;
  char line[256];
  if (!fgets(line, sizeof line, fp) || (!strchr(line, '\n') && !feof(fp)) ||
      strncmp(line, "mathot-input-v1", 15) != 0 ||
      !only_trailing_ws(line + 15)) {
    fclose(fp);
    return -1;
  }
  StudioInputMap parsed;
  studio_input_map_init(&parsed);
  bool ok = true;
  bool has_count = false;
  int declared_count = 0;
  while (ok && fgets(line, sizeof line, fp)) {
    if (!strchr(line, '\n') && !feof(fp)) {
      ok = false;
      break;
    }
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '#')
      continue;
    if (strncmp(line, "count=", 6) == 0) {
      int cnt = -1;
      int nread = 0;
      if (has_count || sscanf(line + 6, "%d%n", &cnt, &nread) != 1 ||
          !only_trailing_ws(line + 6 + nread) || cnt < 0 || cnt > 64) {
        ok = false;
      } else {
        has_count = true;
        declared_count = cnt;
      }
      continue;
    }
    if (strncmp(line, "action=", 7) == 0) {
      char name[32];
      unsigned k1 = 0, k2 = 0;
      int gb = -1, ga = -1;
      float dz = 0.2f;
      int nread = 0;
      if (sscanf(line + 7, "%31s %u %u %d %d %f%n", name, &k1, &k2, &gb, &ga,
                 &dz, &nread) != 6 ||
          !only_trailing_ws(line + 7 + nread) ||
          k1 >= (unsigned)SDL_SCANCODE_COUNT ||
          k2 >= (unsigned)SDL_SCANCODE_COUNT ||
          (gb != -1 &&
           (gb < (int)MT_PAD_SOUTH || gb > (int)MT_PAD_DPAD_RIGHT)) ||
          ga < -1 || ga >= STUDIO_GPAXIS_COUNT || !isfinite(dz) || dz < 0.0f ||
          dz > 0.95f || studio_input_map_find(&parsed, name) >= 0 ||
          parsed.count >= 64 ||
          studio_input_map_add(&parsed, name, k1, k2, gb, ga, dz) < 0) {
        ok = false;
      }
    } else {
      ok = false;
    }
  }
  if (ferror(fp))
    ok = false;
  fclose(fp);
  if (!ok || (has_count && parsed.count != declared_count)) {
    studio_input_map_free(&parsed);
    return -1;
  }
  studio_input_map_move(m, &parsed);
  return 1;
}
