#include "check.h"
#include "playground.h"

#include <string.h>

static const MtPlaygroundInput kInputRight = {
    .move_x = 1,
    .move_y = 0,
    .action = false,
};

static const MtPlaygroundInput kInputLeft = {
    .move_x = -1,
    .move_y = 1,
    .action = true,
};

static uint64_t hash_pixels(const uint8_t *px, size_t n) {
  uint64_t h = 14695981039346656037ULL;
  for (size_t i = 0U; i < n; ++i) {
    h ^= (uint64_t)px[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static bool has_bright_pixel(const MtPlayground *pg) {
  const uint8_t *px = mt_pg_pixels(pg);
  const size_t n = (size_t)mt_pg_width(pg) * (size_t)mt_pg_height(pg) * 4U;
  for (size_t i = 0U; i < n; i += 4U) {
    if (px[i] > 80U || px[i + 1U] > 80U || px[i + 2U] > 80U)
      return true;
  }
  return false;
}

static int find_var(const MtPlayground *pg, const char *name) {
  const uint32_t count = mt_pg_var_count(pg);
  for (uint32_t i = 0U; i < count; ++i) {
    if (strcmp(mt_pg_var_name(pg, i), name) == 0)
      return (int)i;
  }
  return -1;
}

static void copy_text(char *dst, size_t cap, const char *src) {
  if (!dst || cap == 0U)
    return;
  size_t i = 0U;
  if (src) {
    while (src[i] != '\0' && i + 1U < cap) {
      dst[i] = src[i];
      ++i;
    }
  }
  dst[i] = '\0';
}

static void check_null_and_lifecycle(void) {
  mt_pg_destroy(NULL);
  CHECK(!mt_pg_compile(NULL, "return 1;"));
  CHECK(!mt_pg_reset(NULL));
  CHECK(!mt_pg_step(NULL, 1U));
  CHECK(!mt_pg_signal(NULL, "pulse", 1));
  CHECK(!mt_pg_snapshot_save(NULL));
  CHECK(!mt_pg_snapshot_load(NULL));
  CHECK(!mt_pg_has_snapshot(NULL));
  CHECK(mt_pg_pixels(NULL) == NULL);
  CHECK(mt_pg_width(NULL) == 0U && mt_pg_height(NULL) == 0U);
  CHECK(mt_pg_status(NULL) == (int32_t)MT_VM2_STATUS_FAULTED);

  MtPlayground *pg = mt_pg_create();
  CHECK(pg != NULL);
  CHECK(mt_pg_width(pg) == MT_PG_WIDTH && mt_pg_height(pg) == MT_PG_HEIGHT);
  CHECK(!mt_pg_reset(pg));
  CHECK(!mt_pg_step(pg, 1U));
  CHECK(!mt_pg_snapshot_save(pg));
  CHECK(!mt_pg_snapshot_load(pg));
  mt_pg_destroy(pg);
}

static void check_hosts_and_rendering(void) {
  MtPlayground *pg = mt_pg_create();
  CHECK(pg != NULL);
  const MtPlaygroundInput input = {.move_x = 3, .move_y = -5, .action = true};
  mt_pg_set_input(pg, input);
  const char *src = "let w: int = canvas_w();\n"
                    "let h: int = canvas_h();\n"
                    "let ix: int = key_x();\n"
                    "let iy: int = key_y();\n"
                    "let act: int = key_action();\n"
                    "clear(16, 20, 28);\n"
                    "rect(20, 20, 80, 40, 80, 200, 180);\n"
                    "glow(180, 120, 40, 90, 220, 210);\n"
                    "circle(180, 120, 16, 240, 250, 255);\n"
                    "line(0, 0, w, h, 255, 180, 70);\n"
                    "log_int(frame() + ix + iy + act);\n"
                    "return w + h;\n";
  CHECK(mt_pg_compile(pg, src));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_FINISHED);
  CHECK(mt_pg_result(pg) == (int64_t)(MT_PG_WIDTH + MT_PG_HEIGHT));
  CHECK(has_bright_pixel(pg));
  CHECK(mt_pg_draw_calls(pg) == 5U);
  CHECK(strstr(mt_pg_log_text(pg), "1\n") != NULL);
  const int ix = find_var(pg, "ix");
  const int iy = find_var(pg, "iy");
  const int act = find_var(pg, "act");
  CHECK(ix >= 0 && mt_pg_var_value(pg, (uint32_t)ix) == 1);
  CHECK(iy >= 0 && mt_pg_var_value(pg, (uint32_t)iy) == -1);
  CHECK(act >= 0 && mt_pg_var_value(pg, (uint32_t)act) == 1);
  mt_pg_destroy(pg);
}

static void check_coroutine_input_and_rollback(void) {
  MtPlayground *pg = mt_pg_create();
  CHECK(pg != NULL);
  const char *src = "let x: int = 40;\n"
                    "let score: int = 0;\n"
                    "fn pulse_wait() -> int {\n"
                    "  wait_frames(3);\n"
                    "  wait_seconds(0.1);\n"
                    "  let bonus: int = await_event(\"pulse\");\n"
                    "  return bonus;\n"
                    "}\n"
                    "let got: int = pulse_wait();\n"
                    "score = score + got;\n"
                    "while (true) {\n"
                    "  x = x + key_x() * 4;\n"
                    "  if (x < 20) { x = 20; }\n"
                    "  if (x > 340) { x = 340; }\n"
                    "  clear(14, 18, 26);\n"
                    "  circle(x, 120, 14, 133, 218, 207);\n"
                    "  wait_frames(1);\n"
                    "}\n";
  CHECK(mt_pg_compile(pg, src));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_WAIT_FRAMES);
  CHECK(mt_pg_step(pg, 3U));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_WAIT_TIME);
  CHECK(mt_pg_step(pg, 8U));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_WAIT_EVENT);
  CHECK(!mt_pg_signal(pg, "ignored", 99));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_WAIT_EVENT);
  CHECK(mt_pg_signal(pg, "pulse", 15));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_WAIT_FRAMES);
  const int si = find_var(pg, "score");
  CHECK(si >= 0 && mt_pg_var_value(pg, (uint32_t)si) == 15);

  CHECK(mt_pg_snapshot_save(pg));
  CHECK(mt_pg_has_snapshot(pg));
  mt_pg_set_input(pg, kInputRight);
  CHECK(mt_pg_step(pg, 12U));
  const size_t fb_len = (size_t)mt_pg_width(pg) * (size_t)mt_pg_height(pg) * 4U;
  const uint64_t h1 = hash_pixels(mt_pg_pixels(pg), fb_len);
  const int xi = find_var(pg, "x");
  CHECK(xi >= 0);
  const int64_t x1 = mt_pg_var_value(pg, (uint32_t)xi);
  CHECK(x1 > 40);

  CHECK(mt_pg_step(pg, 10U));
  CHECK(mt_pg_var_value(pg, (uint32_t)xi) > x1);

  CHECK(mt_pg_snapshot_load(pg));
  CHECK(mt_pg_step(pg, 12U));
  const uint64_t h2 = hash_pixels(mt_pg_pixels(pg), fb_len);
  CHECK(h1 == h2);
  CHECK(mt_pg_var_value(pg, (uint32_t)xi) == x1);
  mt_pg_destroy(pg);
}

