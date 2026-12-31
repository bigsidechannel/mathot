#include "playground.h"

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#define PG_EXPORT EMSCRIPTEN_KEEPALIVE
#else
#define PG_EXPORT
#endif

PG_EXPORT MtPlayground *pg_create(void) { return mt_pg_create(); }

PG_EXPORT void pg_destroy(MtPlayground *pg) { mt_pg_destroy(pg); }

PG_EXPORT int32_t pg_compile(MtPlayground *pg, const char *source) {
  return mt_pg_compile(pg, source) ? 1 : 0;
}

PG_EXPORT int32_t pg_reset(MtPlayground *pg) { return mt_pg_reset(pg) ? 1 : 0; }

PG_EXPORT int32_t pg_step(MtPlayground *pg, uint32_t frames) {
  return mt_pg_step(pg, frames) ? 1 : 0;
}

PG_EXPORT int32_t pg_signal(MtPlayground *pg, const char *event_name,
                            int32_t payload) {
  return mt_pg_signal(pg, event_name, (int64_t)payload) ? 1 : 0;
}

PG_EXPORT void pg_set_input(MtPlayground *pg, int32_t move_x, int32_t move_y,
                            int32_t action) {
  mt_pg_set_input(pg, (MtPlaygroundInput){
                          .move_x = move_x,
                          .move_y = move_y,
                          .action = action != 0,
                      });
}

PG_EXPORT int32_t pg_snapshot_save(MtPlayground *pg) {
  return mt_pg_snapshot_save(pg) ? 1 : 0;
}

PG_EXPORT int32_t pg_snapshot_load(MtPlayground *pg) {
  return mt_pg_snapshot_load(pg) ? 1 : 0;
}

PG_EXPORT int32_t pg_has_snapshot(const MtPlayground *pg) {
  return mt_pg_has_snapshot(pg) ? 1 : 0;
}

PG_EXPORT const uint8_t *pg_pixels(const MtPlayground *pg) {
  return mt_pg_pixels(pg);
}

PG_EXPORT uint32_t pg_width(const MtPlayground *pg) { return mt_pg_width(pg); }

PG_EXPORT uint32_t pg_height(const MtPlayground *pg) {
  return mt_pg_height(pg);
}

PG_EXPORT int32_t pg_status(const MtPlayground *pg) { return mt_pg_status(pg); }

PG_EXPORT int32_t pg_fault(const MtPlayground *pg) { return mt_pg_fault(pg); }

PG_EXPORT int32_t pg_result(const MtPlayground *pg) {
  return (int32_t)mt_pg_result(pg);
}

PG_EXPORT uint32_t pg_steps(const MtPlayground *pg) {
  return (uint32_t)mt_pg_total_steps(pg);
}

PG_EXPORT uint32_t pg_frames(const MtPlayground *pg) {
  return (uint32_t)mt_pg_frame_count(pg);
}

PG_EXPORT uint32_t pg_draw_calls(const MtPlayground *pg) {
  return mt_pg_draw_calls(pg);
}

PG_EXPORT uint32_t pg_error_line(const MtPlayground *pg) {
  return mt_pg_error_line(pg);
}

PG_EXPORT uint32_t pg_error_col(const MtPlayground *pg) {
  return mt_pg_error_col(pg);
}

PG_EXPORT const char *pg_error_msg(const MtPlayground *pg) {
  return mt_pg_error_msg(pg);
}

PG_EXPORT const char *pg_log_text(const MtPlayground *pg) {
  return mt_pg_log_text(pg);
}

PG_EXPORT uint32_t pg_log_len(const MtPlayground *pg) {
  return mt_pg_log_len(pg);
}

PG_EXPORT uint32_t pg_var_count(const MtPlayground *pg) {
  return mt_pg_var_count(pg);
}

PG_EXPORT const char *pg_var_name(const MtPlayground *pg, uint32_t index) {
  return mt_pg_var_name(pg, index);
}

PG_EXPORT int32_t pg_var_value(const MtPlayground *pg, uint32_t index) {
  return (int32_t)mt_pg_var_value(pg, index);
}

PG_EXPORT int32_t pg_var_type(const MtPlayground *pg, uint32_t index) {
  return mt_pg_var_type(pg, index);
}
