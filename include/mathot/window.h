#ifndef MATHOT_WINDOW_H
#define MATHOT_WINDOW_H
#include <mathot/image.h>
#include <mathot/input.h>
#include <mathot/log.h>
#include <stdbool.h>
#include <stdint.h>

/** @file window.h
 * @brief Graphics window lifecycle and event polling. All calls run on the
 * main thread.
 */

/** @brief Fixed capacity limits for window event payloads. */
enum {
  MT_EVENT_TEXT_MAX = 64 /**< Maximum UTF-8 buffer size including NUL byte. */
};

/** @brief Application window holding an SDL video reference. */
typedef struct MtWindow MtWindow;

/** @brief Swapchain vertical synchronization mode. */
typedef enum {
  MT_VSYNC_DEFAULT = 0, /**< Default vertical sync (FIFO, always supported). */
  MT_VSYNC_ON = 1,      /**< Vertical sync enabled (FIFO). */
  MT_VSYNC_OFF = 2,     /**< Vertical sync disabled (IMMEDIATE). */
  MT_VSYNC_MAILBOX = 3, /**< Low-latency triple-buffered sync (MAILBOX). */
  MT_VSYNC_ADAPTIVE = 4 /**< Adaptive vertical sync (FIFO_RELAXED). */
} MtVsyncMode;

/**
 * @brief Window creation parameters.
 *
 * Zero-initializing all fields beyond @c title, @c width, and @c height
 * preserves legacy defaults (windowed, default VSync, standard DPI,
 * unconstrained minimum size, no custom icon).
 */
typedef struct {
  const char *title; /**< Borrowed UTF-8 window title for the call. */
  int width;         /**< Initial width in window units (must be > 0). */
  int height;        /**< Initial height in window units (must be > 0). */
  bool fullscreen;   /**< Start in desktop fullscreen mode when true. */
  MtVsyncMode vsync; /**< Swapchain vertical sync mode (0 = default FIFO). */
  bool high_dpi;     /**< Request high-pixel-density (HiDPI) surface. */
  int min_width;     /**< Minimum width in window units (0 = no limit). */
  int min_height;    /**< Minimum height in window units (0 = no limit). */
  MtImage icon;      /**< Optional RGBA8 window icon ({0} = none). */
} MtWindowConfig;

/** @brief Standard mouse button identifiers. */
typedef enum {
  MT_MOUSE_BUTTON_UNKNOWN = 0, /**< Unrecognized or unset mouse button. */
  MT_MOUSE_BUTTON_LEFT = 1,    /**< Primary (left) mouse button. */
  MT_MOUSE_BUTTON_MIDDLE = 2,  /**< Middle (wheel) mouse button. */
  MT_MOUSE_BUTTON_RIGHT = 3,   /**< Secondary (right) mouse button. */
  MT_MOUSE_BUTTON_X1 = 4,      /**< First extra side button. */
  MT_MOUSE_BUTTON_X2 = 5       /**< Second extra side button. */
} MtMouseButton;

/** @brief Standard gamepad analog axis identifiers. */
typedef enum {
  MT_GAMEPAD_AXIS_UNKNOWN = 0,      /**< Unrecognized or unset axis. */
  MT_GAMEPAD_AXIS_LEFT_X = 1,       /**< Left thumbstick horizontal axis. */
  MT_GAMEPAD_AXIS_LEFT_Y = 2,       /**< Left thumbstick vertical axis. */
  MT_GAMEPAD_AXIS_RIGHT_X = 3,      /**< Right thumbstick horizontal axis. */
  MT_GAMEPAD_AXIS_RIGHT_Y = 4,      /**< Right thumbstick vertical axis. */
  MT_GAMEPAD_AXIS_LEFT_TRIGGER = 5, /**< Left analog trigger axis. */
  MT_GAMEPAD_AXIS_RIGHT_TRIGGER = 6 /**< Right analog trigger axis. */
} MtGamepadAxis;

/**
 * @brief Events emitted by the application's single window and input devices.
 *
 * Existing enumerator values and order are frozen for ABI compatibility.
 */
typedef enum {
  MT_EVENT_CLOSE,
  MT_EVENT_RESIZE,
  MT_EVENT_MINIMIZE,
  MT_EVENT_RESTORE,
  MT_EVENT_KEY_DOWN,
  MT_EVENT_KEY_UP,
  MT_EVENT_MOUSE_MOVE,
  MT_EVENT_MOUSE_BUTTON_DOWN,
  MT_EVENT_MOUSE_BUTTON_UP,
  MT_EVENT_MOUSE_WHEEL,
  MT_EVENT_TEXT_INPUT,
  MT_EVENT_GAMEPAD_CONNECTED,
  MT_EVENT_GAMEPAD_DISCONNECTED,
  MT_EVENT_GAMEPAD_BUTTON_DOWN,
  MT_EVENT_GAMEPAD_BUTTON_UP,
  MT_EVENT_GAMEPAD_AXIS
} MtEventType;

/**
 * @brief Window and input event payload.
 *
 * Timestamps use the monotonic SDL nanosecond clock, resize dimensions are in
 * pixels, key codes are physical scancodes, and fields unrelated to @c type
 * are zero-initialized.
 */
