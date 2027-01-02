#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void studio_debug_init(StudioLiveDebugger *dbg) {
  if (dbg)
    memset(dbg, 0, sizeof *dbg);
}

void studio_debug_set_paused(StudioLiveDebugger *dbg, bool paused) {
  if (!dbg)
    return;
  dbg->paused = paused;
  if (!paused)
    dbg->pending_steps = 0;
}

void studio_debug_request_step(StudioLiveDebugger *dbg, int frames) {
  if (!dbg || frames <= 0)
    return;
  dbg->paused = true;
  dbg->pending_steps += frames;
}

bool studio_debug_should_advance(StudioLiveDebugger *dbg) {
  if (!dbg)
    return true;
  if (!dbg->paused)
    return true;
  if (dbg->pending_steps > 0) {
    dbg->pending_steps--;
    dbg->stepped_frames++;
    return true;
  }
  return false;
}

void studio_debug_record_frame(StudioLiveDebugger *dbg, float frame_ms,
                               uint32_t draw_calls, uint32_t alloc_count) {
  if (!dbg || !isfinite(frame_ms) || frame_ms < 0.0f)
    return;
  if (dbg->draw_call_budget > 0U && draw_calls > dbg->draw_call_budget)
    dbg->budget_exceeded_frames++;
  dbg->samples[dbg->head] = (StudioProfSample){.frame_ms = frame_ms,
                                               .draw_calls = draw_calls,
                                               .alloc_count = alloc_count};
  dbg->head = (dbg->head + 1) % STUDIO_PROF_HISTORY;
  if (dbg->count < STUDIO_PROF_HISTORY)
    dbg->count++;
}

void studio_debug_set_draw_budget(StudioLiveDebugger *dbg, uint32_t max_draws) {
  if (!dbg)
    return;
  dbg->draw_call_budget = max_draws;
  dbg->budget_exceeded_frames = 0ULL;
}

static int cmp_float(const void *a, const void *b) {
  const float fa = *(const float *)a;
  const float fb = *(const float *)b;
  return (fa > fb) - (fa < fb);
}

StudioProfStats studio_debug_compute_stats(const StudioLiveDebugger *dbg) {
  StudioProfStats st = {0};
  if (!dbg)
    return st;
  st.draw_budget = dbg->draw_call_budget;
  st.budget_exceeded = dbg->budget_exceeded_frames;
  if (dbg->count <= 0)
    return st;
  float sorted[STUDIO_PROF_HISTORY];
  double sum_ms = 0.0;
  uint64_t sum_draws = 0;
  uint32_t max_draws = 0U;
  uint32_t peak_mem = 0U;
  for (int i = 0; i < dbg->count; ++i) {
    const StudioProfSample *s = &dbg->samples[i];
    sorted[i] = s->frame_ms;
    sum_ms += (double)s->frame_ms;
    sum_draws += s->draw_calls;
    if (s->draw_calls > max_draws)
      max_draws = s->draw_calls;
    if (s->alloc_count > peak_mem)
      peak_mem = s->alloc_count;
  }
  const int last_idx =
      (dbg->head + STUDIO_PROF_HISTORY - 1) % STUDIO_PROF_HISTORY;
  qsort(sorted, (size_t)dbg->count, sizeof(float), cmp_float);
  st.sample_count = dbg->count;
  st.avg_ms = (float)(sum_ms / (double)dbg->count);
  st.p50_ms = sorted[dbg->count / 2];
  int p95_idx = (int)((double)(dbg->count - 1) * 0.95);
  if (p95_idx < 0)
    p95_idx = 0;
  if (p95_idx >= dbg->count)
    p95_idx = dbg->count - 1;
  st.p95_ms = sorted[p95_idx];
  st.max_ms = sorted[dbg->count - 1];
  st.avg_draws = (uint32_t)(sum_draws / (uint64_t)dbg->count);
  st.max_draws = max_draws;
  st.over_budget = dbg->draw_call_budget > 0U &&
                   dbg->samples[last_idx].draw_calls > dbg->draw_call_budget;
  st.last_mem_kb = dbg->samples[last_idx].alloc_count;
  st.peak_mem_kb = peak_mem;
  return st;
}

