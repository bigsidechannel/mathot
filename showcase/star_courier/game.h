#ifndef STAR_COURIER_GAME_H
#define STAR_COURIER_GAME_H

#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>

#define SC_COLS 20U
#define SC_ROWS 12U
#define SC_TILE_PX 45.0f
#define SC_MAX_CORES 6
#define SC_MAX_DRONES 4
#define SC_LEVEL_COUNT 3

enum {
  SC_CD_DASH = 0,
  SC_CD_IFRAME = 1,
};

typedef enum {
  SC_STATE_TITLE = 0,
  SC_STATE_PLAYING = 1,
  SC_STATE_PAUSED = 2,
  SC_STATE_VICTORY = 3,
  SC_STATE_GAME_OVER = 4
} ScGameState;

typedef struct {
  bool left;
  bool right;
  bool jump;
  bool dash;
  bool start_or_confirm;
  bool pause_toggle;
  bool lang_toggle;
  bool restart;
} ScInput;

typedef struct {
  MtVec2 pos;
  bool collected;
} ScCoreItem;

typedef struct {
  MtVec2 pos;
  float min_x;
  float max_x;
  float speed;
  float dir;
  bool alerted;
} ScDrone;

typedef enum {
  SC_SFX_NONE = 0,
  SC_SFX_JUMP = 1,
  SC_SFX_CORE = 2,
  SC_SFX_PORTAL = 3,
  SC_SFX_HIT = 4,
  SC_SFX_VICTORY = 5,
  SC_SFX_DASH = 6
} ScSfxEvent;

typedef struct {
  ScGameState state;
  int level;
  uint32_t tiles[SC_COLS * SC_ROWS];
  MtTilemap2 tilemap;

  MtVec2 player_pos;
  MtVec2 player_vel;
  float facing;
  bool on_ground;
  float coyote_timer;
  float dash_timer;
  int lives;
  int score;
  int best_score;

  ScCoreItem cores[SC_MAX_CORES];
  int core_count;
  int cores_collected;

  ScDrone drones[SC_MAX_DRONES];
  int drone_count;

  MtVec2 portal_pos;
  bool portal_open;

  MtCamera2D camera;
  MtFade2D fade;
  MtCooldownBank2D cooldowns;

  MtParticlePool2 *particles;
  MtI18n i18n;
  bool lang_tr;
  MtAudioMixer mixer;
  MtStereoGains last_spatial;
  MtReplayLog replay;

  uint32_t tick;
  float time_sec;
  float pulse_t;
  ScSfxEvent last_sfx;
  bool prev_pause;
  bool prev_lang;
  bool prev_start;
  bool prev_restart;
  bool prev_dash;
} ScGame;

bool sc_game_init(ScGame *g);
void sc_game_shutdown(ScGame *g);
void sc_game_load_level(ScGame *g, int level);
void sc_game_step(ScGame *g, ScInput input, float dt);
void sc_game_render(const ScGame *g, MtSoft2D *fb);
const char *sc_game_text(const ScGame *g, const char *key);
uint64_t sc_game_state_hash(const ScGame *g);

#endif
