#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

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
  return 0;
}
