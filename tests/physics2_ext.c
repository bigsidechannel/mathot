#include <math.h>
#include <mathot/mathot.h>
#include "check.h"
#include <stdio.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

typedef struct {
  uint64_t step;
  size_t zone_id;
  MtTriggerState state;
} TriggerLogEntry;

enum {
  TRIG_LOG_CAP = 32,
  TRIG_ZONE_COUNT = 3,
};

typedef struct {
  TriggerLogEntry entries[TRIG_LOG_CAP];
  size_t count;
  size_t stay_counts[TRIG_ZONE_COUNT];
} TriggerLog;

static MtAabb2 body_bounds(const MtBody2 *body) {
  return (MtAabb2){
      .min = {body->position.x - body->half_extents.x,
              body->position.y - body->half_extents.y},
      .max = {body->position.x + body->half_extents.x,
              body->position.y + body->half_extents.y},
  };
}

static void record_trigger_sweep(const uint64_t *deltas, size_t delta_count,
                                 TriggerLog *out_log) {
  const uint64_t fixed_ns = 10000000ULL;
  const uint64_t leg_steps = 120ULL;
  const uint64_t total_ns = leg_steps * 2ULL * fixed_ns;
  const MtLayerFilter player = {.layer = 1U << 0U, .mask = 1U << 2U};
  const MtLayerFilter sensor_player = {.layer = 1U << 2U, .mask = 1U << 0U};
  const MtLayerFilter sensor_ghost = {.layer = 1U << 2U, .mask = 1U << 3U};

  MtTriggerZone2 zones[TRIG_ZONE_COUNT];
  CHECK(mt_trigger2_init((MtAabb2){{2.0F, 0.0F}, {6.0F, 4.0F}}, sensor_player,
                         &zones[0]) == MT_SUCCESS);
  CHECK(mt_trigger2_init((MtAabb2){{5.0F, 0.0F}, {9.0F, 4.0F}}, sensor_player,
                         &zones[1]) == MT_SUCCESS);
  CHECK(mt_trigger2_init((MtAabb2){{3.0F, 0.0F}, {7.0F, 4.0F}}, sensor_ghost,
                         &zones[2]) == MT_SUCCESS);

  MtStepper2 stepper = {0};
  CHECK(mt_stepper2_init(fixed_ns, &stepper) == MT_SUCCESS);
  MtBody2 body = {
      .position = {0.0F, 2.0F},
      .velocity = {10.0F, 0.0F},
      .acceleration = {0.0F, 0.0F},
      .half_extents = {0.4F, 0.4F},
  };

  *out_log = (TriggerLog){0};
  uint64_t elapsed_ns = 0;
  uint64_t pending_ns = 0;
  size_t sched_idx = 0;
  while (elapsed_ns < total_ns) {
    const uint64_t rem = total_ns - elapsed_ns;
    const uint64_t sched_dt = deltas[sched_idx % delta_count];
    ++sched_idx;
    const uint64_t dt = rem < sched_dt ? rem : sched_dt;
    elapsed_ns += dt;
    pending_ns += dt;
    while (pending_ns >= fixed_ns) {
      pending_ns -= fixed_ns;
      if (stepper.step_count == leg_steps) {
        body.velocity.x = -10.0F;
      }
      size_t ran = 0;
      CHECK(mt_body2_advance(&stepper, fixed_ns, &body, NULL, 0, &ran, NULL) ==
            MT_SUCCESS);
      CHECK(ran == 1);
      const MtTriggerProbe2 probe = {
          .actor_bounds = body_bounds(&body),
          .actor_filter = player,
      };
      for (size_t z = 0; z < TRIG_ZONE_COUNT; ++z) {
        MtTriggerState st = MT_TRIGGER_NONE;
        CHECK(mt_trigger2_update(&zones[z], probe, &st) == MT_SUCCESS);
        if (st == MT_TRIGGER_ENTER || st == MT_TRIGGER_EXIT) {
          CHECK(out_log->count < TRIG_LOG_CAP);
          out_log->entries[out_log->count++] = (TriggerLogEntry){
              .step = stepper.step_count,
              .zone_id = z,
              .state = st,
          };
        } else if (st == MT_TRIGGER_STAY) {
          ++out_log->stay_counts[z];
        }
      }
    }
  }
  CHECK(stepper.step_count == leg_steps * 2ULL);
  CHECK(pending_ns == 0);
}