static uint64_t replay_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

void studio_replay_init(StudioReplaySession *rs) {
  if (!rs)
    return;
  memset(rs, 0, sizeof *rs);
  mt_replay_init(&rs->log, 1ULL);
}

void studio_replay_free(StudioReplaySession *rs) {
  if (!rs)
    return;
  mt_replay_free(&rs->log);
  memset(rs, 0, sizeof *rs);
}

void studio_replay_start_record(StudioReplaySession *rs, uint64_t seed) {
  if (!rs)
    return;
  mt_replay_free(&rs->log);
  mt_replay_init(&rs->log, seed);
  rs->recording = true;
  rs->playing_back = false;
  rs->playback_cursor = 0;
  rs->elapsed_ns = 0;
  rs->held_mask = 0U;
}

void studio_replay_stop(StudioReplaySession *rs) {
  if (!rs)
    return;
  rs->recording = false;
  rs->playing_back = false;
  rs->held_mask = 0U;
}

bool studio_replay_record_frame(StudioReplaySession *rs, uint64_t tick_ns,
                                int dx, int dy, uint32_t action_bits) {
  if (!rs || !rs->recording)
    return false;
  uint32_t next_mask = 0U;
  if (dx < 0)
    next_mask |= 1U << 0;
  if (dx > 0)
    next_mask |= 1U << 1;
  if (dy < 0)
    next_mask |= 1U << 2;
  if (dy > 0)
    next_mask |= 1U << 3;
  if ((action_bits & STUDIO_REPLAY_ACT_JUMP) != 0U)
    next_mask |= 1U << 4;
  if ((action_bits & STUDIO_REPLAY_ACT_INTERACT) != 0U)
    next_mask |= 1U << 5;
  bool ok = true;
  for (uint32_t bit = 0; bit < 6U; ++bit) {
    const bool prev_on = (rs->held_mask & (1U << bit)) != 0U;
    const bool next_on = (next_mask & (1U << bit)) != 0U;
    if (prev_on != next_on) {
      const MtKeyEvent ev = {
          .time_ns = rs->elapsed_ns, .key = bit + 1U, .down = next_on};
      if (mt_replay_push(&rs->log, ev) != MT_SUCCESS)
        ok = false;
    }
  }
  rs->held_mask = next_mask;
  rs->elapsed_ns += tick_ns;
  return ok;
}

bool studio_replay_record_axis(StudioReplaySession *rs, uint64_t tick_ns,
                               int dx, int dy) {
  return studio_replay_record_frame(rs, tick_ns, dx, dy, 0U);
}

void studio_replay_start_playback(StudioReplaySession *rs) {
  if (!rs || rs->log.count == 0)
    return;
  rs->recording = false;
  rs->playing_back = true;
  rs->playback_cursor = 0;
  rs->elapsed_ns = 0;
  rs->held_mask = 0U;
}

bool studio_replay_step_frame(StudioReplaySession *rs, uint64_t tick_ns,
                              int *out_dx, int *out_dy,
                              uint32_t *out_action_bits) {
  if (out_dx)
    *out_dx = 0;
  if (out_dy)
    *out_dy = 0;
  if (out_action_bits)
    *out_action_bits = 0U;
  if (!rs || !rs->playing_back)
    return false;
  while (rs->playback_cursor < rs->log.count &&
         rs->log.events[rs->playback_cursor].time_ns <= rs->elapsed_ns) {
    const MtKeyEvent ev = rs->log.events[rs->playback_cursor++];
    if (ev.key >= 1U && ev.key <= 6U) {
      const uint32_t mask = 1U << (ev.key - 1U);
      if (ev.down)
        rs->held_mask |= mask;
      else
        rs->held_mask &= ~mask;
    }
  }
  const int dx = ((rs->held_mask & (1U << 1)) != 0U ? 1 : 0) -
                 ((rs->held_mask & (1U << 0)) != 0U ? 1 : 0);
  const int dy = ((rs->held_mask & (1U << 3)) != 0U ? 1 : 0) -
                 ((rs->held_mask & (1U << 2)) != 0U ? 1 : 0);
  uint32_t act = 0U;
  if ((rs->held_mask & (1U << 4)) != 0U)
    act |= STUDIO_REPLAY_ACT_JUMP;
  if ((rs->held_mask & (1U << 5)) != 0U)
    act |= STUDIO_REPLAY_ACT_INTERACT;
  if (out_dx)
    *out_dx = dx;
  if (out_dy)
    *out_dy = dy;
  if (out_action_bits)
    *out_action_bits = act;
  rs->elapsed_ns += tick_ns;
  if (rs->playback_cursor >= rs->log.count && rs->held_mask == 0U)
    rs->playing_back = false;
  return true;
}

