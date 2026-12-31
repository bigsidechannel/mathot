#include "playground.h"

#include <limits.h>
#include <mathot/log.h>
#include <mathot/soft2d.h>
#include <stdlib.h>
#include <string.h>

enum : size_t {
  PG_FB_BYTES = (size_t)MT_PG_WIDTH * (size_t)MT_PG_HEIGHT * 4U,
  PG_HOST_COUNT = 12U,
  PG_MAX_FRAMES_PER_STEP = 120U
};

/** @brief Bounded writable character buffer used by the copy/append helpers. */
typedef struct {
  char *data; /**< Destination bytes (may be NULL). */
  size_t cap; /**< Total capacity including the trailing NUL slot. */
} PgBuf;

/** @brief Inclusive integer clamp bounds. */
typedef struct {
  int64_t lo; /**< Lower bound. */
  int64_t hi; /**< Upper bound. */
} PgRange;

struct MtPlayground {
  MtSoft2D *fb;
  MtVm2Program prog;
  MtVm2State vm;
  MtVm2Program scratch_prog;
  MtVm2State scratch_vm;
  MtScript2Error err;
  MtVm2VarWatch vars[MT_PG_MAX_VARS];
  size_t var_count;
  uint8_t snap_vm[MT_VM2_SNAPSHOT_MAX_BYTES];
  uint8_t snap_fb[PG_FB_BYTES];
  char snap_log[MT_PG_LOG_CAP];
  char log[MT_PG_LOG_CAP];
  size_t snap_vm_len;
  size_t snap_log_len;
  size_t log_len;
  uint64_t frame_count;
  uint64_t snap_frame_count;
  uint32_t draw_calls;
  uint32_t snap_draw_calls;
  int32_t move_x;
  int32_t move_y;
  bool action;
  bool has_prog;
  bool has_snap;
};

static int64_t clamp_i64(int64_t v, PgRange range) {
  return v < range.lo ? range.lo : (v > range.hi ? range.hi : v);
}

static uint8_t clamp_u8(int64_t v) {
  return (uint8_t)clamp_i64(v, (PgRange){.lo = 0, .hi = 255});
}

static float clamp_coord(int64_t v) {
  return (float)clamp_i64(v, (PgRange){.lo = -2000, .hi = 2000});
}

static float clamp_dim(int64_t v) {
  return (float)clamp_i64(v, (PgRange){.lo = 0, .hi = 1000});
}

static float clamp_radius(int64_t v) {
  return (float)clamp_i64(v, (PgRange){.lo = 1, .hi = 200});
}

static void pg_copy_bytes(uint8_t *dst, const uint8_t *src, size_t n) {
  if (!dst || !src)
    return;
  for (size_t i = 0U; i < n; ++i)
    dst[i] = src[i];
}

static void pg_put_chars(PgBuf buf, size_t at, const char *src, size_t n) {
  if (!buf.data || !src || buf.cap == 0U || at >= buf.cap)
    return;
  const size_t room = (buf.cap - 1U) - at;
  const size_t count = n < room ? n : room;
  for (size_t i = 0U; i < count; ++i)
    buf.data[at + i] = src[i];
  buf.data[at + count] = '\0';
}

static void pg_shift_chars(PgBuf buf, size_t drop) {
  if (!buf.data || buf.cap == 0U || drop == 0U)
    return;
  size_t len = 0U;
  while (len < buf.cap && buf.data[len] != '\0')
    ++len;
  if (drop >= len) {
    buf.data[0] = '\0';
    return;
  }
  for (size_t i = 0U; i + drop < len; ++i)
    buf.data[i] = buf.data[i + drop];
  buf.data[len - drop] = '\0';
}

