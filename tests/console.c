#include <mathot/mathot.h>
#include "check.h"
#include <string.h>

#ifdef MATHOT_HAS_DEBUG
typedef struct {
  MtConsole *console;
  unsigned switches, reloads;
} Commands;

static MtResult select_scene(void *user, const char *name) {
  Commands *state = user;
  CHECK(mt_console_command(state->console, "reload") ==
        MT_ERROR_INVALID_ARGUMENT);
  if (strcmp(name, "night") != 0)
    return MT_ERROR_INVALID_ARGUMENT;
  ++state->switches;
  return MT_SUCCESS;
}

static MtResult reload(void *user) {
  Commands *state = user;
  return ++state->reloads == 1 ? MT_SUCCESS : MT_ERROR_IO;
}
#endif

int main(void) {
#ifdef MATHOT_HAS_DEBUG
  Commands state = {0};
  MtConsoleActions actions = {&state, select_scene, reload};
  CHECK(mt_console_create((MtConsoleActions){0}, &state.console) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(!state.console);
  CHECK(mt_console_create(actions, &state.console) == MT_SUCCESS);
  MtConsole *c = state.console;
  CHECK(!mt_console_line(c, 0) && !mt_console_log_visible(c));
  CHECK(!mt_console_fps_visible(c));
  CHECK(mt_console_command(c, "fps") == MT_SUCCESS &&
        mt_console_fps_visible(c));
  CHECK(mt_console_command(c, "fps") == MT_SUCCESS &&
        !mt_console_fps_visible(c));
  CHECK(mt_console_command(c, "log") == MT_SUCCESS &&
        mt_console_log_visible(c));
  CHECK(mt_console_command(c, "scene night") == MT_SUCCESS);
  CHECK(mt_console_command(c, "scene missing") == MT_ERROR_INVALID_ARGUMENT);
  CHECK(strstr(mt_console_line(c, 0), "UNCHANGED") &&
        strstr(mt_console_line(c, 0), "missing"));
  CHECK(state.switches == 1 && !state.reloads);
  const char *rejected[] = {
      "",           "other",     "scene ", "scene dusk day",
      "reload all", "scene x/y", "log 1"};
  for (size_t i = 0; i < sizeof(rejected) / sizeof(*rejected); ++i)
    CHECK(mt_console_command(c, rejected[i]) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(state.switches == 1 && !state.reloads);
  CHECK(mt_console_command(c, "reload") == MT_SUCCESS);
  CHECK(mt_console_command(c, "reload") == MT_ERROR_IO);
  CHECK(state.reloads == 2 && strstr(mt_console_line(c, 0), "FAILED"));

  MtLogger logger = mt_console_logger(c);
  for (unsigned i = 0; i < 16; ++i)
    MT_LOG(&logger, MT_LOG_INFO, "test", "push", "entry");
  char message[] = "temporary";
  MT_LOG(&logger, MT_LOG_ERROR, "test", "push", message);
  message[0] = 'z';
  CHECK(strcmp(mt_console_line(c, 0), "ERROR  temporary") == 0);
  CHECK(strcmp(mt_console_line(c, 15), "LOG  entry") == 0 &&
        !mt_console_line(c, 16));
  MT_LOG(&logger, MT_LOG_INFO, "test", "push", "a\nb\t\xc3\xa7");
  CHECK(strcmp(mt_console_line(c, 0), "LOG  a b \xc3\xa7") == 0);
  char large[240];
  for (size_t i = 0; i < sizeof(large) - 1; ++i)
    large[i] = 'x';
  large[185] = '\xc3';
  large[186] = '\xa7';
  large[239] = 0;
  MT_LOG(&logger, MT_LOG_INFO, "test", "push", large);
  CHECK(strlen(mt_console_line(c, 0)) == 190);
  CHECK(mt_console_end_frame(c, (MtFrameEnd){10, 0}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_console_begin_frame(c, 500) == MT_SUCCESS);
  CHECK(mt_console_begin_frame(c, 600) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_console_end_frame(c, (MtFrameEnd){500, 8}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(!mt_console_metrics(c).frames);
  CHECK(mt_console_end_frame(c, (MtFrameEnd){20000500, 4}) == MT_SUCCESS);
  MtMetrics m = mt_console_metrics(c);
  CHECK(m.frames == 1 && m.milliseconds == 20 && m.fps == 50 &&
        m.draw_calls == 4);
  CHECK(mt_console_begin_frame(c, 20000600) == MT_SUCCESS);
  mt_console_cancel_frame(c);
  CHECK(mt_console_metrics(c).frames == 1);
  mt_console_destroy(c);
#endif
  return 0;
}
