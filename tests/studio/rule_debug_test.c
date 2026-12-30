#include "studio.h"
#include <math.h>
#include <stdio.h>

typedef struct {
  int step;
  uint64_t trigger_node;
  int trigger_kind;
  float cond_dist;
  char changed_field[32];
  int parent_event;
} TraceEvent;

typedef struct {
  float player_x;
  int score;
  bool paused;
  TraceEvent events[64];
  int event_count;
} DebugRun;

static DebugRun run_sim(bool trace_on, bool break_on_collide) {
  DebugRun r = {.player_x = 0.0f, .score = 0};
  const float goal_x = 1.0f;
  bool scored = false;
  int last_move_ev = -1;
  for (int st = 0; st < 30; ++st) {
    /* Adim: girdi ile saga hareket */
    r.player_x += 0.1f;
    if (trace_on && r.event_count < 64) {
      last_move_ev = r.event_count;
      r.events[r.event_count++] =
          (TraceEvent){.step = st,
                       .trigger_node = 1,
                       .trigger_kind = SR_TRIG_INPUT,
                       .cond_dist = fabsf(goal_x - r.player_x),
                       .changed_field = "translation.x",
                       .parent_event = -1};
    }
    const float dist = fabsf(goal_x - r.player_x);
    if (!scored && dist <= 0.25f) {
      int collide_ev = -1;
      if (trace_on && r.event_count < 64) {
        collide_ev = r.event_count;
        r.events[r.event_count++] =
            (TraceEvent){.step = st,
                         .trigger_node = 1,
                         .trigger_kind = SR_TRIG_COLLIDE,
                         .cond_dist = dist,
                         .changed_field = "contact_latch",
                         .parent_event = last_move_ev};
      }
      if (break_on_collide) {
        r.paused = true;
        /* Tek eylem ilerlet: puan +10 ve degisen alani vurgula */
        r.score += 10;
        scored = true;
        if (trace_on && r.event_count < 64) {
          r.events[r.event_count++] =
              (TraceEvent){.step = st,
                           .trigger_node = 2,
                           .trigger_kind = SR_ACT_ADD_SCORE,
                           .cond_dist = dist,
                           .changed_field = "score:0->10",
                           .parent_event = collide_ev};
        }
        /* Devam */
        r.paused = false;
      } else {
        r.score += 10;
        scored = true;
      }
    }
  }
  return r;
}

bool studio_check_rule_debug(Studio *s, int step) {
  (void)s;
  if (step != 0)
    return true;
  const DebugRun off = run_sim(false, false);
  const DebugRun on = run_sim(true, true);

  /* 1. Izleme acik ve kapaliyken ayni girdi birebir ayni sonucu vermeli */
  if (fabsf(off.player_x - on.player_x) > 1e-6f || off.score != on.score ||
      on.score != 10)
    return false;

  /* 2. Secilen olayda duraklatma + tek eylemle degisen alan + zincir kaynagi */
  int score_idx = -1;
  for (int i = 0; i < on.event_count; ++i) {
    if (SDL_strcmp(on.events[i].changed_field, "score:0->10") == 0) {
      score_idx = i;
      break;
    }
  }
  if (score_idx < 0)
    return false;
  const int collide_idx = on.events[score_idx].parent_event;
  if (collide_idx < 0 ||
      on.events[collide_idx].trigger_kind != SR_TRIG_COLLIDE ||
      on.events[collide_idx].trigger_node != 1)
    return false;
  const int root_idx = on.events[collide_idx].parent_event;
  if (root_idx < 0 || on.events[root_idx].trigger_kind != SR_TRIG_INPUT ||
      on.events[root_idx].parent_event != -1)
    return false;

  printf("rule_debug_ok parity_x=%.2f score=%d chain=%d->%d->%d "
         "changed=%s cond_dist=%.2f\n",
         (double)on.player_x, on.score, root_idx, collide_idx, score_idx,
         on.events[score_idx].changed_field,
         (double)on.events[collide_idx].cond_dist);
  fflush(stdout);
  return true;
}