static void check_types_and_watch(void) {
  MtPlayground *pg = mt_pg_create();
  CHECK(pg != NULL);
  const char *src = "enum Mood { CALM, WARM = 5, HOT }\n"
                    "struct Point { x: int; y: int }\n"
                    "let mood: int = Mood.HOT;\n"
                    "let p: Point = Point { x: 7, y: -3 };\n"
                    "let slots = array<int, 4>(2);\n"
                    "let speed: fixed = 1.5;\n"
                    "let n: int = len(slots);\n"
                    "let scaled: fixed = speed * 2.0;\n"
                    "log_int(mood + p.x + p.y + n);\n"
                    "return n;\n";
  CHECK(mt_pg_compile(pg, src));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_FINISHED);
  CHECK(mt_pg_result(pg) == 4);

  const int mood = find_var(pg, "mood");
  const int pi = find_var(pg, "p");
  const int slots = find_var(pg, "slots");
  const int speed = find_var(pg, "speed");
  const int n = find_var(pg, "n");
  const int scaled = find_var(pg, "scaled");
  CHECK(mood >= 0 && pi >= 0 && slots >= 0 && speed >= 0 && n >= 0 &&
        scaled >= 0);
  CHECK(mt_pg_var_type(pg, (uint32_t)mood) == (int32_t)MT_VM2_TYPE_INT);
  CHECK(mt_pg_var_value(pg, (uint32_t)mood) == 6);
  CHECK(mt_pg_var_type(pg, (uint32_t)pi) == (int32_t)MT_VM2_TYPE_STRUCT);
  CHECK(mt_pg_var_type(pg, (uint32_t)slots) == (int32_t)MT_VM2_TYPE_ARRAY);
  CHECK(mt_pg_var_type(pg, (uint32_t)speed) == (int32_t)MT_VM2_TYPE_FIXED);
  CHECK(mt_pg_var_value(pg, (uint32_t)speed) == 1500000);
  CHECK(mt_pg_var_type(pg, (uint32_t)n) == (int32_t)MT_VM2_TYPE_INT);
  CHECK(mt_pg_var_value(pg, (uint32_t)n) == 4);
  CHECK(mt_pg_var_type(pg, (uint32_t)scaled) == (int32_t)MT_VM2_TYPE_FIXED);
  CHECK(mt_pg_var_value(pg, (uint32_t)scaled) == 3000000);
  CHECK(strcmp(mt_pg_log_text(pg), "14\n") == 0);

  const uint32_t count = mt_pg_var_count(pg);
  CHECK(count > 0U);
  CHECK(strcmp(mt_pg_var_name(pg, count), "") == 0);
  CHECK(mt_pg_var_value(pg, count) == 0);
  CHECK(mt_pg_var_type(pg, count) == 0);
  CHECK(strcmp(mt_pg_var_name(pg, 0xFFFFFFFFU), "") == 0);
  CHECK(mt_pg_var_value(pg, 0xFFFFFFFFU) == 0);
  CHECK(mt_pg_var_type(pg, 0xFFFFFFFFU) == 0);
  mt_pg_destroy(pg);
}

