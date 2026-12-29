#include <mathot/mathot.h>
#include "check.h"
#include <float.h>
#include <math.h>
#include <stdint.h>

static uint64_t ms(uint64_t value) { return value * 1000000ULL; }

static bool near_f(float a, float b) { return fabsf(a - b) < 1e-5f; }

static void check_aabb_collisions(void) {
  const MtAabb2 base = {.min = {0, 0}, .max = {4, 4}};
  MtHit2 hit = {0};

  /* Ayrık */
  CHECK(mt_collide_aabb2(base, (MtAabb2){.min = {5, 0}, .max = {8, 4}}, &hit) ==
        MT_SUCCESS);
  CHECK(!hit.hit && !hit.touching && hit.depth == 0.0f);

  /* Sınırda temas */
  CHECK(mt_collide_aabb2(base, (MtAabb2){.min = {4, 1}, .max = {7, 3}}, &hit) ==
        MT_SUCCESS);
  CHECK(hit.hit && hit.touching && hit.depth == 0.0f);
  CHECK(near_f(hit.normal.x, -1.0f) && near_f(hit.normal.y, 0.0f));

  /* Kesişme */
  CHECK(mt_collide_aabb2(base, (MtAabb2){.min = {3, 1}, .max = {6, 5}}, &hit) ==
        MT_SUCCESS);
  CHECK(hit.hit && !hit.touching && near_f(hit.depth, 1.0f));
  CHECK(near_f(hit.normal.x, -1.0f) && near_f(hit.normal.y, 0.0f));

  /* Tam çakışma (sıfır boyutlu ve özdeş kutular) */
  CHECK(mt_collide_aabb2(base, base, &hit) == MT_SUCCESS);
  CHECK(hit.hit && !hit.touching && near_f(hit.depth, 4.0f));
  const MtAabb2 point = {.min = {2, 2}, .max = {2, 2}};
  CHECK(mt_collide_aabb2(point, point, &hit) == MT_SUCCESS);
  CHECK(hit.hit && hit.touching && hit.depth == 0.0f);
}

static void check_circle_and_mixed_collisions(void) {
  const MtCircle2 c1 = {.center = {0, 0}, .radius = 2};
  MtHit2 hit = {0};

  /* Ayrık daireler */
  CHECK(mt_collide_circle2(c1, (MtCircle2){.center = {5, 0}, .radius = 2},
                           &hit) == MT_SUCCESS);
  CHECK(!hit.hit && !hit.touching);

  /* Temas eden daireler */
  CHECK(mt_collide_circle2(c1, (MtCircle2){.center = {4, 0}, .radius = 2},
                           &hit) == MT_SUCCESS);
  CHECK(hit.hit && hit.touching && hit.depth == 0.0f);
  CHECK(near_f(hit.normal.x, -1.0f) && near_f(hit.normal.y, 0.0f));

  /* Kesişen daireler */
  CHECK(mt_collide_circle2(c1, (MtCircle2){.center = {3, 0}, .radius = 2},
                           &hit) == MT_SUCCESS);
  CHECK(hit.hit && !hit.touching && near_f(hit.depth, 1.0f));
  CHECK(near_f(hit.normal.x, -1.0f) && near_f(hit.normal.y, 0.0f));

  /* Kutu - daire: ayrık, temas, dıştan kesişme, merkez içeride */
  const MtAabb2 box = {.min = {0, 0}, .max = {4, 4}};
  CHECK(mt_collide_aabb2_circle2(box,
                                 (MtCircle2){.center = {7, 2}, .radius = 2},
                                 &hit) == MT_SUCCESS);
  CHECK(!hit.hit);

  CHECK(mt_collide_aabb2_circle2(box,
                                 (MtCircle2){.center = {6, 2}, .radius = 2},
                                 &hit) == MT_SUCCESS);
  CHECK(hit.hit && hit.touching && hit.depth == 0.0f);
  CHECK(near_f(hit.normal.x, -1.0f) && near_f(hit.normal.y, 0.0f));

  CHECK(mt_collide_aabb2_circle2(box,
                                 (MtCircle2){.center = {5, 2}, .radius = 2},
                                 &hit) == MT_SUCCESS);
  CHECK(hit.hit && !hit.touching && near_f(hit.depth, 1.0f));
  CHECK(near_f(hit.normal.x, -1.0f) && near_f(hit.normal.y, 0.0f));

  CHECK(mt_collide_aabb2_circle2(box,
                                 (MtCircle2){.center = {3.5f, 2}, .radius = 1},
                                 &hit) == MT_SUCCESS);
  CHECK(hit.hit && !hit.touching && near_f(hit.depth, 1.5f));
  CHECK(near_f(hit.normal.x, -1.0f) && near_f(hit.normal.y, 0.0f));
}

