#ifndef MATHOT_STUDIO_ENGINE_SYSTEMS_H
#define MATHOT_STUDIO_ENGINE_SYSTEMS_H

#include <mathot/input.h>
#include <mathot/math2.h>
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

#endif
