#include "game.h"
#include <math.h>
#include <string.h>

static const char *const kLevelMaps[SC_LEVEL_COUNT][SC_ROWS] = {
    {/* Sector 1: Docking Bay */
     "####################", "#..................#", "#..................#",
     "#.............C....#", "#...........####...#", "#.......C..........#",
     "#.....####.........#", "#..C...........P...#", "#..####......#####.#",
     "#..................#", "#..................#", "####################"},
    {/* Sector 2: Reactor Core */
     "####################", "#..................#", "#................P.#",
     "#..............#####", "#........C.........#", "#......#####.......#",
     "#..C...............#", "#..####.....C......#", "#..........####....#",
     "#..................#", "#..................#", "####################"},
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

static void init_i18n(ScGame *g) {
  (void)mt_i18n_init(&g->i18n, "en");
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"en", "title", "STAR COURIER"});
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"en", "prompt",
                                              "PRESS SPACE / ENTER TO LAUNCH"});
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"en", "paused", "PAUSED"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"en", "victory", "MISSION COMPLETE!"});
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"en", "gameover", "SIGNAL LOST"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"en", "sector1", "SECTOR 1: DOCKING BAY"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"en", "sector2", "SECTOR 2: REACTOR CORE"});

  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"tr", "title", "YILDIZ KURYESI"});
  (void)mt_i18n_add(
      &g->i18n, (MtI18nBinding){"tr", "prompt", "BASLAMAK ICIN SPACE / ENTER"});
  (void)mt_i18n_add(&g->i18n, (MtI18nBinding){"tr", "paused", "DURAKLATILDI"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "victory", "GOREV TAMAMLANDI!"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "gameover", "SINYAL KAYBOLDU"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "sector1", "SEKTOR 1: LIMAN"});
  (void)mt_i18n_add(&g->i18n,
                    (MtI18nBinding){"tr", "sector2", "SEKTOR 2: REAKTOR"});
}

bool sc_game_init(ScGame *g) {
  if (!g)
    return false;
  memset(g, 0, sizeof *g);
  if (mt_particles2_create((MtParticleConfig){.capacity = 64, .seed = 2026U},
                           &g->particles) != MT_SUCCESS) {
    return false;
  }
  init_i18n(g);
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

  if (level == 0) {
    g->drones[g->drone_count++] = (ScDrone){.pos = {10.5f, 10.5f},
                                            .min_x = 8.0f,
                                            .max_x = 14.5f,
                                            .speed = 2.6f,
                                            .dir = 1.0f};
  } else {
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

  const bool lang_edge = input.lang_toggle && !g->prev_lang;
  const bool pause_edge = input.pause_toggle && !g->prev_pause;
  const bool start_edge = input.start_or_confirm && !g->prev_start;
  const bool restart_edge = input.restart && !g->prev_restart;
  g->prev_lang = input.lang_toggle;
  g->prev_pause = input.pause_toggle;
  g->prev_start = input.start_or_confirm;
  g->prev_restart = input.restart;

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
  const uint32_t mask =
      (input.left ? 1U : 0U) | (input.right ? 2U : 0U) | (input.jump ? 4U : 0U);
  if (mask != 0U && g->replay.count < 4096U) {
    (void)mt_replay_push(&g->replay,
                         (MtKeyEvent){.time_ns = (uint64_t)(g->time_sec * 1e9f),
                                      .key = mask,
                                      .down = true});
  }

  /* Horizontal movement */
  const float move_speed = 6.2f;
  float vx = 0.0f;
  if (input.left)
    vx -= move_speed;
  if (input.right)
    vx += move_speed;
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
  g->player_vel.y += 28.0f * dt;
  if (g->player_vel.y > 16.0f)
    g->player_vel.y = 16.0f;

  const float hw = 0.34f;
  const float hh = 0.44f;

  /* Axis-separated tilemap collision */
  MtVec2 next_x = {g->player_pos.x + g->player_vel.x * dt, g->player_pos.y};
  if (!box_hits_tilemap(g, next_x, hw, hh)) {
    g->player_pos.x = next_x.x;
  }

  MtVec2 next_y = {g->player_pos.x, g->player_pos.y + g->player_vel.y * dt};
  if (!box_hits_tilemap(g, next_y, hw, hh)) {
    g->player_pos.y = next_y.y;
    g->on_ground = false;
  } else {
    if (g->player_vel.y > 0.0f) {
      g->on_ground = true;
    }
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

  /* Patrol hazard drones */
  for (int i = 0; i < g->drone_count; ++i) {
    ScDrone *d = &g->drones[i];
    d->pos.x += d->dir * d->speed * dt;
    if (d->pos.x <= d->min_x) {
      d->pos.x = d->min_x;
      d->dir = 1.0f;
    } else if (d->pos.x >= d->max_x) {
      d->pos.x = d->max_x;
      d->dir = -1.0f;
    }
    const float dx = g->player_pos.x - d->pos.x;
    const float dy = g->player_pos.y - d->pos.y;
    if ((dx * dx) + (dy * dy) < 0.65f * 0.65f) {
      --g->lives;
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

  /* Portal check */
  if (g->portal_open) {
    const float dx = g->player_pos.x - g->portal_pos.x;
    const float dy = g->player_pos.y - g->portal_pos.y;
    if ((dx * dx) + (dy * dy) < 0.85f * 0.85f) {
      g->score += 250;
      if (g->score > g->best_score)
        g->best_score = g->score;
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
