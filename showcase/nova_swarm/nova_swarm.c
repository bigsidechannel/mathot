#include "nova_swarm.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

enum {
  NS_CD_FIRE = 0,
  NS_CD_NOVA = 1,
  NS_CD_IFRAME = 2,
};

static void spawn_bullet(NsGame *g, MtVec2 pos, MtVec2 vel, bool from_player) {
  for (uint32_t i = 0; i < NS_MAX_BULLETS; ++i) {
    if (!g->bullets[i].active) {
      g->bullets[i] = (NsBullet){
          .pos = pos,
          .vel = vel,
          .life = from_player ? 1.4f : 2.6f,
          .from_player = from_player,
          .active = true,
      };
      return;
    }
  }
}

static void spawn_enemy(NsGame *g) {
  for (uint32_t i = 0; i < NS_MAX_ENEMIES; ++i) {
    if (!g->enemies[i].active) {
      const float angle = mt_rng_unit(&g->rng) * 6.2831853f;
      const float dist = 165.0f;
      MtVec2 pos = {
          g->arena_size.x * 0.5f + cosf(angle) * dist,
          g->arena_size.y * 0.5f + sinf(angle) * dist,
      };
      g->enemies[i] = (NsEnemy){
          .agent =
              {
                  .position = pos,
                  .velocity = {0.0f, 0.0f},
                  .max_speed = 72.0f + (float)g->wave * 8.0f,
                  .max_force = 240.0f,
              },
          .radius = 9.0f,
          .hp = 2,
          .active = true,
      };
      return;
    }
  }
}

void ns_game_init(NsGame *g, uint64_t seed) {
  if (!g)
    return;
  memset(g, 0, sizeof(*g));
  g->arena_size = (MtVec2){480.0f, 320.0f};
  g->player_pos = (MtVec2){240.0f, 160.0f};
  g->player_hp = 5;
  g->wave = 1U;
  (void)mt_spatial2_init(32.0f, &g->grid);
  mt_rng_seed(&g->rng, (MtRngSeed){seed, 17U});
  (void)mt_camera2d_init(&g->camera, g->arena_size);
  g->camera.position = g->player_pos;
  g->camera.target = g->player_pos;
  memset(&g->cooldowns, 0, sizeof(g->cooldowns));
  (void)mt_particles2_create((MtParticleConfig){.capacity = 128U, .seed = seed},
                             &g->particles);
  for (int i = 0; i < 6; ++i)
    spawn_enemy(g);
}

void ns_game_destroy(NsGame *g) {
  if (!g)
    return;
  mt_particles2_destroy(g->particles);
  g->particles = NULL;
}