static size_t pg_i64_to_dec(PgBuf buf, int64_t v) {
  if (!buf.data || buf.cap == 0U)
    return 0U;
  char digits[24];
  size_t ndigits = 0U;
  const bool negative = v < 0;
  uint64_t mag = negative ? (uint64_t)(-(v + 1)) + 1ULL : (uint64_t)v;
  do {
    digits[ndigits++] = (char)('0' + (int)(mag % 10ULL));
    mag /= 10ULL;
  } while (mag != 0U && ndigits < sizeof digits);
  size_t written = 0U;
  if (negative && written + 1U < buf.cap)
    buf.data[written++] = '-';
  while (ndigits > 0U && written + 1U < buf.cap) {
    --ndigits;
    buf.data[written++] = digits[ndigits];
  }
  buf.data[written] = '\0';
  return written;
}

static void pg_append_log(MtPlayground *pg, const char *text) {
  if (!pg || !text || !text[0])
    return;
  const PgBuf buf = {.data = pg->log, .cap = MT_PG_LOG_CAP};
  const size_t n = strlen(text);
  const size_t keep = MT_PG_LOG_CAP - 1U;
  if (n >= keep) {
    pg_put_chars(buf, 0U, text + (n - keep), keep);
    pg->log_len = keep;
    return;
  }
  if (pg->log_len + n >= MT_PG_LOG_CAP) {
    const size_t drop = (pg->log_len + n + 1U) - MT_PG_LOG_CAP;
    if (drop < pg->log_len) {
      pg_shift_chars(buf, drop);
      pg->log_len -= drop;
    } else {
      pg->log_len = 0U;
      pg->log[0] = '\0';
    }
  }
  pg_put_chars(buf, pg->log_len, text, n);
  pg->log_len += n;
}

static void pg_err_begin(MtPlayground *pg, const char *text) {
  pg_put_chars((PgBuf){.data = pg->err.message, .cap = sizeof pg->err.message},
               0U, text, strlen(text));
}

static void pg_err_append(MtPlayground *pg, const char *text) {
  const PgBuf buf = {.data = pg->err.message, .cap = sizeof pg->err.message};
  pg_put_chars(buf, strlen(pg->err.message), text, strlen(text));
}

static void pg_err_append_i64(MtPlayground *pg, int64_t v) {
  char num[24];
  const size_t n = pg_i64_to_dec((PgBuf){.data = num, .cap = sizeof num}, v);
  const PgBuf buf = {.data = pg->err.message, .cap = sizeof pg->err.message};
  pg_put_chars(buf, strlen(pg->err.message), num, n);
}

static bool pg_consume_draw(MtPlayground *pg) {
  if (!pg || !pg->fb || pg->draw_calls >= MT_PG_MAX_DRAWS_PER_FRAME)
    return false;
  pg->draw_calls++;
  return true;
}

static MtResult host_clear(void *ud, const int64_t *a, size_t n, int64_t *out) {
  MtPlayground *pg = ud;
  if (!pg || n != 3U || !pg_consume_draw(pg)) {
    *out = 0;
    return MT_SUCCESS;
  }
  const MtSoft2DColor c = {clamp_u8(a[0]), clamp_u8(a[1]), clamp_u8(a[2]),
                           255U};
  *out = (mt_soft2d_clear(pg->fb, c) == MT_SUCCESS) ? 1 : 0;
  return MT_SUCCESS;
}

static MtResult host_rect(void *ud, const int64_t *a, size_t n, int64_t *out) {
  MtPlayground *pg = ud;
  if (!pg || n != 7U || !pg_consume_draw(pg)) {
    *out = 0;
    return MT_SUCCESS;
  }
  const MtVec2 pos = {clamp_coord(a[0]), clamp_coord(a[1])};
  const MtVec2 size = {clamp_dim(a[2]), clamp_dim(a[3])};
  const MtSoft2DColor c = {clamp_u8(a[4]), clamp_u8(a[5]), clamp_u8(a[6]),
                           255U};
  *out = (mt_soft2d_fill_rect(pg->fb, pos, size, c, MT_SOFT2D_BLEND_ALPHA) ==
          MT_SUCCESS)
             ? 1
             : 0;
  return MT_SUCCESS;
}

