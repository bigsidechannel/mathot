#ifndef MATHOT_RUNTIME2D_H
#define MATHOT_RUNTIME2D_H

#include <mathot/log.h>
#include <mathot/math2.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file runtime2d.h
 * @brief Pure C23 core 2D runtime utilities: camera follow/shake/bounds,
 * scene fade transitions, cooldowns, and fixed-timestep loop state.
 */

enum { MT_COOLDOWN_MAX = 32 };

/** @brief 2D runtime camera with smooth follow, world bounds, and trauma shake. */
typedef struct {
  MtVec2 position;
  MtVec2 target;
  MtVec2 viewport_size;
  MtVec2 bounds_min;
  MtVec2 bounds_max;
  MtVec2 shake_offset;
  float zoom;
  float follow_speed;
  float trauma;
  float max_shake_px;
  float trauma_decay;
  float shake_time;
  bool use_bounds;
} MtCamera2D;

/** @brief Screen fade transition state for 2D scenes. */
typedef struct {
  float alpha;
  float duration;
  float elapsed;
  int direction; /* -1 = fade in (1->0), +1 = fade out (0->1), 0 = idle */
} MtFade2D;

/** @brief Compact cooldown timer bank for abilities, i-frames, and weapons. */
typedef struct {
  float remaining[MT_COOLDOWN_MAX];
  float duration[MT_COOLDOWN_MAX];
} MtCooldownBank2D;

/** @brief Fixed-timestep accumulator with frame-delta clamping and alpha. */
typedef struct {
  double fixed_dt;
  double max_frame_dt;
  double accumulator;
  uint64_t ticks;
  float alpha;
} MtFixedLoop2D;

/** @brief Initialize a 2D camera with safe defaults (zoom=1, no bounds). */
MtResult mt_camera2d_init(MtCamera2D *cam, MtVec2 viewport_size);

/** @brief Configure world clamping bounds (min <= max). */
MtResult mt_camera2d_set_bounds(MtCamera2D *cam, MtVec2 min_pt, MtVec2 max_pt);

/** @brief Add camera shake trauma in [0, 1]. */
MtResult mt_camera2d_add_trauma(MtCamera2D *cam, float amount);

/** @brief Advance camera follow, bounds clamping, and trauma shake by dt_sec. */
MtResult mt_camera2d_update(MtCamera2D *cam, float dt_sec);

/** @brief Convert world coordinates to screen pixels. */
MtVec2 mt_camera2d_world_to_screen(const MtCamera2D *cam, MtVec2 world);

/** @brief Convert screen pixels to world coordinates. */
MtVec2 mt_camera2d_screen_to_world(const MtCamera2D *cam, MtVec2 screen);

/** @brief Start a fade-in (from 1 to 0) or fade-out (from 0 to 1). */
MtResult mt_fade2d_start(MtFade2D *fade, bool fade_out, float duration_sec);

/** @brief Advance fade transition by dt_sec; returns true when active. */
bool mt_fade2d_update(MtFade2D *fade, float dt_sec);

/** @brief Trigger cooldown slot `index` for `duration_sec` seconds. */
MtResult mt_cooldown2d_trigger(MtCooldownBank2D *bank, size_t index,
                               float duration_sec);

/** @brief Advance all cooldown slots by dt_sec. */
void mt_cooldown2d_update(MtCooldownBank2D *bank, float dt_sec);

/** @brief Query whether cooldown slot `index` is ready (remaining <= 0). */
bool mt_cooldown2d_ready(const MtCooldownBank2D *bank, size_t index);

/** @brief Normalized remaining ratio in [0, 1] for cooldown slot `index`. */
float mt_cooldown2d_ratio(const MtCooldownBank2D *bank, size_t index);

/** @brief Initialize fixed-timestep loop helper. */
MtResult mt_fixed_loop2d_init(MtFixedLoop2D *loop, double fixed_dt,
                              double max_frame_dt);

/** @brief Accumulate frame_dt and output how many fixed ticks to simulate. */
MtResult mt_fixed_loop2d_begin(MtFixedLoop2D *loop, double frame_dt,
                               size_t *out_steps);

#endif
