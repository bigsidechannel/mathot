#include <mathot/mathot.h>
#include "check.h"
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

int main(void) {
  check_aabb_collisions();
  check_circle_and_mixed_collisions();
  check_fixed_step_equivalence();
  check_invalid_inputs();
  return 0;
}