static void check_fixed_step_equivalence(void) {
  const MtAabb2 obstacles[] = {
      {.min = {-10, -1}, .max = {20, 0}},
      {.min = {6, 0}, .max = {7, 5}},
  };
  const MtBody2 start = {
      .position = {0, 3},
      .velocity = {5, 2},
      .acceleration = {0, -10},
      .half_extents = {0.5f, 0.5f},
  };
  const uint64_t total_ns = ms(1500);
  const uint64_t fixed_ns = ms(10);

  MtStepper2 ref_stepper = {0};
  MtBody2 ref_body = start;
  size_t ref_steps = 0;
  bool ref_collided = false;
  CHECK(mt_stepper2_init(fixed_ns, &ref_stepper) == MT_SUCCESS);
  CHECK(mt_body2_advance(&ref_stepper, total_ns, &ref_body, obstacles, 2,
                         &ref_steps, &ref_collided) == MT_SUCCESS);
  CHECK(ref_steps == 150);
  CHECK(ref_stepper.step_count == 150);
  CHECK(ref_stepper.accumulator_ns == 0);
  CHECK(ref_collided);
  CHECK(ref_body.position.y >= 0.5f - 1e-4f);
  CHECK(ref_body.position.x <= 5.5f + 1e-4f);

  /* Farklı kare aralıkları ve düzensiz adımlar birebir aynı sonucu vermeli. */
  const uint64_t intervals[] = {ms(1), ms(4), 16666667ULL, ms(33), ms(75)};
  for (size_t k = 0; k < sizeof(intervals) / sizeof(intervals[0]); ++k) {
    MtStepper2 stepper = {0};
    MtBody2 body = start;
    CHECK(mt_stepper2_init(fixed_ns, &stepper) == MT_SUCCESS);
    uint64_t done = 0;
    bool collided = false;
    while (done < total_ns) {
      const uint64_t rem = total_ns - done;
      const uint64_t dt = rem < intervals[k] ? rem : intervals[k];
      bool step_hit = false;
      CHECK(mt_body2_advance(&stepper, dt, &body, obstacles, 2, NULL,
                             &step_hit) == MT_SUCCESS);
      collided = collided || step_hit;
      done += dt;
    }
    CHECK(stepper.step_count == ref_stepper.step_count);
    CHECK(stepper.accumulator_ns == ref_stepper.accumulator_ns);
    CHECK(body.position.x == ref_body.position.x);
    CHECK(body.position.y == ref_body.position.y);
    CHECK(body.velocity.x == ref_body.velocity.x);
    CHECK(body.velocity.y == ref_body.velocity.y);
    CHECK(collided == ref_collided);
  }
}

