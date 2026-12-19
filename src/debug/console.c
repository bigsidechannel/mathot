#include <mathot/debug.h>
#include <stdlib.h>
#include <string.h>
#ifdef TRACY_ENABLE
#include <tracy/TracyC.h>
#endif

enum { LINES = 16, CAPACITY = 192 };
struct MtConsole {
  MtConsoleActions actions;
  MtMetrics metrics;
  uint64_t start_ns;
  bool frame_open, fps, log, running;
  unsigned cursor, count;
  char history[LINES][CAPACITY];
#ifdef TRACY_ENABLE
  TracyCZoneCtx zone;
#endif
};

MtResult mt_console_create(MtConsoleActions actions, MtConsole **out) {
  if (!actions.scene || !actions.reload || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "debug", "create",
                   "Missing command handler or output");
  MtConsole *console = calloc(1, sizeof(*console));
  if (!console)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "debug", "create",
                   "Cannot allocate console");
  console->actions = actions;
  *out = console;
  return MT_SUCCESS;
}

void mt_console_destroy(MtConsole *console) {
  if (!console || console->running)
    return;
  mt_console_cancel_frame(console);
  free(console);
}

typedef enum { STATUS, INFO, ERROR_LINE, SCENE, FAILED_SCENE } LineKind;

static void record(MtConsole *console, LineKind kind, const char *message) {
  static const char *prefixes[] = {"", "LOG  ", "ERROR  ", "SCENE  ",
                                   "SCENE UNCHANGED - CANNOT OPEN  "};
  const char *prefix = prefixes[kind];
  char line[CAPACITY];
  size_t n = 0;
  for (; *prefix && n < CAPACITY - 1; ++prefix)
    line[n++] = *prefix;
  while (*message && n < CAPACITY - 1) {
    char c = *message++;
    if ((unsigned char)c < 32)
      c = ' ';
    line[n++] = c;
  }
  // Yarım kalan UTF-8 karakterini satırın sonundan çıkar.
  if (((unsigned char)*message & 0xc0u) == 0x80u) {
    while (n && ((unsigned char)line[n - 1] & 0xc0u) == 0x80u)
      --n;
    if (n)
      --n;
  }
  line[n] = 0;
  for (size_t i = 0; i <= n; ++i)
    console->history[console->cursor][i] = line[i];
  console->cursor = (console->cursor + 1u) % LINES;
  if (console->count < LINES)
    ++console->count;
}

static void receive(const MtLogEvent *event, void *user) {
  record(user, event->level >= MT_LOG_ERROR ? ERROR_LINE : INFO,
         event->message);
}

MtLogger mt_console_logger(MtConsole *console) {
  return (MtLogger){MT_LOG_TRACE, console ? receive : NULL, console};
}

const char *mt_console_line(const MtConsole *console, unsigned index) {
  if (!console || index >= console->count)
    return NULL;
  return console->history[(console->cursor + LINES - 1u - index) % LINES];
}

static bool valid_name(const char *name) {
  if (!*name)
    return false;
  for (unsigned i = 0; name[i]; ++i) {
    char c = name[i];
    if (i >= 63 || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                     (c >= '0' && c <= '9') || c == '_' || c == '-'))
      return false;
  }
  return true;
}

MtResult mt_console_command(MtConsole *console, const char *command) {
  if (!console || !command || console->running)
    return MT_ERROR_INVALID_ARGUMENT;
  MtResult result = MT_SUCCESS;
  console->running = true;
  if (strcmp(command, "fps") == 0) {
    console->fps = !console->fps;
    record(console, STATUS, console->fps ? "FPS ON" : "FPS OFF");
  } else if (strcmp(command, "log") == 0) {
    console->log = !console->log;
    record(console, STATUS, console->log ? "LOG ON" : "LOG OFF");
  } else if (strcmp(command, "reload") == 0) {
    result = console->actions.reload(console->actions.user);
    record(console, STATUS,
           result == MT_SUCCESS ? "RELOAD OK"
                                : "RELOAD FAILED - PREVIOUS IMAGE KEPT");
  } else if (strncmp(command, "scene ", 6) == 0 && valid_name(command + 6)) {
    const char *name = command + 6;
    result = console->actions.scene(console->actions.user, name);
    record(console, result == MT_SUCCESS ? SCENE : FAILED_SCENE, name);
  } else {
    record(console, STATUS, "UNKNOWN COMMAND  FPS / LOG / SCENE NAME / RELOAD");
    result = MT_ERROR_INVALID_ARGUMENT;
  }
  console->running = false;
  return result;
}

bool mt_console_fps_visible(const MtConsole *console) {
  return console && console->fps;
}

bool mt_console_log_visible(const MtConsole *console) {
  return console && console->log;
}

MtResult mt_console_begin_frame(MtConsole *console, uint64_t time_ns) {
  if (!console || console->frame_open)
    return MT_ERROR_INVALID_ARGUMENT;
  console->start_ns = time_ns;
  console->frame_open = true;
#ifdef TRACY_ENABLE
  TracyCZoneN(zone, "mathot CPU frame", 1);
  console->zone = zone;
#endif
  return MT_SUCCESS;
}

void mt_console_cancel_frame(MtConsole *console) {
  if (!console || !console->frame_open)
    return;
#ifdef TRACY_ENABLE
  TracyCZoneEnd(console->zone);
#endif
  console->frame_open = false;
}

MtResult mt_console_end_frame(MtConsole *console, MtFrameEnd end) {
  if (!console || !console->frame_open || end.time_ns <= console->start_ns)
    return MT_ERROR_INVALID_ARGUMENT;
  double ms = (double)(end.time_ns - console->start_ns) * 1e-6;
  console->metrics =
      (MtMetrics){console->metrics.frames + 1, ms, 1000.0 / ms, end.draw_calls};
  console->frame_open = false;
#ifdef TRACY_ENABLE
  TracyCZoneEnd(console->zone);
  TracyCPlot("mathot FPS", console->metrics.fps);
  TracyCPlot("mathot frame ms", ms);
  TracyCPlotI("mathot draw calls", end.draw_calls);
  TracyCFrameMark;
#endif
  return MT_SUCCESS;
}

MtMetrics mt_console_metrics(const MtConsole *console) {
  return console ? console->metrics : (MtMetrics){0};
}
