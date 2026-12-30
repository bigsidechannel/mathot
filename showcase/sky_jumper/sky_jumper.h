#ifndef SKY_JUMPER_H
#define SKY_JUMPER_H

#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>

enum {
  SJ_MAX_SOLIDS = 16,
  SJ_MAX_ONEWAY = 8,
  SJ_MAX_CRYSTALS = 12,
  SJ_LEVEL_COUNT = 2,
};

typedef struct {
  float move_x;
  bool jump_pressed;
  bool jump_held;
  bool dash_pressed;
} SjInput;

typedef struct {
  MtVec2 pos;
  bool collected;
} SjCrystal;

typedef struct {
  uint32_t level_index;
  MtBody2 player;
  bool grounded;
  uint32_t score;
  uint32_t crystals_collected;
  uint32_t crystals_total;
  bool won;
  MtAabb2 solids[SJ_MAX_SOLIDS];
  size_t solid_count;
  MtAabb2 oneways[SJ_MAX_ONEWAY];
  size_t oneway_count;
  SjCrystal crystals[SJ_MAX_CRYSTALS];
  MtTriggerZone2 goal_zone;
  MtCamera2D camera;
  MtFade2D fade;
  MtCooldownBank2D cooldowns;
  MtParticlePool2 *particles;
} SjGame;

void sj_game_init(SjGame *g, uint32_t level_index);
void sj_game_destroy(SjGame *g);
void sj_game_step(SjGame *g, SjInput input, float dt_sec);
void sj_game_render(const SjGame *g, MtSoft2D *fb);

#endif