static MtResult host_circle(void *ud, const int64_t *a, size_t n,
                            int64_t *out) {
  MtPlayground *pg = ud;
  if (!pg || n != 6U || !pg_consume_draw(pg)) {
    *out = 0;
    return MT_SUCCESS;
  }
  const MtVec2 center = {clamp_coord(a[0]), clamp_coord(a[1])};
  const float r = clamp_radius(a[2]);
  const MtSoft2DColor c = {clamp_u8(a[3]), clamp_u8(a[4]), clamp_u8(a[5]),
                           255U};
  *out = (mt_soft2d_fill_circle(pg->fb, center, r, c, MT_SOFT2D_BLEND_ALPHA) ==
          MT_SUCCESS)
             ? 1
             : 0;
  return MT_SUCCESS;
}

static MtResult host_glow(void *ud, const int64_t *a, size_t n, int64_t *out) {
  MtPlayground *pg = ud;
  if (!pg || n != 6U || !pg_consume_draw(pg)) {
    *out = 0;
    return MT_SUCCESS;
  }
  const MtVec2 center = {clamp_coord(a[0]), clamp_coord(a[1])};
  const float r = clamp_radius(a[2]);
  const MtSoft2DColor c = {clamp_u8(a[3]), clamp_u8(a[4]), clamp_u8(a[5]),
                           110U};
  *out = (mt_soft2d_fill_circle(pg->fb, center, r, c,
                                MT_SOFT2D_BLEND_ADDITIVE) == MT_SUCCESS)
             ? 1
             : 0;
  return MT_SUCCESS;
}

static MtResult host_line(void *ud, const int64_t *a, size_t n, int64_t *out) {
  MtPlayground *pg = ud;
  if (!pg || n != 7U || !pg_consume_draw(pg)) {
    *out = 0;
    return MT_SUCCESS;
  }
  const MtVec2 p0 = {clamp_coord(a[0]), clamp_coord(a[1])};
  const MtVec2 p1 = {clamp_coord(a[2]), clamp_coord(a[3])};
  const MtSoft2DColor c = {clamp_u8(a[4]), clamp_u8(a[5]), clamp_u8(a[6]),
                           255U};
  *out = (mt_soft2d_draw_line(pg->fb, p0, p1, c) == MT_SUCCESS) ? 1 : 0;
  return MT_SUCCESS;
}

static MtResult host_log_int(void *ud, const int64_t *a, size_t n,
                             int64_t *out) {
  MtPlayground *pg = ud;
  if (!pg || n != 1U) {
    *out = 0;
    return MT_SUCCESS;
  }
  char line[48];
  const size_t len =
      pg_i64_to_dec((PgBuf){.data = line, .cap = sizeof line}, a[0]);
  if (len + 1U < sizeof line) {
    line[len] = '\n';
    line[len + 1U] = '\0';
  }
  pg_append_log(pg, line);
  *out = a[0];
  return MT_SUCCESS;
}

static MtResult host_key_x(void *ud, const int64_t *a, size_t n, int64_t *out) {
  const MtPlayground *pg = ud;
  (void)a;
  *out = (pg && n == 0U) ? (int64_t)pg->move_x : 0;
  return MT_SUCCESS;
}

static MtResult host_key_y(void *ud, const int64_t *a, size_t n, int64_t *out) {
  const MtPlayground *pg = ud;
  (void)a;
  *out = (pg && n == 0U) ? (int64_t)pg->move_y : 0;
  return MT_SUCCESS;
}

static MtResult host_key_action(void *ud, const int64_t *a, size_t n,
                                int64_t *out) {
  const MtPlayground *pg = ud;
  (void)a;
  *out = (pg && n == 0U && pg->action) ? 1 : 0;
  return MT_SUCCESS;
}

static MtResult host_frame(void *ud, const int64_t *a, size_t n, int64_t *out) {
  const MtPlayground *pg = ud;
  (void)a;
  *out = (pg && n == 0U) ? (int64_t)pg->frame_count : 0;
  return MT_SUCCESS;
}

