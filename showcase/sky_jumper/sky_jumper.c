#include "sky_jumper.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
  SJ_CD_COYOTE = 0,
  SJ_CD_JUMP_BUF = 1,
  SJ_CD_DASH = 2,
  SJ_LAYER_PLAYER = 1U << 0U,
  SJ_LAYER_GOAL = 1U << 1U,
};

static const float SJ_GRAVITY = 920.0f;
static const float SJ_MOVE_SPEED = 240.0f;
static const float SJ_JUMP_VEL = -430.0f;
static const float SJ_DASH_VEL = 540.0f;

static void build_level(SjGame *g, uint32_t level_index) {
  g->level_index = level_index % SJ_LEVEL_COUNT;
  g->solid_count = 0;
  g->oneway_count = 0;
  g->crystals_collected = 0;
  g->crystals_total = 0;
  g->grounded = false;

  g->player = (MtBody2){
      .position = {64.0f, 260.0f},
      .half_extents = {10.0f, 14.0f},
      .velocity = {0.0f, 0.0f},
  };

  if (g->level_index == 0U) {
    g->solids[g->solid_count++] = (MtAabb2){{0.0f, 300.0f}, {960.0f, 340.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{-16.0f, 0.0f}, {0.0f, 340.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{960.0f, 0.0f}, {976.0f, 340.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{280.0f, 240.0f}, {330.0f, 300.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{540.0f, 210.0f}, {600.0f, 300.0f}};

    g->oneways[g->oneway_count++] =
        (MtAabb2){{150.0f, 235.0f}, {250.0f, 247.0f}};
    g->oneways[g->oneway_count++] =
        (MtAabb2){{380.0f, 185.0f}, {500.0f, 197.0f}};
    g->oneways[g->oneway_count++] =
        (MtAabb2){{650.0f, 170.0f}, {780.0f, 182.0f}};

    const MtVec2 pts[] = {{200.0f, 210.0f}, {440.0f, 160.0f}, {715.0f, 145.0f}};
    for (size_t i = 0; i < sizeof(pts) / sizeof(pts[0]); ++i) {
      g->crystals[g->crystals_total++] = (SjCrystal){.pos = pts[i]};
    }
    (void)mt_trigger2_init((MtAabb2){{840.0f, 240.0f}, {900.0f, 300.0f}},
                           (MtLayerFilter){SJ_LAYER_GOAL, SJ_LAYER_PLAYER},
                           &g->goal_zone);
  } else {
    g->solids[g->solid_count++] = (MtAabb2){{0.0f, 300.0f}, {960.0f, 340.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{-16.0f, 0.0f}, {0.0f, 340.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{960.0f, 0.0f}, {976.0f, 340.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{240.0f, 220.0f}, {280.0f, 300.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{470.0f, 180.0f}, {510.0f, 300.0f}};
    g->solids[g->solid_count++] = (MtAabb2){{700.0f, 200.0f}, {740.0f, 300.0f}};

    g->oneways[g->oneway_count++] =
        (MtAabb2){{120.0f, 230.0f}, {220.0f, 242.0f}};
    g->oneways[g->oneway_count++] =
        (MtAabb2){{320.0f, 175.0f}, {440.0f, 187.0f}};
    g->oneways[g->oneway_count++] =
        (MtAabb2){{560.0f, 145.0f}, {670.0f, 157.0f}};

    const MtVec2 pts[] = {{170.0f, 200.0f}, {380.0f, 148.0f}, {615.0f, 120.0f}};
    for (size_t i = 0; i < sizeof(pts) / sizeof(pts[0]); ++i) {
      g->crystals[g->crystals_total++] = (SjCrystal){.pos = pts[i]};
    }
    (void)mt_trigger2_init((MtAabb2){{830.0f, 240.0f}, {900.0f, 300.0f}},
                           (MtLayerFilter){SJ_LAYER_GOAL, SJ_LAYER_PLAYER},
                           &g->goal_zone);
  }

  (void)mt_camera2d_init(&g->camera, (MtVec2){480.0f, 320.0f});
  g->camera.position = g->player.position;
  g->camera.target = g->player.position;
  g->camera.follow_speed = 8.0f;
  (void)mt_camera2d_set_bounds(&g->camera, (MtVec2){0.0f, 0.0f},
                               (MtVec2){960.0f, 340.0f});
  (void)mt_fade2d_start(&g->fade, false, 0.35f);
  memset(&g->cooldowns, 0, sizeof(g->cooldowns));
  if (g->particles)
    mt_particles2_clear(g->particles);
}

void sj_game_init(SjGame *g, uint32_t level_index) {
  if (!g)
    return;
  memset(g, 0, sizeof(*g));
  (void)mt_particles2_create((MtParticleConfig){.capacity = 64U, .seed = 77U},
                             &g->particles);
  build_level(g, level_index);
}

void sj_game_destroy(SjGame *g) {
  if (!g)
    return;
  mt_particles2_destroy(g->particles);
  g->particles = NULL;
}

void sj_game_step(SjGame *g, SjInput input, float dt_sec) {
  if (!g || g->won || dt_sec <= 0.0f)
    return;
  const uint64_t step_ns = (uint64_t)(dt_sec * 1e9f);
  mt_cooldown2d_update(&g->cooldowns, dt_sec);
  (void)mt_fade2d_update(&g->fade, dt_sec);
  if (g->particles)
    (void)mt_particles2_step(g->particles, NULL, step_ns);

  if (input.jump_pressed)
    (void)mt_cooldown2d_trigger(&g->cooldowns, SJ_CD_JUMP_BUF, 0.14f);
  if (g->grounded)
    (void)mt_cooldown2d_trigger(&g->cooldowns, SJ_CD_COYOTE, 0.12f);

  float target_vx = input.move_x * SJ_MOVE_SPEED;
  if (input.dash_pressed && mt_cooldown2d_ready(&g->cooldowns, SJ_CD_DASH)) {
    const float dir = input.move_x < -0.1f ? -1.0f : 1.0f;
    target_vx = dir * SJ_DASH_VEL;
    (void)mt_cooldown2d_trigger(&g->cooldowns, SJ_CD_DASH, 0.65f);
    (void)mt_camera2d_add_trauma(&g->camera, 0.25f);
  }
  g->player.velocity.x = target_vx;

  if (!mt_cooldown2d_ready(&g->cooldowns, SJ_CD_JUMP_BUF) &&
      !mt_cooldown2d_ready(&g->cooldowns, SJ_CD_COYOTE)) {
    g->player.velocity.y = SJ_JUMP_VEL;
    g->grounded = false;
    (void)mt_cooldown2d_trigger(&g->cooldowns, SJ_CD_JUMP_BUF, 0.0f);
    (void)mt_cooldown2d_trigger(&g->cooldowns, SJ_CD_COYOTE, 0.0f);
    if (g->particles) {
      const MtEmitter2 em = {
          .origin = {g->player.position.x,
                     g->player.position.y + g->player.half_extents.y},
          .velocity_min = {-45.0f, -60.0f},
          .velocity_max = {45.0f, -10.0f},
          .acceleration = {0.0f, 120.0f},
          .lifetime_min_ns = 150000000ULL,
          .lifetime_max_ns = 350000000ULL,
          .size = 3.0f,
          .emit_interval_ns = 0ULL,
      };
      (void)mt_particles2_burst(g->particles, em, 6U, NULL);
    }
  }

  g->player.velocity.y += SJ_GRAVITY * dt_sec;
  if (!input.jump_held && g->player.velocity.y < -120.0f)
    g->player.velocity.y *= 0.92f;

  const float prev_bottom = g->player.position.y + g->player.half_extents.y;
  bool collided = false;
  (void)mt_body2_step_ccd(&g->player, step_ns, g->solids, g->solid_count,
                          &collided);

  bool landed = false;
  for (size_t i = 0; i < g->oneway_count; ++i) {
    const float before_vy = g->player.velocity.y;
    (void)mt_body2_resolve_oneway(&g->player, g->oneways[i], prev_bottom);
    if (before_vy > 0.0f && g->player.velocity.y == 0.0f)
      landed = true;
  }

  const float now_bottom = g->player.position.y + g->player.half_extents.y;
  for (size_t i = 0; i < g->solid_count; ++i) {
    if (g->player.position.x + g->player.half_extents.x > g->solids[i].min.x &&
        g->player.position.x - g->player.half_extents.x < g->solids[i].max.x &&
        fabsf(now_bottom - g->solids[i].min.y) <= 1.5f &&
        g->player.velocity.y >= 0.0f) {
      landed = true;
    }
  }
  g->grounded = landed;

  for (uint32_t i = 0; i < g->crystals_total; ++i) {
    if (g->crystals[i].collected)
      continue;
    const float dx = g->player.position.x - g->crystals[i].pos.x;
    const float dy = g->player.position.y - g->crystals[i].pos.y;
    if (dx * dx + dy * dy <= 24.0f * 24.0f) {
      g->crystals[i].collected = true;
      g->crystals_collected++;
      g->score += 100U;
    }
  }

  const MtAabb2 pbox = {
      .min = {g->player.position.x - g->player.half_extents.x,
              g->player.position.y - g->player.half_extents.y},
      .max = {g->player.position.x + g->player.half_extents.x,
              g->player.position.y + g->player.half_extents.y}};
  MtTriggerState goal_state = MT_TRIGGER_NONE;
  (void)mt_trigger2_update(
      &g->goal_zone, (MtTriggerProbe2){pbox, {SJ_LAYER_PLAYER, SJ_LAYER_GOAL}},
      &goal_state);
  if (goal_state == MT_TRIGGER_ENTER || goal_state == MT_TRIGGER_STAY) {
    g->score += 250U;
    if (g->level_index + 1U < SJ_LEVEL_COUNT) {
      build_level(g, g->level_index + 1U);
    } else {
      g->won = true;
    }
    return;
  }

  g->camera.target = g->player.position;
  (void)mt_camera2d_update(&g->camera, dt_sec);
}

void sj_game_render(const SjGame *g, MtSoft2D *fb) {
  if (!g || !fb)
    return;
  (void)mt_soft2d_clear(fb, (MtSoft2DColor){24, 34, 62, 255});

  for (size_t i = 0; i < g->solid_count; ++i) {
    const MtVec2 smin =
        mt_camera2d_world_to_screen(&g->camera, g->solids[i].min);
    const MtVec2 smax =
        mt_camera2d_world_to_screen(&g->camera, g->solids[i].max);
    (void)mt_soft2d_fill_rect(
        fb, smin, (MtVec2){smax.x - smin.x, smax.y - smin.y},
        (MtSoft2DColor){68, 86, 118, 255}, MT_SOFT2D_BLEND_ALPHA);
  }
  for (size_t i = 0; i < g->oneway_count; ++i) {
    const MtVec2 smin =
        mt_camera2d_world_to_screen(&g->camera, g->oneways[i].min);
    const MtVec2 smax =
        mt_camera2d_world_to_screen(&g->camera, g->oneways[i].max);
    (void)mt_soft2d_fill_rect(
        fb, smin, (MtVec2){smax.x - smin.x, smax.y - smin.y},
        (MtSoft2DColor){140, 210, 255, 255}, MT_SOFT2D_BLEND_ALPHA);
  }
  for (uint32_t i = 0; i < g->crystals_total; ++i) {
    if (g->crystals[i].collected)
      continue;
    const MtVec2 sp =
        mt_camera2d_world_to_screen(&g->camera, g->crystals[i].pos);
    (void)mt_soft2d_fill_circle(fb, sp, 7.0f,
                                (MtSoft2DColor){255, 224, 96, 255},
                                MT_SOFT2D_BLEND_ALPHA);
  }

  const MtVec2 gmin =
      mt_camera2d_world_to_screen(&g->camera, g->goal_zone.bounds.min);
  const MtVec2 gmax =
      mt_camera2d_world_to_screen(&g->camera, g->goal_zone.bounds.max);
  (void)mt_soft2d_fill_rect(
      fb, gmin, (MtVec2){gmax.x - gmin.x, gmax.y - gmin.y},
      (MtSoft2DColor){84, 232, 138, 220}, MT_SOFT2D_BLEND_ALPHA);

  const MtVec2 ppos =
      mt_camera2d_world_to_screen(&g->camera, g->player.position);
  (void)mt_soft2d_fill_rect(fb,
                            (MtVec2){ppos.x - g->player.half_extents.x,
                                     ppos.y - g->player.half_extents.y},
                            (MtVec2){g->player.half_extents.x * 2.0f,
                                     g->player.half_extents.y * 2.0f},
                            (MtSoft2DColor){255, 118, 88, 255},
                            MT_SOFT2D_BLEND_ALPHA);

  char hud[64];
  (void)snprintf(hud, sizeof(hud), "SKY JUMPER LV%u SCORE %u",
                 g->level_index + 1U, g->score);
  (void)mt_soft2d_draw_text(fb, (MtVec2){10.0f, 10.0f}, 2,
                            (MtSoft2DColor){245, 248, 255, 255}, hud);
}