static void check_log_wrap(void) {
  MtPlayground *pg = mt_pg_create();
  CHECK(pg != NULL);
  const char *src = "let i: int = 0;\n"
                    "while (i < 800) {\n"
                    "  log_int(i);\n"
                    "  i = i + 1;\n"
                    "  wait_frames(1);\n"
                    "}\n"
                    "return i;\n";
  CHECK(mt_pg_compile(pg, src));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_WAIT_FRAMES);
  for (uint32_t f = 0U;
       f < 20U && mt_pg_status(pg) != (int32_t)MT_VM2_STATUS_FINISHED; ++f)
    CHECK(mt_pg_step(pg, 60U));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_FINISHED);
  CHECK(mt_pg_result(pg) == 800);

  const uint32_t len = mt_pg_log_len(pg);
  const char *text = mt_pg_log_text(pg);
  CHECK(len < MT_PG_LOG_CAP);
  CHECK(len == MT_PG_LOG_CAP - 1U);
  CHECK(text[len] == '\0');
  CHECK(strlen(text) == (size_t)len);
  CHECK(len >= 4U && strcmp(text + (len - 4U), "799\n") == 0);
  mt_pg_destroy(pg);
}

static void check_rollback_parity(void) {
  MtPlayground *pg = mt_pg_create();
  CHECK(pg != NULL);
  const char *src = "let x: int = 40;\n"
                    "log_int(7);\n"
                    "while (true) {\n"
                    "  x = x + key_x() * 4;\n"
                    "  if (x < 20) { x = 20; }\n"
                    "  if (x > 340) { x = 340; }\n"
                    "  clear(14, 18, 26);\n"
                    "  circle(x, 120, 14, 133, 218, 207);\n"
                    "  log_int(x);\n"
                    "  wait_frames(1);\n"
                    "}\n";
  CHECK(mt_pg_compile(pg, src));
  const size_t fb_len = (size_t)mt_pg_width(pg) * (size_t)mt_pg_height(pg) * 4U;
  const int xi = find_var(pg, "x");
  CHECK(xi >= 0);

  mt_pg_set_input(pg, kInputRight);
  CHECK(mt_pg_step(pg, 5U));
  CHECK(mt_pg_snapshot_save(pg));
  const uint64_t hash5 = hash_pixels(mt_pg_pixels(pg), fb_len);
  const uint64_t frames5 = mt_pg_frame_count(pg);
  const int64_t x5 = mt_pg_var_value(pg, (uint32_t)xi);
  char log5[MT_PG_LOG_CAP];
  copy_text(log5, sizeof log5, mt_pg_log_text(pg));
  CHECK(log5[0] != '\0');

  CHECK(mt_pg_step(pg, 5U));
  const uint64_t hash10 = hash_pixels(mt_pg_pixels(pg), fb_len);
  const uint64_t frames10 = mt_pg_frame_count(pg);
  const int64_t x10 = mt_pg_var_value(pg, (uint32_t)xi);
  char log10[MT_PG_LOG_CAP];
  copy_text(log10, sizeof log10, mt_pg_log_text(pg));
  CHECK(x10 > x5);
  CHECK(strcmp(log10, log5) != 0);

  mt_pg_set_input(pg, kInputLeft);
  CHECK(mt_pg_step(pg, 3U));
  CHECK(mt_pg_var_value(pg, (uint32_t)xi) != x10);
  CHECK(hash_pixels(mt_pg_pixels(pg), fb_len) != hash10);

  CHECK(mt_pg_snapshot_load(pg));
  CHECK(mt_pg_frame_count(pg) == frames5);
  CHECK(mt_pg_var_value(pg, (uint32_t)xi) == x5);
  CHECK(strcmp(mt_pg_log_text(pg), log5) == 0);
  CHECK(hash_pixels(mt_pg_pixels(pg), fb_len) == hash5);

  mt_pg_set_input(pg, kInputRight);
  CHECK(mt_pg_step(pg, 5U));
  CHECK(mt_pg_frame_count(pg) == frames10);
  CHECK(mt_pg_var_value(pg, (uint32_t)xi) == x10);
  CHECK(strcmp(mt_pg_log_text(pg), log10) == 0);
  CHECK(hash_pixels(mt_pg_pixels(pg), fb_len) == hash10);
  mt_pg_destroy(pg);
}

