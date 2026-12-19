#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>

static void report_failure(int line, const char *condition) {
  // Biçim sabit. Çıktı doğrudan stderr akışına gider.
  // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
  fprintf(stderr, "line %d: %s\n", line, condition);
}

#define CHECK(condition)                                                       \
  do {                                                                         \
    if (!(condition)) {                                                        \
      report_failure(__LINE__, #condition);                                    \
      return 1;                                                                \
    }                                                                          \
  } while (0)

typedef struct {
  int count;
  int line;
  int valid;
  MtLogLevel last;
} Capture;

static void collect(const MtLogEvent *event, void *user) {
  Capture *c = user;
  ++c->count;
  c->last = event->level;
  c->valid = event->result == MT_ERROR_IO && event->level == MT_LOG_ERROR &&
             strcmp(event->module, "assets") == 0 &&
             strcmp(event->operation, "load") == 0 &&
             strcmp(event->message, "missing %s") == 0 &&
             strcmp(event->file, __FILE__) == 0 && event->line == c->line;
}

static MtResult load(const MtLogger *logger, int available) {
  if (available)
    return MT_SUCCESS;
  Capture *c = logger->user;
  c->line = __LINE__ + 1;
  return MT_FAIL(logger, MT_ERROR_IO, "assets", "load", "missing %s");
}

static MtResult start(const MtLogger *logger, int available) {
  return load(logger, available);
}

int main(void) {
  MtLogger logger = mt_logger_default();
#ifdef NDEBUG
  CHECK(logger.minimum == MT_LOG_WARN);
#else
  CHECK(logger.minimum == MT_LOG_TRACE);
#endif
  Capture c = {0};
  logger = (MtLogger){MT_LOG_TRACE, collect, &c};
  CHECK(start(&logger, 1) == MT_SUCCESS);
  CHECK(MT_FAIL(&logger, MT_SUCCESS, "a", "b", "ok") == MT_SUCCESS);
  CHECK(c.count == 0);
  CHECK(start(&logger, 0) == MT_ERROR_IO);
  CHECK(c.count == 1 && c.valid);
  CHECK(start(&logger, 0) == MT_ERROR_IO);
  CHECK(c.count == 2 && c.valid);
  for (int i = MT_LOG_TRACE; i <= MT_LOG_FATAL; ++i) {
    MT_LOG(&logger, (MtLogLevel)i, "a", "b", "text");
    CHECK(c.last == (MtLogLevel)i);
  }
  CHECK(c.count == 8);
  logger.minimum = MT_LOG_FATAL;
  CHECK(start(&logger, 0) == MT_ERROR_IO && c.count == 8);
  MT_LOG(&logger, MT_LOG_FATAL, "a", "b", "stop");
  CHECK(c.count == 9);
  logger.sink = NULL;
  MT_LOG(&logger, MT_LOG_FATAL, "a", "b", "muted");
  CHECK(c.count == 9);
  CHECK(strcmp(mt_result_name(MT_ERROR_IO), "MT_ERROR_IO") == 0);
  CHECK(strcmp(mt_result_name((MtResult)999), "MT_ERROR_UNKNOWN") == 0);
  return 0;
}