static MtResult host_canvas_w(void *ud, const int64_t *a, size_t n,
                              int64_t *out) {
  (void)ud;
  (void)a;
  *out = (n == 0U) ? (int64_t)MT_PG_WIDTH : 0;
  return MT_SUCCESS;
}

static MtResult host_canvas_h(void *ud, const int64_t *a, size_t n,
                              int64_t *out) {
  (void)ud;
  (void)a;
  *out = (n == 0U) ? (int64_t)MT_PG_HEIGHT : 0;
  return MT_SUCCESS;
}

static const MtVm2HostBinding *pg_hosts(void) {
  static const MtVm2Type kInts3[3] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_INT,
                                      MT_VM2_TYPE_INT};
  static const MtVm2Type kInts6[6] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_INT,
                                      MT_VM2_TYPE_INT, MT_VM2_TYPE_INT,
                                      MT_VM2_TYPE_INT, MT_VM2_TYPE_INT};
  static const MtVm2Type kInts7[7] = {
      MT_VM2_TYPE_INT, MT_VM2_TYPE_INT, MT_VM2_TYPE_INT, MT_VM2_TYPE_INT,
      MT_VM2_TYPE_INT, MT_VM2_TYPE_INT, MT_VM2_TYPE_INT};
  static const MtVm2Type kInts1[1] = {MT_VM2_TYPE_INT};
  static const MtVm2HostBinding kBindings[PG_HOST_COUNT] = {
      {"clear", host_clear, 3U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kInts3},
      {"rect", host_rect, 7U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT, kInts7},
      {"circle", host_circle, 6U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kInts6},
      {"glow", host_glow, 6U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT, kInts6},
      {"line", host_line, 7U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT, kInts7},
      {"log_int", host_log_int, 1U, MT_VM2_CAP_UI, MT_VM2_TYPE_INT, kInts1},
      {"key_x", host_key_x, 0U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_INT, NULL},
      {"key_y", host_key_y, 0U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_INT, NULL},
      {"key_action", host_key_action, 0U, MT_VM2_CAP_WORLD_READ,
       MT_VM2_TYPE_INT, NULL},
      {"frame", host_frame, 0U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_INT, NULL},
      {"canvas_w", host_canvas_w, 0U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_INT,
       NULL},
      {"canvas_h", host_canvas_h, 0U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_INT,
       NULL},
  };
  return kBindings;
}

static MtVm2Context pg_ctx(MtPlayground *pg) {
  return (MtVm2Context){
      .hosts = pg_hosts(),
      .host_count = PG_HOST_COUNT,
      .user_data = pg,
  };
}

static MtVm2Sandbox pg_sandbox(void) {
  MtVm2Sandbox sb = mt_vm2_sandbox_default();
  sb.max_steps_per_resume = MT_PG_MAX_STEPS_PER_FRAME;
  sb.max_total_steps = 0U;
  sb.max_host_calls = 0U;
  sb.allowed_caps = MT_VM2_CAP_SAFE_GAMEPLAY;
  return sb;
}

static void pg_refresh_vars(MtPlayground *pg) {
  pg->var_count = 0U;
  if (!pg->has_prog)
    return;
  MtVm2StackFrame frames[MT_VM2_CALL_STACK_MAX + 1U];
  const size_t nframes = mt_vm2_debug_stack(&pg->vm, &pg->prog, frames,
                                            MT_VM2_CALL_STACK_MAX + 1U);
  const size_t active =
      mt_vm2_debug_locals(&pg->vm, &pg->prog, 0U, pg->vars, MT_PG_MAX_VARS);
  pg->var_count = active;
  if (nframes > 1U && pg->var_count < MT_PG_MAX_VARS) {
    MtVm2VarWatch main_vars[MT_PG_MAX_VARS];
    const size_t main_count = mt_vm2_debug_locals(
        &pg->vm, &pg->prog, (uint8_t)(nframes - 1U), main_vars, MT_PG_MAX_VARS);
    for (size_t i = 0U; i < main_count && pg->var_count < MT_PG_MAX_VARS; ++i) {
      bool dup = false;
      for (size_t j = 0U; j < active; ++j) {
        if (strcmp(pg->vars[j].name, main_vars[i].name) == 0) {
          dup = true;
          break;
        }
      }
      if (!dup)
        pg->vars[pg->var_count++] = main_vars[i];
    }
  }
}

