#ifndef MATHOT_DEBUG_H
#define MATHOT_DEBUG_H
#include <mathot/log.h>
#include <stdbool.h>
#include <stdint.h>

/** @file debug.h
 * @brief Developer console for Debug and RelWithDebInfo builds.
 */
#ifdef MATHOT_HAS_DEBUG
/** @brief Console used only on the creating thread. */
typedef struct MtConsole MtConsole;

/** @brief Operations registered by the application. Functions do not close
 * the console or run nested commands. Returns MT_SUCCESS or an error code.
 */
typedef struct {
  void *user; /**< Long-lived application data from the console. */
  /** @brief Selects the scene on success. The name is valid only for the
   * call. */
  MtResult (*scene)(void *user, const char *name);
  /** @brief Reloads active assets. On error keeps the running content. */
  MtResult (*reload)(void *user);
} MtConsoleActions;

/** @brief End of a single application frame. */
typedef struct {
  uint64_t time_ns;    /**< Nanoseconds from the same clock as the start. */
  unsigned draw_calls; /**< Number of draw calls performed in the frame. */
} MtFrameEnd;

/** @brief Wall-clock measurements of the last completed application frame. */
typedef struct {
  uint64_t frames;     /**< Number of completed measurements. */
  double milliseconds; /**< Between start and end, including waits. */
  double fps;          /**< Instantaneous frame rate, 1000 / milliseconds. */
  unsigned draw_calls; /**< Draw calls reported in that frame. */
} MtMetrics;

/** @brief Copies the operations. Both callbacks are required.
 * On success out takes the console. Release with mt_console_destroy.
 * Invalid input or allocation failure preserves the output.
 */
MtResult mt_console_create(MtConsoleActions actions, MtConsole **out);
/** @brief Cancels an open measurement and releases the console. NULL is a
 * no-op. */
void mt_console_destroy(MtConsole *console);
/** @brief Runs a single command. The command is valid for the call,
 * NUL-terminated ASCII. Toggles the fps and log views. scene NAME and reload
 * invoke the registered operations. NAME contains 1–63 letters, digits,
 * underscores, or hyphens. Success returns MT_SUCCESS, an unknown command or
 * missing data returns MT_ERROR_INVALID_ARGUMENT, an application error
 * returns its own code. Errors are written to the history.
 */
MtResult mt_console_command(MtConsole *console, const char *command);
/** @brief Whether the FPS view is open. False for NULL. */
bool mt_console_fps_visible(const MtConsole *console);
/** @brief Whether the log view is open. False for NULL. */
bool mt_console_log_visible(const MtConsole *console);
/** @brief Returns a log sink valid for the console's lifetime.
 * A silent sink for NULL. Copies the record text.
 */
MtLogger mt_console_logger(MtConsole *console);
/** @brief Borrows one of the last 16 lines, with the newest at index 0.
 * Valid until the next record or closing. Returns NULL if missing.
 */
const char *mt_console_line(const MtConsole *console, unsigned index);

/** @brief Records the start in nanoseconds from an increasing time source.
 * Returns MT_ERROR_INVALID_ARGUMENT for an open measurement or NULL state,
 * otherwise MT_SUCCESS. An error preserves the previous state.
 */
MtResult mt_console_begin_frame(MtConsole *console, uint64_t time_ns);
/** @brief Ends the measurement. Takes an end time (ns) greater than the start
 * from the same source and the frame's draw call count. Returns MT_SUCCESS on
 * success, MT_ERROR_INVALID_ARGUMENT on invalid state. An error preserves the
 * open measurement and the last completed values.
 */
MtResult mt_console_end_frame(MtConsole *console, MtFrameEnd end);
/** @brief Discards the open measurement without changing counters. NULL is a
 * no-op. */
void mt_console_cancel_frame(MtConsole *console);
/** @brief Copy of the last measurement. Zero before the first end and for
 * NULL. */
MtMetrics mt_console_metrics(const MtConsole *console);
#endif
#endif
