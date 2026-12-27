#ifndef MATHOT_STUDIO_ENGINE_SYSTEMS_H
#define MATHOT_STUDIO_ENGINE_SYSTEMS_H

#include <mathot/mathot.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* =========================================================================
 * Stage 9: Input Actions & Gamepad Mapping (.input, mathot-input-v1)
 * ========================================================================= */

typedef enum {
  STUDIO_GPAXIS_NONE = -1,
  STUDIO_GPAXIS_LX_NEG = 0,
  STUDIO_GPAXIS_LX_POS = 1,
  STUDIO_GPAXIS_LY_NEG = 2,
  STUDIO_GPAXIS_LY_POS = 3,
  STUDIO_GPAXIS_LT = 4,
  STUDIO_GPAXIS_RT = 5,
  STUDIO_GPAXIS_COUNT = 6
} StudioGamepadAxisBind;

typedef struct {
  char name[32];
  uint32_t key_primary;
  uint32_t key_secondary;
  int gamepad_button; /* MtGamepadButton or -1 */
  int gamepad_axis;   /* StudioGamepadAxisBind or -1 */
  float deadzone;     /* [0.0f, 0.95f] */
  bool held;
  bool prev_held;
  bool pressed;
  bool released;
  float value;
  bool key_down;
  bool gp_btn_down;
  float gp_axis_val;
} StudioInputAction;

typedef struct {
  StudioInputAction *items;
  int count;
  int capacity;
  bool gamepad_connected;
  uint32_t active_gamepad_id;
  MtInput *mt_input;
} StudioInputMap;

void studio_input_map_init(StudioInputMap *m);
void studio_input_map_defaults(StudioInputMap *m);
void studio_input_map_clear(StudioInputMap *m);
void studio_input_map_free(StudioInputMap *m);
bool studio_input_map_copy(StudioInputMap *dst, const StudioInputMap *src);
void studio_input_map_move(StudioInputMap *dst, StudioInputMap *src);
int studio_input_map_find(const StudioInputMap *m, const char *name);
int studio_input_map_add(StudioInputMap *m, const char *name,
                         uint32_t key_primary, uint32_t key_secondary,
                         int gamepad_button, int gamepad_axis, float deadzone);
bool studio_input_map_remove(StudioInputMap *m, int index);
bool studio_input_map_rebind_key(StudioInputMap *m, int index, uint32_t key,
                                 bool secondary);
bool studio_input_map_rebind_gamepad(StudioInputMap *m, int index, int button,
                                     int axis, float deadzone);
void studio_input_map_begin_frame(StudioInputMap *m);
void studio_input_map_apply_key(StudioInputMap *m, uint32_t scancode,
                                bool down);
void studio_input_map_apply_gamepad_button(StudioInputMap *m, int button,
                                           bool down);
void studio_input_map_apply_gamepad_axis(StudioInputMap *m, int sdl_axis,
                                         float raw_value);
void studio_input_map_reset_runtime(StudioInputMap *m);
bool studio_input_map_held(const StudioInputMap *m, const char *name);
bool studio_input_map_pressed(const StudioInputMap *m, const char *name);
bool studio_input_map_released(const StudioInputMap *m, const char *name);
float studio_input_map_value(const StudioInputMap *m, const char *name);
MtVec2 studio_input_map_axis2d(const StudioInputMap *m, const char *neg_x,
                               const char *pos_x, const char *neg_y,
                               const char *pos_y);
bool studio_input_map_sync_mt_input(StudioInputMap *m, uint64_t interval_ns);
uint64_t studio_input_map_hash(const StudioInputMap *m, uint64_t seed);
bool studio_input_map_save(const StudioInputMap *m, const char *scene_path);
int studio_input_map_load(StudioInputMap *m, const char *scene_path);

/* =========================================================================
 * Stage 10: In-Game UI / HUD & Anchor Layout (.ui, mathot-ui-v1)
 * ========================================================================= */

typedef enum {
  STUDIO_UI_PANEL = 0,
  STUDIO_UI_LABEL = 1,
  STUDIO_UI_BUTTON = 2,
  STUDIO_UI_PROGRESS = 3,
  STUDIO_UI_IMAGE = 4,
  STUDIO_UI_CONTAINER_H = 5,
  STUDIO_UI_CONTAINER_V = 6,
  STUDIO_UI_KIND_COUNT = 7
} StudioUiWidgetKind;

typedef enum {
  STUDIO_ANCHOR_TOP_LEFT = 0,
  STUDIO_ANCHOR_TOP_CENTER = 1,
  STUDIO_ANCHOR_TOP_RIGHT = 2,
  STUDIO_ANCHOR_CENTER_LEFT = 3,
  STUDIO_ANCHOR_CENTER = 4,
  STUDIO_ANCHOR_CENTER_RIGHT = 5,
  STUDIO_ANCHOR_BOTTOM_LEFT = 6,
  STUDIO_ANCHOR_BOTTOM_CENTER = 7,
  STUDIO_ANCHOR_BOTTOM_RIGHT = 8,
  STUDIO_ANCHOR_STRETCH = 9,
  STUDIO_ANCHOR_COUNT = 10
} StudioUiAnchor;