typedef struct {
  MtEventType type;           /**< Event kind. */
  uint64_t time_ns;           /**< Monotonic SDL timestamp in nanoseconds. */
  int width;                  /**< Pixel width for MT_EVENT_RESIZE. */
  int height;                 /**< Pixel height for MT_EVENT_RESIZE. */
  uint32_t key;               /**< Physical scancode for key events. */
  float mouse_x;              /**< Window-relative pointer X coordinate. */
  float mouse_y;              /**< Window-relative pointer Y coordinate. */
  float mouse_dx;             /**< Relative pointer X delta on mouse move. */
  float mouse_dy;             /**< Relative pointer Y delta on mouse move. */
  float wheel_x;              /**< Horizontal scroll delta on mouse wheel. */
  float wheel_y;              /**< Vertical scroll delta on mouse wheel. */
  MtMouseButton mouse_button; /**< Mouse button for mouse button events. */
  uint32_t mouse_buttons;     /**< Pressed mouse button mask (1u << (b - 1)). */
  uint8_t clicks;             /**< Click count (1 single, 2 double, ...). */
  uint32_t gamepad_id;        /**< Positive gamepad ID for gamepad events. */
  MtGamepadButton gamepad_button; /**< Gamepad button for button events. */
  MtGamepadAxis gamepad_axis;     /**< Gamepad axis for axis motion events. */
  float axis_value; /**< Normalized axis value in [-1, 1] (triggers [0, 1]). */
  char text[MT_EVENT_TEXT_MAX]; /**< NUL-terminated UTF-8 text input payload. */
} MtEvent;

/**
 * @brief Opens a resizable window for a single-window application.
 * @param config Valid UTF-8 title and positive dimensions during the call.
 * @param out Receives ownership on success. Release with mt_window_destroy.
 * @return MT_SUCCESS or an invalid-argument, allocation, or video error.
 * On failure, @p out is unchanged and partial resources are cleaned up.
 */
MtResult mt_window_create(MtWindowConfig config, MtWindow **out);

/**
 * @brief Releases the window and its video subsystem reference.
 *
 * Destroy any attached renderer first. NULL is a no-op.
 * @param window Window to destroy, or NULL.
 */
void mt_window_destroy(MtWindow *window);

/**
 * @brief Polls the next event without blocking, filtering key auto-repeats.
 * @param window Open application window.
 * @param out Receives a value copy of the event on success.
 * @return True if an event was read; false when empty or on NULL arguments
 * (leaving @p out unchanged).
 */
bool mt_window_poll(MtWindow *window, MtEvent *out);

/**
 * @brief Polls the next event on the main thread, optionally reporting repeats.
 * @param window Open application window.
 * @param out Receives a value copy of the timestamped event on success.
 * @param repeated On success, set to true only for repeated MT_EVENT_KEY_DOWN
 * events. If NULL, key auto-repeats are filtered as in mt_window_poll.
 * @return True if an event was read; false when empty or if @p window or
 * @p out is NULL (preserving outputs). Use a single reader per queue.
 */
bool mt_window_poll_with_repeat(MtWindow *window, MtEvent *out, bool *repeated);

/**
 * @brief Enables or disables Unicode text input events for the window.
 * @param window Open application window.
 * @param enabled True to start emitting MT_EVENT_TEXT_INPUT, false to stop.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT / MT_ERROR_INTERNAL on error.
 */
MtResult mt_window_set_text_input(MtWindow *window, bool enabled);

/**
 * @brief Reports whether Unicode text input is active for the window.
 * @param window Application window (NULL returns false).
 * @return True when text input is currently enabled.
 */
bool mt_window_text_input_active(const MtWindow *window);

/**
 * @brief Requests a positive size in window units for the window.
 *
 * MT_SUCCESS means the request was accepted; the resize completes
 * asynchronously.
 * @param window Open application window.
 * @param width Positive width in window units.
 * @param height Positive height in window units.
 * @return MT_SUCCESS or an invalid-argument or platform error.
 */
MtResult mt_window_resize(MtWindow *window, int width, int height);

/**
 * @brief Requests minimizing (true) or restoring (false) the window.
 *
 * On Wayland, programmatic restore from minimized is unsupported and returns
 * MT_ERROR_UNSUPPORTED.
 * @param window Open application window.
 * @param minimized True to minimize, false to restore.
 * @return MT_SUCCESS or an error code on invalid input or platform failure.
 */
MtResult mt_window_minimize(MtWindow *window, bool minimized);

/**
 * @brief Reports whether the window is currently minimized.
 * @param window Application window (NULL returns false).
 * @return True if minimized.
 */
bool mt_window_minimized(const MtWindow *window);

/**
 * @brief Reports whether the window is currently in fullscreen mode.
 * @param window Application window (NULL returns false).
 * @return True if fullscreen.
 */
bool mt_window_fullscreen(const MtWindow *window);

/**
 * @brief Reports whether the window was created with HiDPI enabled.
 * @param window Application window (NULL returns false).
 * @return True if high-pixel-density mode is active.
 */
bool mt_window_high_dpi(const MtWindow *window);

/**
 * @brief Returns the configured vertical synchronization mode for the window.
 * @param window Application window (NULL returns MT_VSYNC_DEFAULT).
 * @return Configured MtVsyncMode.
 */
MtVsyncMode mt_window_vsync(const MtWindow *window);

/** @brief Elapsed monotonic time in nanoseconds on the SDL clock. */
uint64_t mt_time_ns(void);

/** @brief Suspends the calling thread for the given number of milliseconds. */
void mt_delay_ms(uint32_t milliseconds);
#endif