static void check_trigger_ordered_sequence(void) {
  static const uint64_t fixed_10ms[] = {10000000ULL};
  TriggerLog log = {0};
  record_trigger_sweep(fixed_10ms, 1, &log);

  const size_t expected_zones[8] = {0, 1, 0, 1, 1, 0, 1, 0};
  const MtTriggerState expected_states[8] = {
      MT_TRIGGER_ENTER, MT_TRIGGER_ENTER, MT_TRIGGER_EXIT, MT_TRIGGER_EXIT,
      MT_TRIGGER_ENTER, MT_TRIGGER_ENTER, MT_TRIGGER_EXIT, MT_TRIGGER_EXIT,
  };
  CHECK(log.count == 8);
  for (size_t i = 0; i < 8; ++i) {
    CHECK(log.entries[i].zone_id == expected_zones[i]);
    CHECK(log.entries[i].state == expected_states[i]);
    if (i > 0) {
      CHECK(log.entries[i].step > log.entries[i - 1].step);
    }
  }
  CHECK(log.stay_counts[0] > 0 && log.stay_counts[1] > 0);
  CHECK(log.stay_counts[2] == 0);

  /* Sınır teması giriş sayılır; 0.01 uzaklaşmak çıkış üretir. */
  const MtLayerFilter player = {.layer = 1U << 0U, .mask = 1U << 2U};
  const MtLayerFilter ghost = {.layer = 1U << 3U, .mask = 1U << 2U};
  const MtLayerFilter sensor = {.layer = 1U << 2U, .mask = 1U << 0U};
  MtTriggerZone2 zone = {0};
  MtTriggerState st = MT_TRIGGER_NONE;
  CHECK(mt_trigger2_init((MtAabb2){{2.0F, 0.0F}, {6.0F, 4.0F}}, sensor,
                         &zone) == MT_SUCCESS);
  CHECK(mt_trigger2_update(
            &zone,
            (MtTriggerProbe2){.actor_bounds = {{1.0F, 1.0F}, {2.0F, 2.0F}},
                              .actor_filter = player},
            &st) == MT_SUCCESS);
  CHECK(st == MT_TRIGGER_ENTER && zone.inside);
  CHECK(mt_trigger2_update(
            &zone,
            (MtTriggerProbe2){.actor_bounds = {{1.0F, 1.0F}, {1.99F, 2.0F}},
                              .actor_filter = player},
            &st) == MT_SUCCESS);
  CHECK(st == MT_TRIGGER_EXIT && !zone.inside);

  /* İçerideyken katman değişirse anında EXIT, geri dönünce ENTER üretir. */
  const MtTriggerProbe2 inside_player = {
      .actor_bounds = {{3.0F, 1.0F}, {4.0F, 2.0F}}, .actor_filter = player};
  const MtTriggerProbe2 inside_ghost = {
      .actor_bounds = {{3.0F, 1.0F}, {4.0F, 2.0F}}, .actor_filter = ghost};
  CHECK(mt_trigger2_update(&zone, inside_player, &st) == MT_SUCCESS &&
        st == MT_TRIGGER_ENTER);
  CHECK(mt_trigger2_update(&zone, inside_player, &st) == MT_SUCCESS &&
        st == MT_TRIGGER_STAY);
  CHECK(mt_trigger2_update(&zone, inside_ghost, &st) == MT_SUCCESS &&
        st == MT_TRIGGER_EXIT);
  CHECK(mt_trigger2_update(&zone, inside_ghost, &st) == MT_SUCCESS &&
        st == MT_TRIGGER_NONE);
  CHECK(mt_trigger2_update(&zone, inside_player, &st) == MT_SUCCESS &&
        st == MT_TRIGGER_ENTER);
}