typedef struct {
  uint32_t id;
  uint32_t parent_id;
  StudioUiWidgetKind kind;
  StudioUiAnchor anchor;
  float x;
  float y;
  float w;
  float h;
  float value;
  float max_value;
  uint32_t bg_hex;
  uint32_t fg_hex;
  bool visible;
  bool focusable;
  char name[32];
  char text[96];
  char action[32];
  MtRect computed;
} StudioUiWidget;

typedef struct {
  StudioUiWidget *items;
  int count;
  int capacity;
  uint32_t next_id;
  uint32_t focused_id;
} StudioGameUiBank;

void studio_game_ui_init(StudioGameUiBank *b);
void studio_game_ui_clear(StudioGameUiBank *b);
void studio_game_ui_free(StudioGameUiBank *b);
bool studio_game_ui_copy(StudioGameUiBank *dst, const StudioGameUiBank *src);
void studio_game_ui_move(StudioGameUiBank *dst, StudioGameUiBank *src);
int studio_game_ui_find(const StudioGameUiBank *b, uint32_t id);
uint32_t studio_game_ui_add(StudioGameUiBank *b, StudioUiWidget w);
bool studio_game_ui_remove(StudioGameUiBank *b, uint32_t id);
void studio_game_ui_solve_layout(StudioGameUiBank *b, float vw, float vh);
uint32_t studio_game_ui_focus_step(StudioGameUiBank *b, int delta);
const char *studio_game_ui_activate_focused(const StudioGameUiBank *b);
uint64_t studio_game_ui_hash(const StudioGameUiBank *b, uint64_t seed);
bool studio_game_ui_save(const StudioGameUiBank *b, const char *scene_path);
int studio_game_ui_load(StudioGameUiBank *b, const char *scene_path);

/* =========================================================================
 * Stage 11: 2D Audio Bus Mixer & Event Cues (.audio, mathot-audio-v1)
 * ========================================================================= */

typedef enum {
  STUDIO_BUS_MASTER = 0,
  STUDIO_BUS_MUSIC = 1,
  STUDIO_BUS_SFX = 2,
  STUDIO_BUS_UI = 3,
  STUDIO_BUS_COUNT = 4
} StudioAudioBusId;

typedef struct {
  float volume;
  bool muted;
  bool solo;
  float fade_target;
  float fade_rate; /* volume units per second; 0 = inactive */
} StudioAudioBus;

typedef struct {
  char event_name[32];
  char asset_path[128];
  StudioAudioBusId bus;
  float volume;
  float pitch;
  float spatial_radius; /* 0 = 2D non-spatial */
  bool loop;
} StudioAudioCue;

typedef struct {
  StudioAudioBus buses[STUDIO_BUS_COUNT];
  StudioAudioCue *cues;
  int cue_count;
  int cue_capacity;
  MtVec2 listener_pos;
} StudioAudioMixer;

typedef struct {
  float left;
  float right;
} StudioStereoGain;

void studio_audio_mixer_init(StudioAudioMixer *mx);
void studio_audio_mixer_clear(StudioAudioMixer *mx);
void studio_audio_mixer_free(StudioAudioMixer *mx);
bool studio_audio_mixer_copy(StudioAudioMixer *dst,
                             const StudioAudioMixer *src);
void studio_audio_mixer_move(StudioAudioMixer *dst, StudioAudioMixer *src);
void studio_audio_mixer_fade_bus(StudioAudioMixer *mx, StudioAudioBusId bus,
                                 float target_vol, float duration_sec);
void studio_audio_mixer_step(StudioAudioMixer *mx, float dt);
float studio_audio_mixer_bus_gain(const StudioAudioMixer *mx,
                                  StudioAudioBusId bus);
StudioStereoGain studio_audio_mixer_spatial_gain(const StudioAudioMixer *mx,
                                                 StudioAudioBusId bus,
                                                 float base_vol,
                                                 MtVec2 emitter_pos,
                                                 float max_radius);
int studio_audio_mixer_find_cue(const StudioAudioMixer *mx,
                                const char *event_name);
int studio_audio_mixer_set_cue(StudioAudioMixer *mx, StudioAudioCue cue);
bool studio_audio_mixer_remove_cue(StudioAudioMixer *mx,
                                   const char *event_name);
uint64_t studio_audio_mixer_hash(const StudioAudioMixer *mx, uint64_t seed);
bool studio_audio_mixer_save(const StudioAudioMixer *mx,
                             const char *scene_path);
int studio_audio_mixer_load(StudioAudioMixer *mx, const char *scene_path);

#endif
