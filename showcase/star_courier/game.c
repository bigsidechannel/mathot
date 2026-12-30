#include "game.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *const kLevelMaps[SC_LEVEL_COUNT][SC_ROWS] = {
    {/* Sector 1: Docking Bay */
     "####################", "#..................#", "#..................#",
     "#.............C....#", "#...........####...#", "#.......C..........#",
     "#.....####.........#", "#..C...........P...#", "#..####......#####.#",
     "#..................#", "#..................#", "####################"},
    {/* Sector 2: Asteroid Trench */
     "####################", "#..................#", "#................P.#",
     "#..............#####", "#........C.........#", "#......#####.......#",
     "#..C...............#", "#..####.....C......#", "#..........####....#",
     "#..................#", "#..................#", "####################"},
    {/* Sector 3: Core Reactor */
     "####################", "#..C...............#", "#..####.......C..P.#",
     "#............#######", "#.......C..........#", "#.....#####........#",
     "#............C.....#", "#..###.....#####...#", "#..................#",
     "#......####........#", "#..................#", "####################"},
};

static uint64_t fnv1a_u32(uint64_t h, uint32_t v) {
  for (int i = 0; i < 4; ++i) {
    h ^= (uint64_t)((v >> (i * 8)) & 0xFFU);
    h *= 1099511628211ULL;
  }
  return h;
}

static uint64_t fnv1a_f32(uint64_t h, float v) {
  int32_t q = (int32_t)lroundf(v * 100.0f);
  return fnv1a_u32(h, (uint32_t)q);
}

static void emit_burst(ScGame *g, MtVec2 pos, int count, float speed) {
  if (!g || !g->particles || count <= 0)
    return;
  const MtEmitter2 em = {
      .origin = pos,
      .velocity_min = {-speed, -speed},
      .velocity_max = {speed, speed},
      .acceleration = {0.0f, 6.0f},
      .lifetime_min_ns = 250000000ULL,
      .lifetime_max_ns = 500000000ULL,
      .size = 0.15f,
      .emit_interval_ns = 0ULL,
  };
  (void)mt_particles2_burst(g->particles, em, (size_t)count, NULL);
}

static void trigger_spatial_sfx(ScGame *g, ScSfxEvent sfx, MtVec2 source_pos) {
  g->last_sfx = sfx;
  const MtSpatialListener listener = {
      .position = g->player_pos,
      .right = {1.0f, 0.0f},
  };
  const MtSpatialSource source = {
      .position = source_pos,
      .ref_dist = 1.5f,
      .max_dist = 20.0f,
      .rolloff = 1.0f,
  };
  MtStereoGains gains = {0};
  if (mt_audio_spatial_gains(&listener, &source, &gains) == MT_SUCCESS) {
    g->last_spatial = gains;
  }
}

static bool is_solid_cell(const ScGame *g, int col, int row) {
  if (col < 0 || row < 0 || col >= (int)SC_COLS || row >= (int)SC_ROWS)
    return true;
  return g->tiles[(size_t)row * SC_COLS + (size_t)col] == 1U;
}

static bool box_hits_tilemap(const ScGame *g, MtVec2 pos, float hw, float hh) {
  const MtAabb2 box = {
      .min = {pos.x - hw, pos.y - hh},
      .max = {pos.x + hw, pos.y + hh},
  };
  const int c0 = (int)floorf(box.min.x);
  const int c1 = (int)floorf(box.max.x);
  const int r0 = (int)floorf(box.min.y);
  const int r1 = (int)floorf(box.max.y);
  for (int r = r0; r <= r1; ++r) {
    for (int c = c0; c <= c1; ++c) {
      if (!is_solid_cell(g, c, r))
        continue;
      const MtAabb2 tile = {
          .min = {(float)c, (float)r},
          .max = {(float)(c + 1), (float)(r + 1)},
      };
      MtHit2 hit = {0};
      if (mt_collide_aabb2(box, tile, &hit) == MT_SUCCESS && hit.hit &&
          !hit.touching) {
        return true;
      }
    }
  }
  return false;
}