static void check_trigger_sequence_three_framerates(void) {
  static const uint64_t hz30[] = {33333333ULL, 33333333ULL, 33333334ULL};
  static const uint64_t hz60[] = {16666666ULL, 16666667ULL, 16666667ULL};
  static const uint64_t hz120[] = {8333333ULL, 8333333ULL, 8333334ULL};

  TriggerLog logs[3];
  record_trigger_sweep(hz30, 3, &logs[0]);
  record_trigger_sweep(hz60, 3, &logs[1]);
  record_trigger_sweep(hz120, 3, &logs[2]);

  for (size_t k = 1; k < 3; ++k) {
    CHECK(logs[k].count == logs[0].count);
    for (size_t i = 0; i < logs[0].count; ++i) {
      CHECK(logs[k].entries[i].step == logs[0].entries[i].step);
      CHECK(logs[k].entries[i].zone_id == logs[0].entries[i].zone_id);
      CHECK(logs[k].entries[i].state == logs[0].entries[i].state);
    }
    for (size_t z = 0; z < TRIG_ZONE_COUNT; ++z) {
      CHECK(logs[k].stay_counts[z] == logs[0].stay_counts[z]);
    }
  }
}

static void check_trigger_invalid_inputs(void) {
  const MtLayerFilter sensor = {.layer = 1U << 2U, .mask = 1U << 0U};
  const MtLayerFilter player = {.layer = 1U << 0U, .mask = 1U << 2U};
  MtTriggerZone2 zone = {0};
  CHECK(mt_trigger2_init((MtAabb2){{0.0F, 0.0F}, {4.0F, 4.0F}}, sensor, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  zone.inside = true;
  CHECK(mt_trigger2_init((MtAabb2){{4.0F, 0.0F}, {0.0F, 4.0F}}, sensor,
                         &zone) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(zone.inside);
  CHECK(mt_trigger2_init((MtAabb2){{NAN, 0.0F}, {4.0F, 4.0F}}, sensor, &zone) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(zone.inside);

  CHECK(mt_trigger2_init((MtAabb2){{0.0F, 0.0F}, {4.0F, 4.0F}}, sensor,
                         &zone) == MT_SUCCESS);
  zone.inside = true;
  MtTriggerState st = MT_TRIGGER_STAY;
  const MtTriggerProbe2 valid_probe = {
      .actor_bounds = {{1.0F, 1.0F}, {2.0F, 2.0F}}, .actor_filter = player};
  CHECK(mt_trigger2_update(NULL, valid_probe, &st) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_trigger2_update(&zone, valid_probe, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_trigger2_update(
            &zone,
            (MtTriggerProbe2){.actor_bounds = {{3.0F, 1.0F}, {2.0F, 2.0F}},
                              .actor_filter = player},
            &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_TRIGGER_STAY && zone.inside);
  CHECK(mt_trigger2_update(
            &zone,
            (MtTriggerProbe2){.actor_bounds = {{1.0F, NAN}, {2.0F, 2.0F}},
                              .actor_filter = player},
            &st) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(st == MT_TRIGGER_STAY && zone.inside);
}

int main(void) {
  /* Katman / maske filtreleme */
  const MtLayerFilter player = {.layer = 1U << 0U,
                                .mask = (1U << 1U) | (1U << 2U)};
  const MtLayerFilter sensor = {.layer = 1U << 2U, .mask = 1U << 0U};
  const MtLayerFilter ghost = {.layer = 1U << 3U, .mask = 1U << 3U};
  if (!mt_layers_match((MtLayerPair){player, sensor}) ||
      mt_layers_match((MtLayerPair){player, ghost})) {
    fputs("physics2_ext: katman/maske eslesmesi hatali\n", stderr);
    return 1;
  }

  /* Tetikleyici bolge Enter -> Stay -> Exit */
  MtTriggerZone2 zone = {0};
  if (mt_trigger2_init((MtAabb2){{0.0F, 0.0F}, {4.0F, 4.0F}}, sensor, &zone) !=
      MT_SUCCESS) {
    return 2;
  }
  MtTriggerState st = MT_TRIGGER_NONE;
  const MtTriggerProbe2 outside = {
      .actor_bounds = {{10.0F, 10.0F}, {11.0F, 11.0F}},
      .actor_filter = player,
  };
  const MtTriggerProbe2 inside = {
      .actor_bounds = {{1.0F, 1.0F}, {2.0F, 2.0F}},
      .actor_filter = player,
  };
  const MtTriggerProbe2 wrong_layer = {
      .actor_bounds = {{1.0F, 1.0F}, {2.0F, 2.0F}},
      .actor_filter = ghost,
  };
  if (mt_trigger2_update(&zone, outside, &st) != MT_SUCCESS ||
      st != MT_TRIGGER_NONE) {
    return 3;
  }
  if (mt_trigger2_update(&zone, wrong_layer, &st) != MT_SUCCESS ||
      st != MT_TRIGGER_NONE) {
    return 4;
  }
  if (mt_trigger2_update(&zone, inside, &st) != MT_SUCCESS ||
      st != MT_TRIGGER_ENTER) {
    return 5;
  }
  if (mt_trigger2_update(&zone, inside, &st) != MT_SUCCESS ||
      st != MT_TRIGGER_STAY) {
    return 6;
  }
  if (mt_trigger2_update(&zone, outside, &st) != MT_SUCCESS ||
      st != MT_TRIGGER_EXIT) {
    return 7;
  }
  if (mt_trigger2_update(&zone, outside, &st) != MT_SUCCESS ||
      st != MT_TRIGGER_NONE) {
    return 8;
  }

  /* Daire vs dogru parcasi */
  const MtSegment2 seg = {.start = {0.0F, 0.0F}, .end = {10.0F, 0.0F}};
  MtHit2 hit = {0};
  if (mt_collide_circle_segment2((MtCircle2){{5.0F, 2.0F}, 1.0F}, seg, &hit) !=
          MT_SUCCESS ||
      hit.hit) {
    return 9;
  }
  if (mt_collide_circle_segment2((MtCircle2){{5.0F, 1.0F}, 1.0F}, seg, &hit) !=
          MT_SUCCESS ||
      !hit.hit || !hit.touching || !near_f(hit.normal.y, 1.0F)) {
    return 10;
  }
  if (mt_collide_circle_segment2((MtCircle2){{5.0F, 0.5F}, 1.0F}, seg, &hit) !=
          MT_SUCCESS ||
      !hit.hit || hit.touching || !near_f(hit.depth, 0.5F) ||
      !near_f(hit.normal.y, 1.0F)) {
    return 11;
  }
  /* Dejenere (tek nokta) segment */
  if (mt_collide_circle_segment2((MtCircle2){{0.0F, 0.5F}, 1.0F},
                                 (MtSegment2){{0.0F, 0.0F}, {0.0F, 0.0F}},
                                 &hit) != MT_SUCCESS ||
      !hit.hit || !near_f(hit.depth, 0.5F)) {
    return 12;
  }
  check_trigger_ordered_sequence();
  check_trigger_sequence_three_framerates();
  check_trigger_invalid_inputs();

  /* Raycast AABB & Circle */
  MtRayHit2 rh = {0};
  CHECK(mt_raycast_aabb2((MtRay2){{0.0F, 1.0F}, {1.0F, 0.0F}, 20.0F},
                         (MtAabb2){{5.0F, 0.0F}, {7.0F, 2.0F}},
                         &rh) == MT_SUCCESS);
  CHECK(rh.hit && near_f(rh.distance, 5.0F) && near_f(rh.normal.x, -1.0F));

  CHECK(mt_raycast_circle2((MtRay2){{0.0F, 0.0F}, {1.0F, 0.0F}, 10.0F},
                           (MtCircle2){{5.0F, 0.0F}, 1.0F}, &rh) == MT_SUCCESS);
  CHECK(rh.hit && near_f(rh.distance, 4.0F) && near_f(rh.normal.x, -1.0F));

  /* Swept AABB CCD prevents tunneling through thin walls and slides cleanly */
  const MtAabb2 thin_wall = {{5.0F, -2.0F}, {5.1F, 2.0F}};
  MtBody2 fast = {.position = {0.0F, 0.0F},
                  .velocity = {500.0F, 20.0F},
                  .acceleration = {0.0F, 0.0F},
                  .half_extents = {0.5F, 0.5F}};
  bool ccd_hit = false;
  CHECK(mt_body2_step_ccd(&fast, 20000000ULL, &thin_wall, 1, &ccd_hit) ==
        MT_SUCCESS);
  CHECK(ccd_hit && fast.position.x < 5.0F && near_f(fast.velocity.x, 0.0F) &&
        fast.velocity.y > 0.0F);

  /* CCD edge cases: initial overlap returns non-zero normal; invalid obstacle
   * leaves body unchanged. */
  MtSweepHit2 sh = {0};
  CHECK(mt_sweep_aabb2(
            (MtAabb2){{0.0F, 0.0F}, {2.0F, 2.0F}}, (MtVec2){1.0F, 0.0F},
            (MtAabb2){{1.0F, 0.0F}, {3.0F, 2.0F}}, &sh) == MT_SUCCESS);
  CHECK(sh.hit && near_f(sh.toi, 0.0F) &&
        (fabsf(sh.normal.x) > 0.5F || fabsf(sh.normal.y) > 0.5F));
  CHECK(mt_sweep_aabb2(
            (MtAabb2){{0.0F, 0.0F}, {1.0F, 1.0F}}, (MtVec2){0.0F, 0.0F},
            (MtAabb2){{5.0F, 5.0F}, {6.0F, 6.0F}}, &sh) == MT_SUCCESS &&
        !sh.hit);
  CHECK(mt_sweep_aabb2((MtAabb2){{0.0F, 0.0F}, {1.0F, 1.0F}},
                       (MtVec2){NAN, 0.0F},
                       (MtAabb2){{5.0F, 5.0F}, {6.0F, 6.0F}},
                       &sh) == MT_ERROR_INVALID_ARGUMENT);
  const MtAabb2 bad_obs = {{5.0F, 0.0F}, {2.0F, 1.0F}};
  MtBody2 keep_body = {.position = {1.0F, 2.0F},
                       .velocity = {3.0F, 4.0F},
                       .acceleration = {10.0F, -10.0F},
                       .half_extents = {0.5F, 0.5F}};
  CHECK(mt_body2_step_ccd(&keep_body, 16666667ULL, &bad_obs, 1, &ccd_hit) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(near_f(keep_body.position.x, 1.0F) &&
        near_f(keep_body.velocity.x, 3.0F));

  /* Convex Polygon SAT (overlap, separated, touching, CW winding, invalid) */
  const MtPoly2 tri_a = {.verts = {{0.0F, 0.0F}, {2.0F, 0.0F}, {1.0F, 2.0F}},
                         .count = 3};
  const MtPoly2 tri_b = {.verts = {{1.5F, 0.0F}, {3.5F, 0.0F}, {2.5F, 2.0F}},
                         .count = 3};
  const MtPoly2 tri_cw = {.verts = {{1.5F, 0.0F}, {2.5F, 2.0F}, {3.5F, 0.0F}},
                          .count = 3};
  const MtPoly2 tri_touch = {
      .verts = {{2.0F, 0.0F}, {4.0F, 0.0F}, {3.0F, 2.0F}}, .count = 3};
  const MtPoly2 tri_far = {
      .verts = {{10.0F, 0.0F}, {12.0F, 0.0F}, {11.0F, 2.0F}}, .count = 3};
  const MtPoly2 poly_degen = {
      .verts = {{1.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 1.0F}}, .count = 3};
  const MtPoly2 poly_nan = {.verts = {{NAN, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}},
                            .count = 3};
  MtHit2 ph = {0};
  CHECK(mt_collide_poly2(&tri_a, &tri_b, &ph) == MT_SUCCESS && ph.hit &&
        ph.depth > 0.0F);
  CHECK(mt_collide_poly2(&tri_a, &tri_cw, &ph) == MT_SUCCESS && ph.hit &&
        ph.depth > 0.0F);
  CHECK(mt_collide_poly2(&tri_a, &tri_touch, &ph) == MT_SUCCESS && ph.hit &&
        ph.touching && near_f(ph.depth, 0.0F));
  CHECK(mt_collide_poly2(&tri_a, &tri_far, &ph) == MT_SUCCESS && !ph.hit);
  CHECK(mt_collide_poly2(&poly_degen, &poly_degen, &ph) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_collide_poly2(&poly_nan, &tri_a, &ph) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_collide_poly2(
            &(MtPoly2){.verts = {{0.0F, 0.0F}, {1.0F, 0.0F}}, .count = 2},
            &tri_a, &ph) == MT_ERROR_INVALID_ARGUMENT);

  /* Damped spring joint pulls stretched bodies together & rejects invalid */
  MtBody2 sa = {.position = {0.0F, 0.0F}, .half_extents = {0.5F, 0.5F}};
  MtBody2 sb = {.position = {10.0F, 0.0F}, .half_extents = {0.5F, 0.5F}};
  CHECK(mt_body2_constrain_spring(&sa, &sb, 2.0F, 20.0F, 1.0F, 0.05F) ==
        MT_SUCCESS);
  CHECK(sa.velocity.x > 0.0F && sb.velocity.x < 0.0F &&
        near_f(sa.velocity.x, -sb.velocity.x));
  /* Coincident bodies are a safe no-op. */
  MtBody2 sc1 = {.position = {3.0F, 3.0F}};
  MtBody2 sc2 = {.position = {3.0F, 3.0F}};
  CHECK(mt_body2_constrain_spring(&sc1, &sc2, 1.0F, 10.0F, 1.0F, 0.016F) ==
            MT_SUCCESS &&
        near_f(sc1.velocity.x, 0.0F));
  /* Self-constraint, negative stiffness, and NaN body rejected cleanly. */
  CHECK(mt_body2_constrain_spring(&sa, &sa, 1.0F, 10.0F, 1.0F, 0.016F) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_body2_constrain_spring(&sa, &sb, 1.0F, -1.0F, 1.0F, 0.016F) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtBody2 bad_spring = {.position = {NAN, 0.0F}};
  CHECK(mt_body2_constrain_spring(&bad_spring, &sb, 1.0F, 10.0F, 1.0F,
                                  0.016F) == MT_ERROR_INVALID_ARGUMENT);

  /* One-way platform blocks descent from above, ignores ascent and horizontal
   * miss, and rejects invalid body/platform inputs. */
  const MtAabb2 plat = {{0.0F, 4.0F}, {10.0F, 4.5F}};
  MtBody2 runner = {.position = {5.0F, 4.8F},
                    .velocity = {0.0F, -3.0F},
                    .half_extents = {0.5F, 0.5F}};
  CHECK(mt_body2_resolve_oneway(&runner, plat, 4.6F) == MT_SUCCESS);
  CHECK(near_f(runner.position.y, 5.0F) && near_f(runner.velocity.y, 0.0F));
  runner.position.y = 4.2F;
  runner.velocity.y = 5.0F;
  CHECK(mt_body2_resolve_oneway(&runner, plat, 3.5F) == MT_SUCCESS);
  CHECK(near_f(runner.position.y, 4.2F) && near_f(runner.velocity.y, 5.0F));
  /* Horizontal miss is ignored. */
  MtBody2 outside_runner = {.position = {15.0F, 4.8F},
                            .velocity = {0.0F, -3.0F},
                            .half_extents = {0.5F, 0.5F}};
  CHECK(mt_body2_resolve_oneway(&outside_runner, plat, 4.6F) == MT_SUCCESS);
  CHECK(near_f(outside_runner.position.y, 4.8F) &&
        near_f(outside_runner.velocity.y, -3.0F));
  /* Invalid NaN prev_bottom_y and negative half_extents rejected. */
  CHECK(mt_body2_resolve_oneway(&runner, plat, NAN) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtBody2 bad_runner = {.position = {5.0F, 4.8F},
                        .velocity = {0.0F, -1.0F},
                        .half_extents = {-0.5F, 0.5F}};
  CHECK(mt_body2_resolve_oneway(&bad_runner, plat, 4.6F) ==
        MT_ERROR_INVALID_ARGUMENT);
  return 0;
}
