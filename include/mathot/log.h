#ifndef MATHOT_LOG_H
#define MATHOT_LOG_H

/** @file log.h
 * @brief Operation results and synchronous log reporting.
 */

/** @brief Result of an operation. Success is zero. */
typedef enum {
  MT_SUCCESS = 0,
  MT_ERROR_INVALID_ARGUMENT,
  MT_ERROR_OUT_OF_MEMORY,
  MT_ERROR_IO,
  MT_ERROR_INTERNAL,
  MT_ERROR_UNSUPPORTED
} MtResult;

/** @brief Severity in increasing order. FATAL does not stop the program by
 * itself. */
typedef enum {
  MT_LOG_TRACE,
  MT_LOG_DEBUG,
  MT_LOG_INFO,
  MT_LOG_WARN,
  MT_LOG_ERROR,
  MT_LOG_FATAL
} MtLogLevel;

/** @brief Strings are borrowed only for the duration of the sink call. */
typedef struct {
  MtLogLevel level;      /**< Severity level. */
  MtResult result;       /**< Operation result. */
  const char *module;    /**< Source module. */
  const char *operation; /**< Operation name. */
  const char *message;   /**< Diagnostic message. */
  const char *file;      /**< Source file. */
  int line;              /**< Source line. */
} MtLogEvent;

/** @brief Consumes the event on the calling thread. */
typedef void (*MtLogSink)(const MtLogEvent *event, void *user);

/** @brief The caller owns the lifetime of the sink and its user data. */
typedef struct {
  MtLogLevel minimum; /**< Minimum severity that is reported. */
  MtLogSink sink;     /**< Synchronous sink. */
  void *user;         /**< Borrowed context passed to the sink. */
} MtLogger;

/**
 * @brief Returns the read-only, static name of a result code.
 * @return The enumerator name, for example "MT_ERROR_IO". Values outside
 * #MtResult return the text "MT_ERROR_UNKNOWN". That text is not an
 * enumerator; no MtResult value has that name.
 */
const char *mt_result_name(MtResult result);

/** @brief Returns the default stderr sink with a threshold that matches the
 * build profile. */
MtLogger mt_logger_default(void);

/**
 * @brief Forwards an event above the threshold to the sink and returns its
 * result unchanged.
 * @param logger The default logger is used when NULL.
 * @param event Event whose strings stay valid for the duration of the call.
 * @return The event's result. A NULL sink only silences the output.
 */
MtResult mt_log_emit(const MtLogger *logger, MtLogEvent event);

/** @brief Reports a failure result at its source. Success passes silently. */
MtResult mt_report_failure(const MtLogger *logger, MtResult result,
                           const char *module, const char *operation,
                           const char *message, const char *file, int line);

/** @brief Logs plain text with its source location. A NULL logger selects the
 * default. */
#define MT_LOG(logger, level, module, operation, message)                      \
  mt_log_emit((logger),                                                        \
              (MtLogEvent){(level), MT_SUCCESS, (module), (operation),         \
                           (message), __FILE__, __LINE__})

/** @brief Logs a failure once at the line where it happened and returns its
 * code. */
#define MT_FAIL(logger, result, module, operation, message)                    \
  mt_report_failure((logger), (result), (module), (operation), (message),      \
                    __FILE__, __LINE__)

#endif