static bool drone_has_los(const ScGame *g, const ScDrone *d) {
  const float dx = g->player_pos.x - d->pos.x;
  const float dy = g->player_pos.y - d->pos.y;
  const float dist = sqrtf(dx * dx + dy * dy);
  if (dist < 0.2f || dist > 7.5f || fabsf(dy) > 1.2f)
    return false;
  /* Raycast against solid tiles between drone and player. */
  const MtRay2 ray = {
      .origin = d->pos, .direction = {dx, dy}, .max_dist = dist};
  for (uint32_t r = 0; r < SC_ROWS; ++r) {
    for (uint32_t c = 0; c < SC_COLS; ++c) {
      if (g->tiles[r * SC_COLS + c] != 1U)
        continue;
      MtRayHit2 hit = {0};
      const MtAabb2 tile = {{(float)c, (float)r},
                            {(float)(c + 1), (float)(r + 1)}};
      if (mt_raycast_aabb2(ray, tile, &hit) == MT_SUCCESS && hit.hit &&
          hit.distance < dist - 0.1f) {
        return false;
      }
    }
  }
  return true;
}

/* Mathot Script host callback: award sector clear bonus via script VM. */
static MtResult sc_host_award(void *ud, const int64_t *args, size_t argc,
                              int64_t *out_ret) {
  if (!ud || argc != 1 || !out_ret)
    return MT_ERROR_INVALID_ARGUMENT;
  ScGame *g = (ScGame *)ud;
  g->score += (int)args[0];
  if (g->score > g->best_score)
    g->best_score = g->score;
  *out_ret = g->score;
  return MT_SUCCESS;
}

static void apply_sector_clear_script(ScGame *g) {
  const MtVmHostBinding hosts[] = {
      {.name = "award", .fn = sc_host_award, .arity = 1},
  };
  const int64_t init_vars[2] = {g->lives, g->level + 1};
  const MtVmContext ctx = {
      .hosts = hosts,
      .host_count = 1,
      .user_data = g,
      .initial_vars = init_vars,
      .initial_var_count = 2,
  };
  const char *bonus_script = "let lives = 0;\n"
                             "let sector = 0;\n"
                             "let bonus = 250 + sector * 50 + lives * 25;\n"
                             "return award(bonus);\n";
  MtVmResult res = {0};
  if (mt_script_eval(bonus_script, &ctx, 128, &res) != MT_SUCCESS) {
    g->score += 250;
  }
}

static void init_i18n(ScGame *g) {
  (void)mt_i18n_init(&g->i18n, "en");
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"en", "title", "STAR COURIER"});
  (void)mt_i18n_add(
      &g->i18n,
      (MtI18nBinding){"en", "prompt", "SPACE/ENTER LAUNCH | SHIFT DASH"});
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"en", "paused", "PAUSED"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"en", "victory", "MISSION COMPLETE!"});
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"en", "gameover", "SIGNAL LOST"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"en", "sector1", "SECTOR 1: DOCKING BAY"});
  (void)mt_i18n_add(
      &g->i18n, (MtI18nBinding){"en", "sector2", "SECTOR 2: ASTEROID TRENCH"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"en", "sector3", "SECTOR 3: CORE REACTOR"});

  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"tr", "title", "YILDIZ KURYESI"});
  (void)mt_i18n_add(
      &g->i18n, (MtI18nBinding){"tr", "prompt", "SPACE BASLA | SHIFT ATILIM"});
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"tr", "paused", "DURAKLATILDI"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "victory", "GOREV TAMAMLANDI!"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "gameover", "SINYAL KAYBOLDU"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "sector1", "SEKTOR 1: LIMAN"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "sector2", "SEKTOR 2: ASTEROID"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "sector3", "SEKTOR 3: REAKTOR"});
}

