#include "engine_systems.h"

#include <math.h>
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
  dbg->samples[dbg->head] = (StudioProfSample){.frame_ms = frame_ms,
                                               .draw_calls = draw_calls,
                                               .alloc_count = alloc_count};
  dbg->head = (dbg->head + 1) % STUDIO_PROF_HISTORY;
  if (dbg->count < STUDIO_PROF_HISTORY)
    dbg->count++;
}

static int cmp_float(const void *a, const void *b) {
  const float fa = *(const float *)a;
  const float fb = *(const float *)b;
  return (fa > fb) - (fa < fb);
}

StudioProfStats studio_debug_compute_stats(const StudioLiveDebugger *dbg) {
  StudioProfStats st = {0};
  if (!dbg || dbg->count <= 0)
    return st;
  float sorted[STUDIO_PROF_HISTORY];
  double sum_ms = 0.0;
  uint64_t sum_draws = 0;
  for (int i = 0; i < dbg->count; ++i) {
    const StudioProfSample *s = &dbg->samples[i];
    sorted[i] = s->frame_ms;
    sum_ms += (double)s->frame_ms;
    sum_draws += s->draw_calls;
  }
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
  return st;
}