bool studio_replay_step_axis(StudioReplaySession *rs, uint64_t tick_ns,
                             int *out_dx, int *out_dy) {
  return studio_replay_step_frame(rs, tick_ns, out_dx, out_dy, NULL);
}

static void replay_apply_action_bit(StudioInputMap *m, const char *name,
                                    bool down) {
  const int idx = studio_input_map_find(m, name);
  if (idx < 0)
    return;
  const uint32_t sc = m->items[idx].key_primary != 0U
                          ? m->items[idx].key_primary
                          : m->items[idx].key_secondary;
  if (sc != 0U)
    studio_input_map_apply_key(m, sc, down);
}

void studio_replay_apply_to_input(StudioInputMap *m, int dx, int dy,
                                  uint32_t action_bits) {
  if (!m)
    return;
  replay_apply_action_bit(m, "MoveLeft", dx < 0);
  replay_apply_action_bit(m, "MoveRight", dx > 0);
  replay_apply_action_bit(m, "MoveDown", dy < 0);
  replay_apply_action_bit(m, "MoveUp", dy > 0);
  replay_apply_action_bit(m, "Jump",
                          (action_bits & STUDIO_REPLAY_ACT_JUMP) != 0U);
  replay_apply_action_bit(m, "Interact",
                          (action_bits & STUDIO_REPLAY_ACT_INTERACT) != 0U);
}

bool studio_replay_save_file(const StudioReplaySession *rs, const char *path) {
  if (!rs || !path || !path[0])
    return false;
  return mt_replay_save(&rs->log, path) == MT_SUCCESS;
}

bool studio_replay_load_file(StudioReplaySession *rs, const char *path) {
  if (!rs || !path || !path[0])
    return false;
  MtReplayLog loaded = {0};
  if (mt_replay_load(path, &loaded) != MT_SUCCESS)
    return false;
  mt_replay_free(&rs->log);
  rs->log = loaded;
  rs->recording = false;
  rs->playing_back = false;
  rs->playback_cursor = 0;
  rs->elapsed_ns = 0;
  rs->held_mask = 0U;
  SDL_strlcpy(rs->last_path, path, sizeof rs->last_path);
  return true;
}

static uint64_t replay_fnv_u32(uint64_t h, uint32_t v) {
  unsigned char b[4];
  for (unsigned i = 0U; i < 4U; ++i)
    b[i] = (unsigned char)((v >> (i * 8U)) & 0xFFU);
  return replay_fnv(h, b, sizeof b);
}

static uint64_t replay_fnv_u64(uint64_t h, uint64_t v) {
  unsigned char b[8];
  for (unsigned i = 0U; i < 8U; ++i)
    b[i] = (unsigned char)((v >> (i * 8U)) & 0xFFULL);
  return replay_fnv(h, b, sizeof b);
}

uint64_t studio_replay_runtime_hash(const MtEditorScene *sc, int64_t score) {
  uint64_t h = 14695981039346656037ULL;
  h = replay_fnv(h, &score, sizeof score);
  if (!sc)
    return h;
  const uint64_t cnt = (uint64_t)sc->count;
  h = replay_fnv(h, &cnt, sizeof cnt);
  for (size_t i = 0; i < sc->count; ++i) {
    const MtEditorNode *n = &sc->nodes[i];
    const int64_t qx = (int64_t)llroundf(n->transform.translation.x * 1000.0f);
    const int64_t qy = (int64_t)llroundf(n->transform.translation.y * 1000.0f);
    const uint8_t vis = n->visible ? 1U : 0U;
    h = replay_fnv(h, &n->id, sizeof n->id);
    h = replay_fnv(h, &vis, sizeof vis);
    h = replay_fnv(h, &qx, sizeof qx);
    h = replay_fnv(h, &qy, sizeof qy);
  }
  return h;
}

