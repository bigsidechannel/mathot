#ifndef NOVA_SWARM_H
#define NOVA_SWARM_H

#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>

enum {
  NS_MAX_ENEMIES = 64,
  NS_MAX_BULLETS = 256,
};

typedef struct {
  MtVec2 move;
  MtVec2 aim;
  bool fire;
  bool nova_pulse;
} NsInput;

typedef struct {
  MtSteerAgent2 agent;
  float radius;
  int hp;
  bool active;
} NsEnemy;

typedef struct {
  MtVec2 pos;
  MtVec2 vel;
  float life;
  bool from_player;
  bool active;
} NsBullet;

typedef struct {
  MtVec2 arena_size;
  MtVec2 player_pos;
  int player_hp;
  uint32_t score;
  uint32_t kills;
  uint32_t wave;
  float spawn_timer;
  NsEnemy enemies[NS_MAX_ENEMIES];
  NsBullet bullets[NS_MAX_BULLETS];
  MtSpatialGrid2 grid;
  MtRng rng;
  MtCamera2D camera;
  MtCooldownBank2D cooldowns;
  MtParticlePool2 *particles;
} NsGame;

void ns_game_init(NsGame *g, uint64_t seed);
void ns_game_destroy(NsGame *g);
void ns_game_step(NsGame *g, NsInput input, float dt_sec);
void ns_game_render(const NsGame *g, MtSoft2D *fb);

#endif