bool sc_game_init(ScGame *g) {
  if (!g)
    return false;
  memset(g, 0, sizeof *g);
  if (mt_particles2_create((MtParticleConfig){.capacity = 96, .seed = 2026U},
                           &g->particles) != MT_SUCCESS) {
    return false;
  }
  init_i18n(g);
  (void)mt_camera2d_init(&g->camera, (MtVec2){960.0f, 540.0f});
  g->camera.position = (MtVec2){480.0f, 270.0f};
  g->camera.target = (MtVec2){480.0f, 270.0f};
  g->mixer = (MtAudioMixer){
      .master = 0.85f,
      .music = 0.55f,
      .sfx = 0.90f,
      .voice = 1.0f,
      .muted = false,
  };
  mt_replay_init(&g->replay, 2026ULL);
  g->state = SC_STATE_TITLE;
  g->lives = 3;
  g->facing = 1.0f;
  sc_game_load_level(g, 0);
  return true;
}

void sc_game_shutdown(ScGame *g) {
  if (!g)
    return;
  mt_replay_free(&g->replay);
  if (g->particles) {
    mt_particles2_destroy(g->particles);
    g->particles = NULL;
  }
}

void sc_game_load_level(ScGame *g, int level) {
  if (!g)
    return;
  if (level < 0)
    level = 0;
  if (level >= SC_LEVEL_COUNT)
    level = SC_LEVEL_COUNT - 1;
  g->level = level;
  g->core_count = 0;
  g->cores_collected = 0;
  g->drone_count = 0;
  g->portal_open = false;
  g->portal_pos = (MtVec2){16.5f, 7.5f};

  for (uint32_t r = 0; r < SC_ROWS; ++r) {
    for (uint32_t c = 0; c < SC_COLS; ++c) {
      const char ch = kLevelMaps[level][r][c];
      uint32_t tile = 0U;
      if (ch == '#') {
        tile = 1U;
      } else if (ch == 'C' && g->core_count < SC_MAX_CORES) {
        g->cores[g->core_count++] = (ScCoreItem){
            .pos = {(float)c + 0.5f, (float)r + 0.5f},
            .collected = false,
        };
      } else if (ch == 'P') {
        g->portal_pos = (MtVec2){(float)c + 0.5f, (float)r + 0.5f};
      }
      g->tiles[(size_t)r * SC_COLS + (size_t)c] = tile;
    }
  }

  g->tilemap = (MtTilemap2){
      .tiles = g->tiles,
      .columns = SC_COLS,
      .rows = SC_ROWS,
      .origin = {0.0f, 0.0f},
      .tile_size = {1.0f, 1.0f},
  };

  g->player_pos = (MtVec2){2.5f, 10.4f};
  g->player_vel = (MtVec2){0.0f, 0.0f};
  g->on_ground = true;
  g->coyote_timer = 0.0f;
  g->dash_timer = 0.0f;
  (void)mt_fade2d_start(&g->fade, false, 0.35f);

  if (level == 0) {
    g->drones[g->drone_count++] = (ScDrone){.pos = {10.5f, 10.5f},
                                            .min_x = 8.0f,
                                            .max_x = 14.5f,
                                            .speed = 2.6f,
                                            .dir = 1.0f};
  } else if (level == 1) {
    g->drones[g->drone_count++] = (ScDrone){.pos = {7.5f, 10.5f},
                                            .min_x = 5.0f,
                                            .max_x = 13.5f,
                                            .speed = 3.2f,
                                            .dir = 1.0f};
    g->drones[g->drone_count++] = (ScDrone){.pos = {11.0f, 4.5f},
                                            .min_x = 8.5f,
                                            .max_x = 13.5f,
                                            .speed = 2.4f,
                                            .dir = -1.0f};
  } else {
    g->drones[g->drone_count++] = (ScDrone){.pos = {8.5f, 10.5f},
                                            .min_x = 4.5f,
                                            .max_x = 15.5f,
                                            .speed = 3.6f,
                                            .dir = 1.0f};
    g->drones[g->drone_count++] = (ScDrone){.pos = {12.0f, 6.5f},
                                            .min_x = 7.5f,
                                            .max_x = 16.0f,
                                            .speed = 3.0f,
                                            .dir = -1.0f};
    g->drones[g->drone_count++] = (ScDrone){.pos = {9.0f, 3.5f},
                                            .min_x = 4.5f,
                                            .max_x = 12.5f,
                                            .speed = 2.8f,
                                            .dir = 1.0f};
  }
}

