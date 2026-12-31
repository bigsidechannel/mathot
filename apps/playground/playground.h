#ifndef MATHOT_PLAYGROUND_H
#define MATHOT_PLAYGROUND_H

#include <mathot/script_vm.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Fixed software canvas and sandbox limits for the Script 2.0
 * playground. */
enum : uint32_t {
  MT_PG_WIDTH = 360U,
  MT_PG_HEIGHT = 240U,
  MT_PG_LOG_CAP = 2048U,
  MT_PG_MAX_DRAWS_PER_FRAME = 512U,
  MT_PG_MAX_STEPS_PER_FRAME = 8000U,
  MT_PG_MAX_VARS = 32U,
  MT_PG_FRAME_NS = 16666667U
};

/** @brief Opaque Mathot Script 2.0 interactive playground instance. */
typedef struct MtPlayground MtPlayground;

/** @brief Per-frame player input forwarded to key_x/key_y/key_action hosts. */
typedef struct {
  int32_t move_x; /**< Horizontal axis, clamped to -1..1. */
  int32_t move_y; /**< Vertical axis, clamped to -1..1. */
  bool action;    /**< Action button state. */
} MtPlaygroundInput;

MtPlayground *mt_pg_create(void);
void mt_pg_destroy(MtPlayground *pg);

bool mt_pg_compile(MtPlayground *pg, const char *source);
bool mt_pg_reset(MtPlayground *pg);
bool mt_pg_step(MtPlayground *pg, uint32_t frames);
bool mt_pg_signal(MtPlayground *pg, const char *event_name, int64_t payload);
void mt_pg_set_input(MtPlayground *pg, MtPlaygroundInput input);

bool mt_pg_snapshot_save(MtPlayground *pg);
bool mt_pg_snapshot_load(MtPlayground *pg);
bool mt_pg_has_snapshot(const MtPlayground *pg);

const uint8_t *mt_pg_pixels(const MtPlayground *pg);
uint32_t mt_pg_width(const MtPlayground *pg);
uint32_t mt_pg_height(const MtPlayground *pg);

int32_t mt_pg_status(const MtPlayground *pg);
int32_t mt_pg_fault(const MtPlayground *pg);
int64_t mt_pg_result(const MtPlayground *pg);
uint64_t mt_pg_total_steps(const MtPlayground *pg);
uint64_t mt_pg_frame_count(const MtPlayground *pg);
uint32_t mt_pg_draw_calls(const MtPlayground *pg);

uint32_t mt_pg_error_line(const MtPlayground *pg);
uint32_t mt_pg_error_col(const MtPlayground *pg);
const char *mt_pg_error_msg(const MtPlayground *pg);

const char *mt_pg_log_text(const MtPlayground *pg);
uint32_t mt_pg_log_len(const MtPlayground *pg);

uint32_t mt_pg_var_count(const MtPlayground *pg);
const char *mt_pg_var_name(const MtPlayground *pg, uint32_t index);
int64_t mt_pg_var_value(const MtPlayground *pg, uint32_t index);
int32_t mt_pg_var_type(const MtPlayground *pg, uint32_t index);

#endif