static void pg_clear_bg(MtPlayground *pg) {
  const MtSoft2DColor bg = {13U, 17U, 24U, 255U};
  (void)mt_soft2d_clear(pg->fb, bg);
}

static void pg_set_runtime_err(MtPlayground *pg) {
  const uint32_t fault_pc = pg->vm.pc > 0U ? pg->vm.pc - 1U : 0U;
  pg->err.line = mt_vm2_pc_line(&pg->prog, fault_pc);
  pg->err.column = 1U;
  switch (pg->vm.fault) {
  case MT_VM2_FAULT_STEP_BUDGET:
    pg_err_begin(pg, "Step budget exceeded (");
    pg_err_append_i64(pg, (int64_t)MT_PG_MAX_STEPS_PER_FRAME);
    pg_err_append(pg, "/frame). Add wait_frames(1).");
    break;
  case MT_VM2_FAULT_ARITHMETIC:
    pg_err_begin(pg, "Arithmetic fault (division by zero or overflow).");
    break;
  case MT_VM2_FAULT_OUT_OF_BOUNDS:
    pg_err_begin(pg, "Array index or register out of bounds.");
    break;
  case MT_VM2_FAULT_CALL_DEPTH:
    pg_err_begin(pg, "Call stack depth limit reached.");
    break;
  case MT_VM2_FAULT_ARRAY_QUOTA:
    pg_err_begin(pg, "Array storage quota exceeded.");
    break;
  case MT_VM2_FAULT_INVALID_WAIT:
    pg_err_begin(pg, "Invalid negative wait duration.");
    break;
  default:
    pg_err_begin(pg, "Runtime fault code ");
    pg_err_append_i64(pg, (int64_t)pg->vm.fault);
    pg_err_append(pg, ".");
    break;
  }
}

MtPlayground *mt_pg_create(void) {
  MtPlayground *pg = calloc(1U, sizeof *pg);
  if (!pg)
    return NULL;
  if (mt_soft2d_create(MT_PG_WIDTH, MT_PG_HEIGHT, &pg->fb) != MT_SUCCESS) {
    free(pg);
    return NULL;
  }
  pg_clear_bg(pg);
  return pg;
}

void mt_pg_destroy(MtPlayground *pg) {
  if (!pg)
    return;
  mt_soft2d_destroy(pg->fb);
  free(pg);
}

bool mt_pg_reset(MtPlayground *pg) {
  if (!pg || !pg->has_prog)
    return false;
  pg->err = (MtScript2Error){0};
  pg->log[0] = '\0';
  pg->log_len = 0U;
  pg->frame_count = 0U;
  pg->draw_calls = 0U;
  pg_clear_bg(pg);
  if (mt_vm2_init(&pg->vm, &pg->prog, pg_sandbox()) != MT_SUCCESS)
    return false;
  const MtVm2Context ctx = pg_ctx(pg);
  const MtResult r = mt_vm2_resume(&pg->vm, &pg->prog, &ctx);
  if (r != MT_SUCCESS || pg->vm.status == MT_VM2_STATUS_FAULTED)
    pg_set_runtime_err(pg);
  pg_refresh_vars(pg);
  return r == MT_SUCCESS && pg->vm.status != MT_VM2_STATUS_FAULTED;
}