const char *sc_game_text(const ScGame *g, const char *key) {
  if (!g || !key)
    return "";
  const char *val = mt_i18n_get(&g->i18n, key);
  return val ? val : key;
}

void sc_game_step(ScGame *g, ScInput input, float dt) {
  if (!g || dt <= 0.0f)
    return;
  if (dt > 0.05f)
    dt = 0.05f;

  g->last_sfx = SC_SFX_NONE;
  g->time_sec += dt;
  g->pulse_t = 0.5f + 0.5f * sinf(g->time_sec * 4.0f);
  (void)mt_fade2d_update(&g->fade, dt);
  mt_cooldown2d_update(&g->cooldowns, dt);
  (void)mt_camera2d_update(&g->camera, dt);

  const bool lang_edge = input.lang_toggle && !g->prev_lang;
  const bool pause_edge = input.pause_toggle && !g->prev_pause;
  const bool start_edge = input.start_or_confirm && !g->prev_start;
  const bool restart_edge = input.restart && !g->prev_restart;
  const bool dash_edge = input.dash && !g->prev_dash;
  g->prev_lang = input.lang_toggle;
  g->prev_pause = input.pause_toggle;
  g->prev_start = input.start_or_confirm;
  g->prev_restart = input.restart;
  g->prev_dash = input.dash;

  if (lang_edge) {
    g->lang_tr = !g->lang_tr;
    (void)mt_i18n_set_locale(&g->i18n, g->lang_tr ? "tr" : "en");
  }

  if (restart_edge) {
    g->lives = 3;
    g->score = 0;
    mt_replay_free(&g->replay);
    mt_replay_init(&g->replay, 2026ULL);
    sc_game_load_level(g, 0);
    g->state = SC_STATE_PLAYING;
    return;
  }

  if (g->state == SC_STATE_TITLE) {
    if (start_edge || input.jump) {
      g->lives = 3;
      g->score = 0;
      sc_game_load_level(g, 0);
      g->state = SC_STATE_PLAYING;
    }
    return;
  }

  if (g->state == SC_STATE_VICTORY || g->state == SC_STATE_GAME_OVER) {
    if (start_edge) {
      g->lives = 3;
      g->score = 0;
      sc_game_load_level(g, 0);
      g->state = SC_STATE_PLAYING;
    }
    return;
  }

  if (pause_edge) {
    g->state =
        (g->state == SC_STATE_PLAYING) ? SC_STATE_PAUSED : SC_STATE_PLAYING;
    return;
  }

  if (g->state != SC_STATE_PLAYING)
    return;

  ++g->tick;
  const uint32_t mask = (input.left ? 1U : 0U) | (input.right ? 2U : 0U) |
                        (input.jump ? 4U : 0U) | (input.dash ? 8U : 0U);
  if (mask != 0U && g->replay.count < 4096U) {
    (void)mt_replay_push(&g->replay,
                         (MtKeyEvent){.time_ns = (uint64_t)(g->time_sec * 1e9f),
                                      .key = mask,
                                      .down = true});
  }

  /* Horizontal movement & Dash ability */
  const float move_speed = 6.2f;
  float vx = 0.0f;
  if (input.left) {
    vx -= move_speed;
    g->facing = -1.0f;
  }
  if (input.right) {
    vx += move_speed;
    g->facing = 1.0f;
  }
  if (dash_edge && mt_cooldown2d_ready(&g->cooldowns, SC_CD_DASH)) {
    g->dash_timer = 0.14f;
    (void)mt_cooldown2d_trigger(&g->cooldowns, SC_CD_DASH, 0.75f);
    emit_burst(g, g->player_pos, 10, 4.0f);
    trigger_spatial_sfx(g, SC_SFX_DASH, g->player_pos);
  }
  if (g->dash_timer > 0.0f) {
    g->dash_timer -= dt;
    vx = g->facing * 15.0f;
  }
  g->player_vel.x = vx;

  /* Coyote time + jump */
  if (g->on_ground) {
    g->coyote_timer = 0.12f;
  } else if (g->coyote_timer > 0.0f) {
    g->coyote_timer -= dt;
  }
  if (input.jump && g->coyote_timer > 0.0f) {
    g->player_vel.y = -11.4f;
    g->on_ground = false;
    g->coyote_timer = 0.0f;
    emit_burst(g, g->player_pos, 6, 2.2f);
    trigger_spatial_sfx(g, SC_SFX_JUMP, g->player_pos);
  }

  /* Gravity */
  if (g->dash_timer <= 0.0f) {
    g->player_vel.y += 28.0f * dt;
    if (g->player_vel.y > 16.0f)
      g->player_vel.y = 16.0f;
  } else {
    g->player_vel.y = 0.0f;
  }

  const float hw = 0.34f;
  const float hh = 0.44f;

  MtVec2 next_x = {g->player_pos.x + g->player_vel.x * dt, g->player_pos.y};
  if (!box_hits_tilemap(g, next_x, hw, hh)) {
    g->player_pos.x = next_x.x;
  }

  MtVec2 next_y = {g->player_pos.x, g->player_pos.y + g->player_vel.y * dt};
  if (!box_hits_tilemap(g, next_y, hw, hh)) {
    g->player_pos.y = next_y.y;
    g->on_ground = false;
  } else {
    if (g->player_vel.y > 0.0f)
      g->on_ground = true;
    g->player_vel.y = 0.0f;
  }

  /* Collect energy cores */
  for (int i = 0; i < g->core_count; ++i) {
    if (g->cores[i].collected)
      continue;
    const float dx = g->player_pos.x - g->cores[i].pos.x;
    const float dy = g->player_pos.y - g->cores[i].pos.y;
    if ((dx * dx) + (dy * dy) < 0.72f * 0.72f) {
      g->cores[i].collected = true;
      ++g->cores_collected;
      g->score += 100;
      if (g->score > g->best_score)
        g->best_score = g->score;
      emit_burst(g, g->cores[i].pos, 12, 3.6f);
      trigger_spatial_sfx(g, SC_SFX_CORE, g->cores[i].pos);
    }
  }
  g->portal_open = (g->cores_collected >= g->core_count);

  /* Patrol hazard drones with raycast line-of-sight boost */
  for (int i = 0; i < g->drone_count; ++i) {
    ScDrone *d = &g->drones[i];
    d->alerted = drone_has_los(g, d);
    const float spd = d->alerted ? d->speed * 1.45f : d->speed;
    d->pos.x += d->dir * spd * dt;
    if (d->pos.x <= d->min_x) {
      d->pos.x = d->min_x;
      d->dir = 1.0f;
    } else if (d->pos.x >= d->max_x) {
      d->pos.x = d->max_x;
      d->dir = -1.0f;
    }
    const float dx = g->player_pos.x - d->pos.x;
    const float dy = g->player_pos.y - d->pos.y;
    if ((dx * dx) + (dy * dy) < 0.65f * 0.65f &&
        mt_cooldown2d_ready(&g->cooldowns, SC_CD_IFRAME)) {
      --g->lives;
      (void)mt_camera2d_add_trauma(&g->camera, 0.7f);
      (void)mt_cooldown2d_trigger(&g->cooldowns, SC_CD_IFRAME, 1.0f);
      emit_burst(g, g->player_pos, 14, 4.5f);
      trigger_spatial_sfx(g, SC_SFX_HIT, d->pos);
      if (g->lives <= 0) {
        g->state = SC_STATE_GAME_OVER;
        return;
      }
      g->player_pos = (MtVec2){2.5f, 10.4f};
      g->player_vel = (MtVec2){0.0f, 0.0f};
    }
  }

  /* Portal check with Mathot Script bonus evaluation */
  if (g->portal_open) {
    const float dx = g->player_pos.x - g->portal_pos.x;
    const float dy = g->player_pos.y - g->portal_pos.y;
    if ((dx * dx) + (dy * dy) < 0.85f * 0.85f) {
      apply_sector_clear_script(g);
      emit_burst(g, g->portal_pos, 18, 5.0f);
      if (g->level + 1 < SC_LEVEL_COUNT) {
        trigger_spatial_sfx(g, SC_SFX_PORTAL, g->portal_pos);
        sc_game_load_level(g, g->level + 1);
      } else {
        trigger_spatial_sfx(g, SC_SFX_VICTORY, g->portal_pos);
        g->state = SC_STATE_VICTORY;
      }
    }
  }

  (void)mt_particles2_step(g->particles, NULL, (uint64_t)(dt * 1e9f));
}