static void check_safety_and_errors(void) {
  MtPlayground *pg = mt_pg_create();
  CHECK(pg != NULL);

  CHECK(!mt_pg_compile(pg, "let a: int = 1.5;"));
  CHECK(mt_pg_error_line(pg) == 1U && mt_pg_error_col(pg) >= 1U);
  CHECK(mt_pg_error_msg(pg)[0] != '\0');

  CHECK(!mt_pg_compile(pg, "while (true) { let k: int = 1; }"));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_FAULTED);
  CHECK(mt_pg_fault(pg) == (int32_t)MT_VM2_FAULT_STEP_BUDGET);

  CHECK(!mt_pg_compile(pg, "return 10 / 0;"));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_FAULTED);
  CHECK(mt_pg_fault(pg) == (int32_t)MT_VM2_FAULT_ARITHMETIC);

  /* Extreme draw budget and coordinates must clamp cleanly without crashing. */
  const char *spam = "let i: int = 0;\n"
                     "while (i < 150) {\n"
                     "  rect(-99999, 99999, 5000, 5000, -10, 999, 120);\n"
                     "  rect(-99999, 99999, 5000, 5000, -10, 999, 120);\n"
                     "  rect(-99999, 99999, 5000, 5000, -10, 999, 120);\n"
                     "  rect(-99999, 99999, 5000, 5000, -10, 999, 120);\n"
                     "  i = i + 1;\n"
                     "}\n"
                     "return i;\n";
  CHECK(mt_pg_compile(pg, spam));
  CHECK(mt_pg_status(pg) == (int32_t)MT_VM2_STATUS_FINISHED);
  CHECK(mt_pg_result(pg) == 150);
  CHECK(mt_pg_draw_calls(pg) == MT_PG_MAX_DRAWS_PER_FRAME);

  CHECK(!mt_pg_compile(pg, "let bad: int = 1.5;"));
  CHECK(mt_pg_error_msg(pg)[0] != '\0');
  CHECK(mt_pg_compile(pg, "return 5;"));
  CHECK(mt_pg_error_line(pg) == 0U);
  CHECK(mt_pg_error_col(pg) == 0U);
  CHECK(mt_pg_error_msg(pg)[0] == '\0');
  CHECK(mt_pg_result(pg) == 5);

  CHECK(!mt_pg_step(pg, 0U));
  CHECK(!mt_pg_signal(pg, "", 1));
  CHECK(!mt_pg_signal(pg, NULL, 1));

  mt_pg_destroy(pg);
}

int main(void) {
  check_null_and_lifecycle();
  check_hosts_and_rendering();
  check_coroutine_input_and_rollback();
  check_types_and_watch();
  check_log_wrap();
  check_rollback_parity();
  check_safety_and_errors();
  puts("PLAYGROUND_CORE_OK");
  return 0;
}