bool mt_pg_compile(MtPlayground *pg, const char *source) {
  if (!pg || !source)
    return false;
  pg->scratch_prog = (MtVm2Program){0};
  MtScript2Error err = {0};
  const MtResult r = mt_script2_compile(source, pg_hosts(), PG_HOST_COUNT,
                                        &pg->scratch_prog, &err);
  if (r != MT_SUCCESS) {
    pg->err = err;
    return false;
  }
  pg->prog = pg->scratch_prog;
  pg->has_prog = true;
  pg->has_snap = false;
  pg->snap_vm_len = 0U;
  return mt_pg_reset(pg);
}

bool mt_pg_step(MtPlayground *pg, uint32_t frames) {
  if (!pg || !pg->has_prog || frames == 0U)
    return false;
  if (frames > PG_MAX_FRAMES_PER_STEP)
    frames = PG_MAX_FRAMES_PER_STEP;
  const MtVm2Context ctx = pg_ctx(pg);
  const MtVm2TickInput tick = {.frames = 1ULL, .delta_ns = MT_PG_FRAME_NS};
  bool ok = true;
  for (uint32_t i = 0U; i < frames; ++i) {
    if (pg->vm.status == MT_VM2_STATUS_FINISHED)
      break;
    if (pg->vm.status == MT_VM2_STATUS_FAULTED) {
      ok = false;
      break;
    }
    pg->draw_calls = 0U;
    pg->frame_count++;
    const MtResult r = mt_vm2_tick(&pg->vm, &pg->prog, &ctx, tick);
    if (r != MT_SUCCESS || pg->vm.status == MT_VM2_STATUS_FAULTED) {
      pg_set_runtime_err(pg);
      ok = false;
      break;
    }
  }
  pg_refresh_vars(pg);
  return ok;
}

bool mt_pg_signal(MtPlayground *pg, const char *event_name, int64_t payload) {
  if (!pg || !pg->has_prog || !event_name || !event_name[0])
    return false;
  const MtVm2Context ctx = pg_ctx(pg);
  bool delivered = false;
  pg->draw_calls = 0U;
  const MtResult r = mt_vm2_signal(
      &pg->vm, &pg->prog, &ctx,
      (MtVm2Event){.name = event_name, .payload = payload}, &delivered);
  if (r != MT_SUCCESS || pg->vm.status == MT_VM2_STATUS_FAULTED)
    pg_set_runtime_err(pg);
  pg_refresh_vars(pg);
  return delivered;
}

void mt_pg_set_input(MtPlayground *pg, MtPlaygroundInput input) {
  if (!pg)
    return;
  pg->move_x =
      (int32_t)clamp_i64((int64_t)input.move_x, (PgRange){.lo = -1, .hi = 1});
  pg->move_y =
      (int32_t)clamp_i64((int64_t)input.move_y, (PgRange){.lo = -1, .hi = 1});
  pg->action = input.action;
}

bool mt_pg_snapshot_save(MtPlayground *pg) {
  if (!pg || !pg->has_prog)
    return false;
  size_t written = 0U;
  if (mt_vm2_snapshot_save(&pg->vm, pg->snap_vm, sizeof pg->snap_vm,
                           &written) != MT_SUCCESS)
    return false;
  const uint8_t *px = mt_soft2d_pixels(pg->fb);
  if (!px)
    return false;
  pg_copy_bytes(pg->snap_fb, px, PG_FB_BYTES);
  pg_put_chars((PgBuf){.data = pg->snap_log, .cap = MT_PG_LOG_CAP}, 0U, pg->log,
               pg->log_len);
  pg->snap_vm_len = written;
  pg->snap_log_len = pg->log_len;
  pg->snap_frame_count = pg->frame_count;
  pg->snap_draw_calls = pg->draw_calls;
  pg->has_snap = true;
  return true;
}