static void check_invalid_inputs(void) {
  MtHit2 sentinel = {.hit = true, .touching = true, .depth = 9.0f};
  CHECK(mt_collide_aabb2((MtAabb2){.min = {2, 0}, .max = {1, 2}},
                         (MtAabb2){.min = {0, 0}, .max = {1, 1}},
                         &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_collide_circle2((MtCircle2){.center = {0, 0}, .radius = -1},
                           (MtCircle2){.center = {0, 0}, .radius = 1},
                           &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_collide_aabb2_circle2((MtAabb2){.min = {NAN, 0}, .max = {1, 1}},
                                 (MtCircle2){.center = {0, 0}, .radius = 1},
                                 &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_collide_aabb2((MtAabb2){0}, (MtAabb2){0}, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.depth == 9.0f);

  MtStepper2 stepper = {0};
  CHECK(mt_stepper2_init(0, &stepper) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_stepper2_init(ms(10), NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_stepper2_init(ms(10), &stepper) == MT_SUCCESS);

  MtBody2 bad_body = {.half_extents = {-1, 1}};
  CHECK(mt_body2_step(&bad_body, ms(10), NULL, 0, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtBody2 ok_body = {.half_extents = {1, 1}};
  CHECK(mt_body2_step(&ok_body, 0, NULL, 0, NULL) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_body2_step(&ok_body, ms(10), NULL, 1, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  stepper.accumulator_ns = UINT64_MAX - 5;
  CHECK(mt_body2_advance(&stepper, 10, &ok_body, NULL, 0, NULL, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
}

typedef struct {
  float px;
  float py;
  float vx;
  float vy;
  bool collided;
} BodySnapshot;

typedef struct {
  const uint64_t *deltas;
  size_t delta_count;
} FrameSchedule;

enum {
  DET_STEP_COUNT = 240,
  DET_ACT_RIGHT = 0,
  DET_ACT_LEFT = 1,
  DET_ACT_JUMP = 2,
  DET_KEY_RIGHT = 101,
  DET_KEY_LEFT = 102,
  DET_KEY_JUMP = 103,
};

static void run_input_physics_schedule(FrameSchedule schedule,
                                       BodySnapshot out_trace[DET_STEP_COUNT],
                                       MtStepper2 *out_stepper,
                                       MtBody2 *out_body) {
  const uint64_t fixed_ns = ms(10);
  const uint64_t total_ns = (uint64_t)DET_STEP_COUNT * fixed_ns;
  const MtAabb2 obstacles[] = {
      {.min = {-20.0f, -1.0f}, .max = {30.0f, 0.0f}},
      {.min = {3.0f, 1.5f}, .max = {6.5f, 2.0f}},
      {.min = {9.0f, 0.0f}, .max = {10.0f, 8.0f}},
      {.min = {-20.0f, 8.0f}, .max = {30.0f, 9.0f}},
  };
  const MtKeyEvent script[] = {
      {.time_ns = ms(50), .key = DET_KEY_RIGHT, .down = true},
      {.time_ns = ms(400), .key = DET_KEY_JUMP, .down = true},
      {.time_ns = ms(520), .key = DET_KEY_JUMP, .down = false},
      {.time_ns = ms(1300), .key = DET_KEY_RIGHT, .down = false},
      {.time_ns = ms(1350), .key = DET_KEY_LEFT, .down = true},
      {.time_ns = ms(1500), .key = DET_KEY_JUMP, .down = true},
      {.time_ns = ms(1620), .key = DET_KEY_JUMP, .down = false},
      {.time_ns = ms(2100), .key = DET_KEY_LEFT, .down = false},
  };
  const size_t event_count = sizeof(script) / sizeof(script[0]);

  MtInput *input = NULL;
  CHECK(mt_input_create(fixed_ns, &input) == MT_SUCCESS);
  CHECK(mt_input_bind(input, DET_KEY_RIGHT, DET_ACT_RIGHT) == MT_SUCCESS);
  CHECK(mt_input_bind(input, DET_KEY_LEFT, DET_ACT_LEFT) == MT_SUCCESS);
  CHECK(mt_input_bind(input, DET_KEY_JUMP, DET_ACT_JUMP) == MT_SUCCESS);

  MtStepper2 stepper = {0};
  CHECK(mt_stepper2_init(fixed_ns, &stepper) == MT_SUCCESS);
  MtBody2 body = {
      .position = {0.0f, 0.5f},
      .velocity = {0.0f, 0.0f},
      .acceleration = {0.0f, -12.0f},
      .half_extents = {0.5f, 0.5f},
  };

  uint64_t elapsed_ns = 0;
  size_t sched_idx = 0;
  size_t next_ev = 0;
  size_t step_idx = 0;
  while (elapsed_ns < total_ns) {
    const uint64_t rem = total_ns - elapsed_ns;
    const uint64_t sched_dt = schedule.deltas[sched_idx % schedule.delta_count];
    ++sched_idx;
    elapsed_ns += rem < sched_dt ? rem : sched_dt;
    while (next_ev < event_count && script[next_ev].time_ns <= elapsed_ns) {
      CHECK(mt_input_push(input, script[next_ev]) == MT_SUCCESS);
      ++next_ev;
    }
    MtStep step = {0};
    while (mt_input_step(input, elapsed_ns, &step)) {
      const bool move_right = step.actions[DET_ACT_RIGHT].held;
      const bool move_left = step.actions[DET_ACT_LEFT].held;
      if (move_right && !move_left) {
        body.acceleration.x = body.velocity.x < 5.5f ? 12.0f : 0.0f;
      } else if (move_left && !move_right) {
        body.acceleration.x = body.velocity.x > -5.5f ? -12.0f : 0.0f;
      } else {
        body.acceleration.x = 0.0f;
        body.velocity.x *= 0.9f;
      }
      if (step.actions[DET_ACT_JUMP].presses > 0) {
        body.velocity.y = 7.5f;
      }
      size_t ran = 0;
      bool step_hit = false;
      CHECK(mt_body2_advance(&stepper, fixed_ns, &body, obstacles, 4, &ran,
                             &step_hit) == MT_SUCCESS);
      CHECK(ran == 1);
      CHECK(step_idx < DET_STEP_COUNT);
      out_trace[step_idx] = (BodySnapshot){
          .px = body.position.x,
          .py = body.position.y,
          .vx = body.velocity.x,
          .vy = body.velocity.y,
          .collided = step_hit,
      };
      ++step_idx;
    }
  }

  mt_input_destroy(input);
  CHECK(next_ev == event_count);
  CHECK(step_idx == DET_STEP_COUNT);
  CHECK(stepper.step_count == DET_STEP_COUNT);
  CHECK(stepper.accumulator_ns == 0);
  *out_stepper = stepper;
  *out_body = body;
}

static void check_three_framerates_input_determinism(void) {
  static const uint64_t hz30[] = {33333333ULL, 33333333ULL, 33333334ULL};
  static const uint64_t hz60[] = {16666666ULL, 16666667ULL, 16666667ULL};
  static const uint64_t hz120[] = {8333333ULL, 8333333ULL, 8333334ULL};
  static const uint64_t jitter[] = {4000000ULL, 16666667ULL, 33333333ULL,
                                    8333333ULL, 47666667ULL};
  const FrameSchedule schedules[] = {
      {hz30, sizeof(hz30) / sizeof(hz30[0])},
      {hz60, sizeof(hz60) / sizeof(hz60[0])},
      {hz120, sizeof(hz120) / sizeof(hz120[0])},
      {jitter, sizeof(jitter) / sizeof(jitter[0])},
  };

  BodySnapshot ref_trace[DET_STEP_COUNT];
  MtStepper2 ref_stepper = {0};
  MtBody2 ref_body = {0};
  run_input_physics_schedule(schedules[0], ref_trace, &ref_stepper, &ref_body);

  float max_x = ref_trace[0].px;
  float max_y = ref_trace[0].py;
  float max_vx = ref_trace[0].vx;
  float min_vx = ref_trace[0].vx;
  size_t collision_steps = 0;
  for (size_t i = 0; i < DET_STEP_COUNT; ++i) {
    if (ref_trace[i].px > max_x)
      max_x = ref_trace[i].px;
    if (ref_trace[i].py > max_y)
      max_y = ref_trace[i].py;
    if (ref_trace[i].vx > max_vx)
      max_vx = ref_trace[i].vx;
    if (ref_trace[i].vx < min_vx)
      min_vx = ref_trace[i].vx;
    if (ref_trace[i].collided)
      ++collision_steps;
  }
  CHECK(max_y > 2.0f);
  CHECK(max_x > 4.0f);
  CHECK(max_vx > 3.0f && min_vx < -1.0f);
  CHECK(collision_steps > 0);

  for (size_t s = 1; s < sizeof(schedules) / sizeof(schedules[0]); ++s) {
    BodySnapshot trace[DET_STEP_COUNT];
    MtStepper2 stepper = {0};
    MtBody2 body = {0};
    run_input_physics_schedule(schedules[s], trace, &stepper, &body);
    CHECK(stepper.step_count == ref_stepper.step_count);
    CHECK(stepper.accumulator_ns == ref_stepper.accumulator_ns);
    CHECK(body.position.x == ref_body.position.x);
    CHECK(body.position.y == ref_body.position.y);
    CHECK(body.velocity.x == ref_body.velocity.x);
    CHECK(body.velocity.y == ref_body.velocity.y);
    for (size_t i = 0; i < DET_STEP_COUNT; ++i) {
      CHECK(trace[i].px == ref_trace[i].px);
      CHECK(trace[i].py == ref_trace[i].py);
      CHECK(trace[i].vx == ref_trace[i].vx);
      CHECK(trace[i].vy == ref_trace[i].vy);
      CHECK(trace[i].collided == ref_trace[i].collided);
    }
  }
}

static void check_platform_friction(void) {
  MtBody2 rider = {.position = {0, 0.5f},
                   .acceleration = {0, -10},
                   .half_extents = {0.5f, 0.5f}};
  MtBody2 slider = rider;
  MtAabb2 floor = {{-20, -1}, {20, 0}};
  for (int i = 0; i < 30; ++i) {
    const float speed = i < 10 ? 2 : -2;
    floor.min.x += speed * 0.1f;
    floor.max.x += speed * 0.1f;
    CHECK(mt_body2_step(&rider, ms(100), NULL, 0, NULL) == MT_SUCCESS);
    CHECK(mt_body2_step(&slider, ms(100), NULL, 0, NULL) == MT_SUCCESS);
    CHECK(mt_body2_resolve_platform(&rider, floor, speed, 0.5f) == MT_SUCCESS);
    CHECK(mt_body2_resolve_platform(&slider, floor, speed, 0) == MT_SUCCESS);
    const float expected = i < 10 ? fminf(2, 0.5f * (float)(i + 1))
                                  : fmaxf(-2, 2 - 0.5f * (float)(i - 9));
    CHECK(near_f(rider.velocity.x, expected));
    CHECK(rider.position.y == 0.5f && rider.velocity.y == 0);
    CHECK(slider.position.x == 0 && slider.velocity.x == 0);
  }
  CHECK(rider.position.x < 0);
  rider.position.x = floor.max.x + 1;
  rider.velocity.y = -1;
  CHECK(mt_body2_resolve_platform(&rider, floor, 8, 2) == MT_SUCCESS);
  CHECK(rider.velocity.x == -2 && rider.velocity.y == -1);
  rider.position.x = 0;
  rider.velocity.y = 1;
  CHECK(mt_body2_resolve_platform(&rider, floor, 8, 2) == MT_SUCCESS);
  CHECK(rider.velocity.y == 1);
  CHECK(mt_body2_resolve_platform(&rider, floor, 0, -1) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_body2_resolve_platform(&rider, floor, NAN, 1) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_body2_resolve_platform(NULL, floor, 0, 1) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(rider.velocity.x == -2 && rider.velocity.y == 1);
}

static void check_distance_restart(void) {
  MtBody2 history[120][2];
  for (int run = 0; run < 2; ++run) {
    MtBody2 a = {
        .position = {-1, 0}, .velocity = {-1, 1}, .acceleration = {0, -2}};
    MtBody2 b = {
        .position = {1, 0}, .velocity = {1, -1}, .acceleration = {0, -2}};
    for (int i = 0; i < 120; ++i) {
      CHECK(mt_body2_step(&a, ms(10), NULL, 0, NULL) == MT_SUCCESS);
      CHECK(mt_body2_step(&b, ms(10), NULL, 0, NULL) == MT_SUCCESS);
      CHECK(mt_body2_constrain_distance(&a, &b, 2) == MT_SUCCESS);
      const float dx = b.position.x - a.position.x;
      const float dy = b.position.y - a.position.y;
      CHECK(near_f(hypotf(dx, dy), 2));
      CHECK(near_f(dx * (b.velocity.x - a.velocity.x) +
                       dy * (b.velocity.y - a.velocity.y),
                   0));
      CHECK(near_f(a.position.x + b.position.x, 0));
      CHECK(near_f(a.velocity.y + b.velocity.y, -0.04f * (float)(i + 1)));
      if (i == 0)
        CHECK(a.velocity.y > 0.9f && b.velocity.y < -0.9f);
      const MtBody2 pair[2] = {a, b};
      for (int j = 0; j < 2; ++j) {
        if (run == 0) {
          history[i][j] = pair[j];
        } else {
          CHECK(history[i][j].position.x == pair[j].position.x);
          CHECK(history[i][j].position.y == pair[j].position.y);
          CHECK(history[i][j].velocity.x == pair[j].velocity.x);
          CHECK(history[i][j].velocity.y == pair[j].velocity.y);
        }
      }
    }
  }
  MtBody2 a = {.velocity = {3, 0}}, b = {0};
  CHECK(mt_body2_constrain_distance(&a, &b, 1) == MT_ERROR_INVALID_ARGUMENT);
  b.position.x = 2;
  CHECK(mt_body2_constrain_distance(&a, &a, 1) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_body2_constrain_distance(&a, &b, 0) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_body2_constrain_distance(&a, &b, NAN) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_body2_constrain_distance(&a, NULL, 1) == MT_ERROR_INVALID_ARGUMENT);
  b.position.x = FLT_MAX;
  CHECK(mt_body2_constrain_distance(&a, &b, 1) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(a.velocity.x == 3 && b.velocity.x == 0);
  CHECK(a.position.x == 0 && b.position.x == FLT_MAX);
}

int main(void) {
  check_platform_friction();
  check_distance_restart();
  check_aabb_collisions();
  check_circle_and_mixed_collisions();
  check_fixed_step_equivalence();
  check_three_framerates_input_determinism();
  check_invalid_inputs();
  return 0;
}
