#include <mathot/log.h>
#include <stdio.h>

const char *mt_result_name(MtResult result) {
  switch (result) {
  case MT_SUCCESS:
    return "MT_SUCCESS";
  case MT_ERROR_INVALID_ARGUMENT:
    return "MT_ERROR_INVALID_ARGUMENT";
  case MT_ERROR_OUT_OF_MEMORY:
    return "MT_ERROR_OUT_OF_MEMORY";
  case MT_ERROR_IO:
    return "MT_ERROR_IO";
  case MT_ERROR_INTERNAL:
    return "MT_ERROR_INTERNAL";
  case MT_ERROR_UNSUPPORTED:
    return "MT_ERROR_UNSUPPORTED";
  default:
    return "MT_ERROR_UNKNOWN";
  }
}

static const char *level_name(MtLogLevel level) {
  static const char *const names[] = {"TRACE", "DEBUG", "INFO",
                                      "WARN",  "ERROR", "FATAL"};
  return (unsigned)level <= MT_LOG_FATAL ? names[level] : "UNKNOWN";
}

static void stderr_sink(const MtLogEvent *event, void *user) {
  (void)user;
  const char *name = event->file;
  for (const char *p = name; *p; ++p)
    if (*p == '/' || *p == '\\')
      name = p + 1;
  // Biçim sabit. Çıktı doğrudan stderr akışına gider.
  // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
  fprintf(stderr, "[%s] [%s] %s (%s:%d) %s%s%s\n", level_name(event->level),
          event->module, event->operation, name, event->line,
          event->result == MT_SUCCESS ? "" : mt_result_name(event->result),
          event->result == MT_SUCCESS ? "" : ": ", event->message);
}

MtLogger mt_logger_default(void) {
#ifdef NDEBUG
  return (MtLogger){MT_LOG_WARN, stderr_sink, NULL};
#else
  return (MtLogger){MT_LOG_TRACE, stderr_sink, NULL};
#endif
}

MtResult mt_log_emit(const MtLogger *logger, MtLogEvent event) {
  const MtLogger active = logger ? *logger : mt_logger_default();
  if (active.sink && event.level >= active.minimum) {
    if (!event.module)
      event.module = "?";
    if (!event.operation)
      event.operation = "?";
    if (!event.file)
      event.file = "?";
    if (!event.message)
      event.message = "";
    active.sink(&event, active.user);
  }
  return event.result;
}

MtResult mt_report_failure(const MtLogger *logger, MtResult result,
                           const char *module, const char *operation,
                           const char *message, const char *file, int line) {
  if (result == MT_SUCCESS)
    return MT_SUCCESS;
  return mt_log_emit(logger, (MtLogEvent){MT_LOG_ERROR, result, module,
                                          operation, message, file, line});
}