bool mt_pg_snapshot_load(MtPlayground *pg) {
  if (!pg || !pg->has_prog || !pg->has_snap)
    return false;
  pg->scratch_vm = (MtVm2State){0};
  if (mt_vm2_snapshot_load(&pg->scratch_vm, &pg->prog, pg->snap_vm,
                           pg->snap_vm_len) != MT_SUCCESS)
    return false;
  const uint8_t *px = mt_soft2d_pixels(pg->fb);
  if (!px)
    return false;
  pg->vm = pg->scratch_vm;
  pg->err = (MtScript2Error){0};
  pg->frame_count = pg->snap_frame_count;
  pg->draw_calls = pg->snap_draw_calls;
  pg->log_len = pg->snap_log_len;
  pg_put_chars((PgBuf){.data = pg->log, .cap = MT_PG_LOG_CAP}, 0U, pg->snap_log,
               pg->log_len);
  const MtSoft2DBlit blit = {
      .src_rgba = pg->snap_fb,
      .src_w = MT_PG_WIDTH,
      .src_h = MT_PG_HEIGHT,
      .dst_pos = {0.0f, 0.0f},
      .dst_size = {(float)MT_PG_WIDTH, (float)MT_PG_HEIGHT},
      .tint = {255U, 255U, 255U, 255U},
      .blend = MT_SOFT2D_BLEND_ALPHA,
  };
  (void)mt_soft2d_blit_rgba(pg->fb, blit);
  pg_refresh_vars(pg);
  return true;
}

bool mt_pg_has_snapshot(const MtPlayground *pg) { return pg && pg->has_snap; }

const uint8_t *mt_pg_pixels(const MtPlayground *pg) {
  return pg && pg->fb ? mt_soft2d_pixels(pg->fb) : NULL;
}

uint32_t mt_pg_width(const MtPlayground *pg) {
  return pg && pg->fb ? mt_soft2d_width(pg->fb) : 0U;
}

uint32_t mt_pg_height(const MtPlayground *pg) {
  return pg && pg->fb ? mt_soft2d_height(pg->fb) : 0U;
}

int32_t mt_pg_status(const MtPlayground *pg) {
  return pg ? (int32_t)pg->vm.status : (int32_t)MT_VM2_STATUS_FAULTED;
}

int32_t mt_pg_fault(const MtPlayground *pg) {
  return pg ? (int32_t)pg->vm.fault : (int32_t)MT_VM2_FAULT_NONE;
}

int64_t mt_pg_result(const MtPlayground *pg) { return pg ? pg->vm.result : 0; }

uint64_t mt_pg_total_steps(const MtPlayground *pg) {
  return pg ? (uint64_t)pg->vm.total_steps : 0ULL;
}

uint64_t mt_pg_frame_count(const MtPlayground *pg) {
  return pg ? pg->frame_count : 0ULL;
}

uint32_t mt_pg_draw_calls(const MtPlayground *pg) {
  return pg ? pg->draw_calls : 0U;
}

uint32_t mt_pg_error_line(const MtPlayground *pg) {
  return pg ? pg->err.line : 0U;
}

uint32_t mt_pg_error_col(const MtPlayground *pg) {
  return pg ? pg->err.column : 0U;
}

const char *mt_pg_error_msg(const MtPlayground *pg) {
  return pg ? pg->err.message : "";
}

const char *mt_pg_log_text(const MtPlayground *pg) { return pg ? pg->log : ""; }

uint32_t mt_pg_log_len(const MtPlayground *pg) {
  return pg ? (uint32_t)pg->log_len : 0U;
}

uint32_t mt_pg_var_count(const MtPlayground *pg) {
  return pg ? (uint32_t)pg->var_count : 0U;
}

const char *mt_pg_var_name(const MtPlayground *pg, uint32_t index) {
  if (!pg || index >= pg->var_count)
    return "";
  return pg->vars[index].name;
}

int64_t mt_pg_var_value(const MtPlayground *pg, uint32_t index) {
  if (!pg || index >= pg->var_count)
    return 0;
  return pg->vars[index].value;
}

int32_t mt_pg_var_type(const MtPlayground *pg, uint32_t index) {
  if (!pg || index >= pg->var_count)
    return 0;
  return (int32_t)pg->vars[index].type;
}