void sc_game_render(const ScGame *g, MtSoft2D *fb) {
  if (!g || !fb)
    return;
  const float ts = SC_TILE_PX;
  const float ox = 30.0f + g->camera.shake_offset.x;
  const float oy = g->camera.shake_offset.y;

  (void)mt_soft2d_clear(fb, (MtSoft2DColor){11, 16, 32, 255});

  /* Subtle background starfield */
  for (int i = 0; i < 24; ++i) {
    const float sx = (float)((i * 97 + 41) % 940) + 10.0f;
    const float sy = (float)((i * 53 + 29) % 510) + 15.0f;
    (void)mt_soft2d_fill_rect(fb, (MtVec2){sx, sy}, (MtVec2){2.0f, 2.0f},
                              (MtSoft2DColor){120, 150, 210, 140},
                              MT_SOFT2D_BLEND_ALPHA);
  }

  /* Tilemap */
  for (uint32_t r = 0; r < SC_ROWS; ++r) {
    for (uint32_t c = 0; c < SC_COLS; ++c) {
      if (g->tiles[r * SC_COLS + c] == 1U) {
        (void)mt_soft2d_fill_rect(
            fb, (MtVec2){ox + (float)c * ts, oy + (float)r * ts},
            (MtVec2){ts - 1.0f, ts - 1.0f}, (MtSoft2DColor){38, 51, 77, 255},
            MT_SOFT2D_BLEND_ALPHA);
      }
    }
  }

  /* Portal + additive glow */
  const float px = ox + g->portal_pos.x * ts;
  const float py = oy + g->portal_pos.y * ts;
  if (g->portal_open) {
    (void)mt_soft2d_fill_circle(fb, (MtVec2){px, py}, 24.0f + g->pulse_t * 6.0f,
                                (MtSoft2DColor){45, 212, 191, 90},
                                MT_SOFT2D_BLEND_ADDITIVE);
  }
  (void)mt_soft2d_fill_rect(fb, (MtVec2){px - 0.4f * ts, py - 0.5f * ts},
                            (MtVec2){0.8f * ts, 1.0f * ts},
                            g->portal_open ? (MtSoft2DColor){45, 212, 191, 255}
                                           : (MtSoft2DColor){71, 85, 105, 255},
                            MT_SOFT2D_BLEND_ALPHA);

  /* Energy cores */
  for (int i = 0; i < g->core_count; ++i) {
    if (g->cores[i].collected)
      continue;
    const float cx = ox + g->cores[i].pos.x * ts;
    const float cy = oy + g->cores[i].pos.y * ts;
    (void)mt_soft2d_fill_circle(fb, (MtVec2){cx, cy}, 11.0f,
                                (MtSoft2DColor){250, 204, 21, 255},
                                MT_SOFT2D_BLEND_ALPHA);
  }

  /* Drones & alert LOS beam */
  for (int i = 0; i < g->drone_count; ++i) {
    const ScDrone *d = &g->drones[i];
    const float dx = ox + d->pos.x * ts;
    const float dy = oy + d->pos.y * ts;
    if (d->alerted) {
      (void)mt_soft2d_draw_line(
          fb, (MtVec2){dx, dy},
          (MtVec2){ox + g->player_pos.x * ts, oy + g->player_pos.y * ts},
          (MtSoft2DColor){251, 113, 133, 200});
    }
    (void)mt_soft2d_fill_rect(fb, (MtVec2){dx - 0.35f * ts, dy - 0.35f * ts},
                              (MtVec2){0.7f * ts, 0.7f * ts},
                              d->alerted ? (MtSoft2DColor){255, 60, 90, 255}
                                         : (MtSoft2DColor){244, 63, 94, 255},
                              MT_SOFT2D_BLEND_ALPHA);
  }

  /* Player */
  const MtSoft2DColor pcol = g->dash_timer > 0.0f
                                 ? (MtSoft2DColor){186, 230, 253, 255}
                                 : (MtSoft2DColor){56, 189, 248, 255};
  (void)mt_soft2d_fill_rect(fb,
                            (MtVec2){ox + (g->player_pos.x - 0.34f) * ts,
                                     oy + (g->player_pos.y - 0.44f) * ts},
                            (MtVec2){0.68f * ts, 0.88f * ts}, pcol,
                            MT_SOFT2D_BLEND_ALPHA);

  /* HUD text */
  static const char *const kSectorKeys[SC_LEVEL_COUNT] = {"sector1", "sector2",
                                                          "sector3"};
  char hud[128];
  snprintf(hud, sizeof hud, "%s  SCORE:%d  LIVES:%d  CORES:%d/%d",
           sc_game_text(g, kSectorKeys[g->level]), g->score, g->lives,
           g->cores_collected, g->core_count);
  (void)mt_soft2d_draw_text(fb, (MtVec2){38.0f, 14.0f}, 2,
                            (MtSoft2DColor){226, 232, 240, 255}, hud);

  if (g->state == SC_STATE_TITLE) {
    (void)mt_soft2d_draw_text(fb, (MtVec2){280.0f, 210.0f}, 4,
                              (MtSoft2DColor){56, 189, 248, 255},
                              sc_game_text(g, "title"));
    (void)mt_soft2d_draw_text(fb, (MtVec2){220.0f, 270.0f}, 2,
                              (MtSoft2DColor){250, 204, 21, 255},
                              sc_game_text(g, "prompt"));
  } else if (g->state == SC_STATE_PAUSED) {
    (void)mt_soft2d_draw_text(fb, (MtVec2){380.0f, 250.0f}, 4,
                              (MtSoft2DColor){248, 250, 252, 255},
                              sc_game_text(g, "paused"));
  } else if (g->state == SC_STATE_VICTORY) {
    (void)mt_soft2d_draw_text(fb, (MtVec2){240.0f, 240.0f}, 4,
                              (MtSoft2DColor){45, 212, 191, 255},
                              sc_game_text(g, "victory"));
  } else if (g->state == SC_STATE_GAME_OVER) {
    (void)mt_soft2d_draw_text(fb, (MtVec2){310.0f, 240.0f}, 4,
                              (MtSoft2DColor){244, 63, 94, 255},
                              sc_game_text(g, "gameover"));
  }

  /* Fade overlay */
  if (g->fade.alpha > 0.01f) {
    const uint8_t a = (uint8_t)(g->fade.alpha * 255.0f);
    (void)mt_soft2d_fill_rect(
        fb, (MtVec2){0.0f, 0.0f},
        (MtVec2){(float)mt_soft2d_width(fb), (float)mt_soft2d_height(fb)},
        (MtSoft2DColor){0, 0, 0, a}, MT_SOFT2D_BLEND_ALPHA);
  }
}

uint64_t sc_game_state_hash(const ScGame *g) {
  uint64_t h = 14695981039346656037ULL;
  if (!g)
    return h;
  h = fnv1a_u32(h, (uint32_t)g->state);
  h = fnv1a_u32(h, (uint32_t)g->level);
  h = fnv1a_u32(h, (uint32_t)g->score);
  h = fnv1a_u32(h, (uint32_t)g->lives);
  h = fnv1a_u32(h, (uint32_t)g->cores_collected);
  h = fnv1a_f32(h, g->player_pos.x);
  h = fnv1a_f32(h, g->player_pos.y);
  return h;
}