uint64_t studio_replay_state_hash(const StudioRuntimeDigestInput *in) {
  uint64_t h = 14695981039346656037ULL;
  static const unsigned char kTag[6] = {'M', 'T', 'R', 'S', 'T', '2'};
  h = replay_fnv(h, kTag, sizeof kTag);
  if (!in)
    return h;
  h = replay_fnv_u64(h, (uint64_t)in->score);
  const MtEditorScene *sc = in->scene;
  const uint64_t ncnt = sc ? (uint64_t)sc->count : 0ULL;
  h = replay_fnv_u64(h, ncnt);
  if (sc) {
    for (size_t i = 0U; i < sc->count; ++i) {
      const MtEditorNode *n = &sc->nodes[i];
      const uint8_t vis = n->visible ? 1U : 0U;
      const int64_t qx =
          (int64_t)llroundf(n->transform.translation.x * 1000.0f);
      const int64_t qy =
          (int64_t)llroundf(n->transform.translation.y * 1000.0f);
      const int64_t sx = (int64_t)llroundf(n->transform.scale.x * 1000.0f);
      const int64_t sy = (int64_t)llroundf(n->transform.scale.y * 1000.0f);
      const int64_t rot = (int64_t)llroundf(n->transform.radians * 1000.0f);
      h = replay_fnv_u64(h, n->id);
      h = replay_fnv(h, &vis, sizeof vis);
      h = replay_fnv_u64(h, (uint64_t)qx);
      h = replay_fnv_u64(h, (uint64_t)qy);
      h = replay_fnv_u64(h, (uint64_t)sx);
      h = replay_fnv_u64(h, (uint64_t)sy);
      h = replay_fnv_u64(h, (uint64_t)rot);
    }
  }
  const uint64_t pcount =
      in->vars ? (uint64_t)mt_var_count_persistent(in->vars) : 0ULL;
  const uint64_t phash = in->vars ? mt_var_store_persistent_hash(in->vars)
                                  : 14695981039346656037ULL;
  h = replay_fnv_u64(h, pcount);
  h = replay_fnv_u64(h, phash);
  const StudioFsmBank *fsm = in->fsm;
  const uint32_t fcnt = (fsm && fsm->count > 0) ? (uint32_t)fsm->count : 0U;
  h = replay_fnv_u32(h, fcnt);
  if (fsm) {
    for (int i = 0; i < fsm->count; ++i) {
      const StudioNodeFsm *f = &fsm->items[i];
      const size_t slen = strlen(f->current_state);
      h = replay_fnv_u32(h, f->node_id);
      h = replay_fnv_u32(h, (uint32_t)slen);
      h = replay_fnv(h, f->current_state, slen);
    }
  }
  return h;
}

bool studio_replay_export_regression(const StudioReplaySession *rs,
                                     const char *replay_path,
                                     const char *scene_path,
                                     uint64_t expected_hash,
                                     int64_t expected_score,
                                     const char *out_test_path) {
  if (!rs || !out_test_path || !out_test_path[0])
    return false;
  char tmp[1120];
  if (SDL_snprintf(tmp, sizeof tmp, "%s.tmp", out_test_path) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  const bool ok =
      fprintf(fp,
              "mathot-replay-test-v1\n"
              "replay=%s\n"
              "scene=%s\n"
              "seed=%llu\n"
              "events=%zu\n"
              "duration_ns=%llu\n"
              "expected_hash=0x%016llx\n"
              "expected_score=%lld\n",
              replay_path ? replay_path : "", scene_path ? scene_path : "",
              (unsigned long long)rs->log.seed, rs->log.count,
              (unsigned long long)rs->elapsed_ns,
              (unsigned long long)expected_hash,
              (long long)expected_score) >= 0 &&
      fflush(fp) == 0;
  const bool closed = fclose(fp) == 0;
  if (!ok || !closed) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, out_test_path)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}