void ns_game_step(NsGame *g, NsInput input, float dt_sec) {
  if (!g || g->player_hp <= 0 || dt_sec <= 0.0f)
    return;

  const uint64_t step_ns = (uint64_t)(dt_sec * 1e9f);
  mt_cooldown2d_update(&g->cooldowns, dt_sec);
  if (g->particles)
    (void)mt_particles2_step(g->particles, NULL, step_ns);

  float mlen = hypotf(input.move.x, input.move.y);
  if (mlen > 1.0f) {
    input.move.x /= mlen;
    input.move.y /= mlen;
  }
  g->player_pos.x += input.move.x * 165.0f * dt_sec;
  g->player_pos.y += input.move.y * 165.0f * dt_sec;
  if (g->player_pos.x < 18.0f)
    g->player_pos.x = 18.0f;
  if (g->player_pos.x > g->arena_size.x - 18.0f)
    g->player_pos.x = g->arena_size.x - 18.0f;
  if (g->player_pos.y < 18.0f)
    g->player_pos.y = 18.0f;
  if (g->player_pos.y > g->arena_size.y - 18.0f)
    g->player_pos.y = g->arena_size.y - 18.0f;

  if (input.fire && mt_cooldown2d_ready(&g->cooldowns, NS_CD_FIRE)) {
    float alen = hypotf(input.aim.x, input.aim.y);
    MtVec2 dir = alen > 1e-4f ? (MtVec2){input.aim.x / alen, input.aim.y / alen}
                              : (MtVec2){1.0f, 0.0f};
    spawn_bullet(g, g->player_pos, (MtVec2){dir.x * 360.0f, dir.y * 360.0f},
                 true);
    (void)mt_cooldown2d_trigger(&g->cooldowns, NS_CD_FIRE, 0.11f);
  }

  if (input.nova_pulse && mt_cooldown2d_ready(&g->cooldowns, NS_CD_NOVA)) {
    for (int k = 0; k < 12; ++k) {
      const float a = (float)k * (6.2831853f / 12.0f);
      spawn_bullet(g, g->player_pos,
                   (MtVec2){cosf(a) * 290.0f, sinf(a) * 290.0f}, true);
    }
    (void)mt_cooldown2d_trigger(&g->cooldowns, NS_CD_NOVA, 2.2f);
    (void)mt_camera2d_add_trauma(&g->camera, 0.45f);
  }

  g->spawn_timer += dt_sec;
  if (g->spawn_timer >= 0.42f) {
    g->spawn_timer = 0.0f;
    spawn_enemy(g);
  }

  mt_spatial2_clear(&g->grid);
  for (uint32_t i = 0; i < NS_MAX_ENEMIES; ++i) {
    if (!g->enemies[i].active)
      continue;
    MtVec2 force = {0.0f, 0.0f};
    (void)mt_steer2_seek(g->enemies[i].agent, g->player_pos, &force);
    (void)mt_steer2_integrate(&g->enemies[i].agent, force, dt_sec);

    const MtVec2 p = g->enemies[i].agent.position;
    const float r = g->enemies[i].radius;
    (void)mt_spatial2_insert(
        &g->grid,
        (MtSpatialItem2){.id = i,
                         .bounds = {{p.x - r, p.y - r}, {p.x + r, p.y + r}}});

    const float dx = p.x - g->player_pos.x;
    const float dy = p.y - g->player_pos.y;
    if (dx * dx + dy * dy < (r + 10.0f) * (r + 10.0f) &&
        mt_cooldown2d_ready(&g->cooldowns, NS_CD_IFRAME)) {
      g->player_hp--;
      (void)mt_cooldown2d_trigger(&g->cooldowns, NS_CD_IFRAME, 0.65f);
      (void)mt_camera2d_add_trauma(&g->camera, 0.6f);
    }
  }

  uint32_t hits[16];
  for (uint32_t b = 0; b < NS_MAX_BULLETS; ++b) {
    if (!g->bullets[b].active)
      continue;
    g->bullets[b].pos.x += g->bullets[b].vel.x * dt_sec;
    g->bullets[b].pos.y += g->bullets[b].vel.y * dt_sec;
    g->bullets[b].life -= dt_sec;
    if (g->bullets[b].life <= 0.0f) {
      g->bullets[b].active = false;
      continue;
    }
    if (!g->bullets[b].from_player)
      continue;

    const MtVec2 bp = g->bullets[b].pos;
    size_t count = 0;
    (void)mt_spatial2_query(&g->grid,
                            (MtSpatialQuery2){
                                .region = {{bp.x - 10.0f, bp.y - 10.0f},
                                           {bp.x + 10.0f, bp.y + 10.0f}},
                                .out_ids = hits,
                                .max_ids = 16U,
                            },
                            &count);

    for (size_t h = 0; h < count; ++h) {
      const uint32_t ei = hits[h];
      if (ei >= NS_MAX_ENEMIES || !g->enemies[ei].active)
        continue;
      const float dx = g->enemies[ei].agent.position.x - bp.x;
      const float dy = g->enemies[ei].agent.position.y - bp.y;
      const float rr = g->enemies[ei].radius + 4.0f;
      if (dx * dx + dy * dy <= rr * rr) {
        g->bullets[b].active = false;
        g->enemies[ei].hp--;
        if (g->enemies[ei].hp <= 0) {
          g->enemies[ei].active = false;
          g->kills++;
          g->score += 50U;
          g->wave = 1U + g->kills / 8U;
          if (g->particles) {
            const MtEmitter2 em = {
                .origin = g->enemies[ei].agent.position,
                .velocity_min = {-90.0f, -90.0f},
                .velocity_max = {90.0f, 90.0f},
                .acceleration = {0.0f, 0.0f},
                .lifetime_min_ns = 150000000ULL,
                .lifetime_max_ns = 350000000ULL,
                .size = 3.0f,
                .emit_interval_ns = 0ULL,
            };
            (void)mt_particles2_burst(g->particles, em, 8U, NULL);
          }
        }
        break;
      }
    }
  }

  g->camera.target = (MtVec2){g->arena_size.x * 0.5f, g->arena_size.y * 0.5f};
  (void)mt_camera2d_update(&g->camera, dt_sec);
}

void ns_game_render(const NsGame *g, MtSoft2D *fb) {
  if (!g || !fb)
    return;
  (void)mt_soft2d_clear(fb, (MtSoft2DColor){14, 16, 28, 255});

  for (uint32_t i = 0; i < NS_MAX_ENEMIES; ++i) {
    if (!g->enemies[i].active)
      continue;
    const MtVec2 sp =
        mt_camera2d_world_to_screen(&g->camera, g->enemies[i].agent.position);
    (void)mt_soft2d_fill_circle(fb, sp, g->enemies[i].radius,
                                (MtSoft2DColor){235, 76, 98, 255},
                                MT_SOFT2D_BLEND_ALPHA);
  }
  for (uint32_t b = 0; b < NS_MAX_BULLETS; ++b) {
    if (!g->bullets[b].active)
      continue;
    const MtVec2 sp =
        mt_camera2d_world_to_screen(&g->camera, g->bullets[b].pos);
    (void)mt_soft2d_fill_circle(fb, sp, 3.0f,
                                (MtSoft2DColor){96, 238, 255, 255},
                                MT_SOFT2D_BLEND_ADDITIVE);
  }

  const MtVec2 p = mt_camera2d_world_to_screen(&g->camera, g->player_pos);
  (void)mt_soft2d_fill_circle(fb, p, 9.0f, (MtSoft2DColor){120, 255, 164, 255},
                              MT_SOFT2D_BLEND_ALPHA);

  char hud[64];
  (void)snprintf(hud, sizeof(hud), "NOVA SWARM W%u K%u S%u", g->wave, g->kills,
                 g->score);
  (void)mt_soft2d_draw_text(fb, (MtVec2){10.0f, 10.0f}, 2,
                            (MtSoft2DColor){245, 248, 255, 255}, hud);
}
