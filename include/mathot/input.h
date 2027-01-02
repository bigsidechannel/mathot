#ifndef MATHOT_INPUT_H
#define MATHOT_INPUT_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file input.h
 * @brief Timestamped input mapping onto fixed-timestep actions.
 */

/** @brief Fixed capacity limits for actions, bindings, events, and gamepads. */
enum {
  MT_ACTIONS = 32,
  MT_BINDINGS = 64,
  MT_INPUT_EVENTS = 256,
  MT_GAMEPADS = 8
};

/**
 * @brief Readable physical keyboard keys matching USB HID / SDL3 scancodes.
 *
 * Every named key round-trips with its corresponding SDL_Scancode via
 * mt_key_from_scancode() and mt_key_to_scancode(). Unrecognized or reserved
 * scancodes map to MT_KEY_UNKNOWN.
 */
typedef enum {
  MT_KEY_UNKNOWN = 0, /**< Unrecognized or unset key. */

  MT_KEY_A = 4,
  MT_KEY_B = 5,
  MT_KEY_C = 6,
  MT_KEY_D = 7,
  MT_KEY_E = 8,
  MT_KEY_F = 9,
  MT_KEY_G = 10,
  MT_KEY_H = 11,
  MT_KEY_I = 12,
  MT_KEY_J = 13,
  MT_KEY_K = 14,
  MT_KEY_L = 15,
  MT_KEY_M = 16,
  MT_KEY_N = 17,
  MT_KEY_O = 18,
  MT_KEY_P = 19,
  MT_KEY_Q = 20,
  MT_KEY_R = 21,
  MT_KEY_S = 22,
  MT_KEY_T = 23,
  MT_KEY_U = 24,
  MT_KEY_V = 25,
  MT_KEY_W = 26,
  MT_KEY_X = 27,
  MT_KEY_Y = 28,
  MT_KEY_Z = 29,

  MT_KEY_1 = 30,
  MT_KEY_2 = 31,
  MT_KEY_3 = 32,
  MT_KEY_4 = 33,
  MT_KEY_5 = 34,
  MT_KEY_6 = 35,
  MT_KEY_7 = 36,
  MT_KEY_8 = 37,
  MT_KEY_9 = 38,
  MT_KEY_0 = 39,

  MT_KEY_RETURN = 40,
  MT_KEY_ESCAPE = 41,
  MT_KEY_BACKSPACE = 42,
  MT_KEY_TAB = 43,
  MT_KEY_SPACE = 44,

  MT_KEY_MINUS = 45,
  MT_KEY_EQUALS = 46,
  MT_KEY_LEFT_BRACKET = 47,
  MT_KEY_RIGHT_BRACKET = 48,
  MT_KEY_BACKSLASH = 49,
  MT_KEY_NON_US_HASH = 50,
  MT_KEY_SEMICOLON = 51,
  MT_KEY_APOSTROPHE = 52,
  MT_KEY_GRAVE = 53,
  MT_KEY_COMMA = 54,
  MT_KEY_PERIOD = 55,
  MT_KEY_SLASH = 56,

  MT_KEY_CAPS_LOCK = 57,

  MT_KEY_F1 = 58,
  MT_KEY_F2 = 59,
  MT_KEY_F3 = 60,
  MT_KEY_F4 = 61,
  MT_KEY_F5 = 62,
  MT_KEY_F6 = 63,
  MT_KEY_F7 = 64,
  MT_KEY_F8 = 65,
  MT_KEY_F9 = 66,
  MT_KEY_F10 = 67,
  MT_KEY_F11 = 68,
  MT_KEY_F12 = 69,

  MT_KEY_PRINT_SCREEN = 70,
  MT_KEY_SCROLL_LOCK = 71,
  MT_KEY_PAUSE = 72,
  MT_KEY_INSERT = 73,
  MT_KEY_HOME = 74,
  MT_KEY_PAGE_UP = 75,
  MT_KEY_DELETE = 76,
  MT_KEY_END = 77,
  MT_KEY_PAGE_DOWN = 78,
  MT_KEY_RIGHT = 79,
  MT_KEY_LEFT = 80,
  MT_KEY_DOWN = 81,
  MT_KEY_UP = 82,

  MT_KEY_NUM_LOCK = 83,
  MT_KEY_KP_DIVIDE = 84,
  MT_KEY_KP_MULTIPLY = 85,
  MT_KEY_KP_MINUS = 86,
  MT_KEY_KP_PLUS = 87,
  MT_KEY_KP_ENTER = 88,
  MT_KEY_KP_1 = 89,
  MT_KEY_KP_2 = 90,
  MT_KEY_KP_3 = 91,
  MT_KEY_KP_4 = 92,
  MT_KEY_KP_5 = 93,
  MT_KEY_KP_6 = 94,
  MT_KEY_KP_7 = 95,
  MT_KEY_KP_8 = 96,
  MT_KEY_KP_9 = 97,
  MT_KEY_KP_0 = 98,
  MT_KEY_KP_PERIOD = 99,

  MT_KEY_NON_US_BACKSLASH = 100,
  MT_KEY_APPLICATION = 101,
  MT_KEY_POWER = 102,
  MT_KEY_KP_EQUALS = 103,
  MT_KEY_F13 = 104,
  MT_KEY_F14 = 105,
  MT_KEY_F15 = 106,
  MT_KEY_F16 = 107,
  MT_KEY_F17 = 108,
  MT_KEY_F18 = 109,
  MT_KEY_F19 = 110,
  MT_KEY_F20 = 111,
  MT_KEY_F21 = 112,
  MT_KEY_F22 = 113,
  MT_KEY_F23 = 114,
  MT_KEY_F24 = 115,
  MT_KEY_EXECUTE = 116,
  MT_KEY_HELP = 117,
  MT_KEY_MENU = 118,
  MT_KEY_SELECT = 119,
  MT_KEY_STOP = 120,
  MT_KEY_AGAIN = 121,
  MT_KEY_UNDO = 122,
  MT_KEY_CUT = 123,
  MT_KEY_COPY = 124,
  MT_KEY_PASTE = 125,
  MT_KEY_FIND = 126,
  MT_KEY_MUTE = 127,
  MT_KEY_VOLUME_UP = 128,
  MT_KEY_VOLUME_DOWN = 129,

  MT_KEY_KP_COMMA = 133,
  MT_KEY_KP_EQUALS_AS400 = 134,

  MT_KEY_INTERNATIONAL_1 = 135,
  MT_KEY_INTERNATIONAL_2 = 136,
  MT_KEY_INTERNATIONAL_3 = 137,
  MT_KEY_INTERNATIONAL_4 = 138,
  MT_KEY_INTERNATIONAL_5 = 139,
  MT_KEY_INTERNATIONAL_6 = 140,
  MT_KEY_INTERNATIONAL_7 = 141,
  MT_KEY_INTERNATIONAL_8 = 142,
  MT_KEY_INTERNATIONAL_9 = 143,
  MT_KEY_LANG_1 = 144,
  MT_KEY_LANG_2 = 145,
  MT_KEY_LANG_3 = 146,
  MT_KEY_LANG_4 = 147,
  MT_KEY_LANG_5 = 148,
  MT_KEY_LANG_6 = 149,
  MT_KEY_LANG_7 = 150,
  MT_KEY_LANG_8 = 151,
  MT_KEY_LANG_9 = 152,

  MT_KEY_ALT_ERASE = 153,
  MT_KEY_SYSREQ = 154,
  MT_KEY_CANCEL = 155,
  MT_KEY_CLEAR = 156,
  MT_KEY_PRIOR = 157,
  MT_KEY_RETURN2 = 158,
  MT_KEY_SEPARATOR = 159,
  MT_KEY_OUT = 160,
  MT_KEY_OPER = 161,
  MT_KEY_CLEAR_AGAIN = 162,
  MT_KEY_CRSEL = 163,
  MT_KEY_EXSEL = 164,
  MT_KEY_FRONT = 165,

  MT_KEY_KP_00 = 176,
  MT_KEY_KP_000 = 177,
  MT_KEY_THOUSANDS_SEPARATOR = 178,
  MT_KEY_DECIMAL_SEPARATOR = 179,
  MT_KEY_CURRENCY_UNIT = 180,
  MT_KEY_CURRENCY_SUBUNIT = 181,
  MT_KEY_KP_LEFT_PAREN = 182,
  MT_KEY_KP_RIGHT_PAREN = 183,
  MT_KEY_KP_LEFT_BRACE = 184,
  MT_KEY_KP_RIGHT_BRACE = 185,
  MT_KEY_KP_TAB = 186,
  MT_KEY_KP_BACKSPACE = 187,
  MT_KEY_KP_A = 188,
  MT_KEY_KP_B = 189,
  MT_KEY_KP_C = 190,
  MT_KEY_KP_D = 191,
  MT_KEY_KP_E = 192,
  MT_KEY_KP_F = 193,
  MT_KEY_KP_XOR = 194,
  MT_KEY_KP_POWER = 195,
  MT_KEY_KP_PERCENT = 196,
  MT_KEY_KP_LESS = 197,
  MT_KEY_KP_GREATER = 198,
  MT_KEY_KP_AMPERSAND = 199,
  MT_KEY_KP_DBL_AMPERSAND = 200,
  MT_KEY_KP_VERTICAL_BAR = 201,
  MT_KEY_KP_DBL_VERTICAL_BAR = 202,
  MT_KEY_KP_COLON = 203,
  MT_KEY_KP_HASH = 204,
  MT_KEY_KP_SPACE = 205,
  MT_KEY_KP_AT = 206,
  MT_KEY_KP_EXCLAM = 207,
  MT_KEY_KP_MEM_STORE = 208,
  MT_KEY_KP_MEM_RECALL = 209,
  MT_KEY_KP_MEM_CLEAR = 210,
  MT_KEY_KP_MEM_ADD = 211,
  MT_KEY_KP_MEM_SUBTRACT = 212,
  MT_KEY_KP_MEM_MULTIPLY = 213,
  MT_KEY_KP_MEM_DIVIDE = 214,
  MT_KEY_KP_PLUS_MINUS = 215,
  MT_KEY_KP_CLEAR = 216,
  MT_KEY_KP_CLEAR_ENTRY = 217,
  MT_KEY_KP_BINARY = 218,
  MT_KEY_KP_OCTAL = 219,
  MT_KEY_KP_DECIMAL = 220,
  MT_KEY_KP_HEXADECIMAL = 221,

  MT_KEY_LEFT_CTRL = 224,
  MT_KEY_LEFT_SHIFT = 225,
  MT_KEY_LEFT_ALT = 226,
  MT_KEY_LEFT_GUI = 227,
  MT_KEY_RIGHT_CTRL = 228,
  MT_KEY_RIGHT_SHIFT = 229,
  MT_KEY_RIGHT_ALT = 230,
  MT_KEY_RIGHT_GUI = 231,

  MT_KEY_MODE = 257,

  MT_KEY_SLEEP = 258,
  MT_KEY_WAKE = 259,
  MT_KEY_CHANNEL_INCREMENT = 260,
  MT_KEY_CHANNEL_DECREMENT = 261,
  MT_KEY_MEDIA_PLAY = 262,
  MT_KEY_MEDIA_PAUSE = 263,
  MT_KEY_MEDIA_RECORD = 264,
  MT_KEY_MEDIA_FAST_FORWARD = 265,
  MT_KEY_MEDIA_REWIND = 266,
  MT_KEY_MEDIA_NEXT_TRACK = 267,
  MT_KEY_MEDIA_PREVIOUS_TRACK = 268,
  MT_KEY_MEDIA_STOP = 269,
  MT_KEY_MEDIA_EJECT = 270,
  MT_KEY_MEDIA_PLAY_PAUSE = 271,
  MT_KEY_MEDIA_SELECT = 272,

  MT_KEY_AC_NEW = 273,
  MT_KEY_AC_OPEN = 274,
  MT_KEY_AC_CLOSE = 275,
  MT_KEY_AC_EXIT = 276,
  MT_KEY_AC_SAVE = 277,
  MT_KEY_AC_PRINT = 278,
  MT_KEY_AC_PROPERTIES = 279,
  MT_KEY_AC_SEARCH = 280,
  MT_KEY_AC_HOME = 281,
  MT_KEY_AC_BACK = 282,
  MT_KEY_AC_FORWARD = 283,
  MT_KEY_AC_STOP = 284,
  MT_KEY_AC_REFRESH = 285,
  MT_KEY_AC_BOOKMARKS = 286,

  MT_KEY_SOFT_LEFT = 287,
  MT_KEY_SOFT_RIGHT = 288,
  MT_KEY_CALL = 289,
  MT_KEY_END_CALL = 290,

  MT_KEY_COUNT = 512 /**< Exclusive upper bound matching SDL_SCANCODE_COUNT. */
} MtKey;

/** @brief Standard gamepad button identifiers. */
typedef enum {
  MT_PAD_SOUTH = 1,          /**< Bottom face button (A / Cross). */
  MT_PAD_EAST = 2,           /**< Right face button (B / Circle). */
  MT_PAD_WEST = 3,           /**< Left face button (X / Square). */
  MT_PAD_NORTH = 4,          /**< Top face button (Y / Triangle). */
  MT_PAD_LEFT_SHOULDER = 5,  /**< Left shoulder button (LB / L1). */
  MT_PAD_RIGHT_SHOULDER = 6, /**< Right shoulder button (RB / R1). */
  MT_PAD_START = 7,          /**< Start / menu button. */
  MT_PAD_BACK = 8,           /**< Back / select button. */
  MT_PAD_DPAD_UP = 9,        /**< Directional pad up. */
  MT_PAD_DPAD_DOWN = 10,     /**< Directional pad down. */
  MT_PAD_DPAD_LEFT = 11,     /**< Directional pad left. */
  MT_PAD_DPAD_RIGHT = 12,    /**< Directional pad right. */
} MtGamepadButton;

/** @brief Gamepad disconnection event. */
typedef struct {
  uint32_t device_id; /**< Disconnected gamepad identifier. */
  uint64_t time_ns;   /**< Disconnection timestamp in nanoseconds. */
} MtGamepadDisconnect;

/** @brief Timestamped gamepad button transition. */
typedef struct {
  uint64_t time_ns;       /**< Timestamp relative to origin in nanoseconds. */
  uint32_t device_id;     /**< Positive connected gamepad identifier. */
  MtGamepadButton button; /**< Valid gamepad button identifier. */
  bool down;              /**< True on press, false on release. */
} MtGamepadEvent;

/** @brief Single-threaded, application-owned action mapper. */
typedef struct MtInput MtInput;

/**
 * @brief Legacy timestamped physical key transition using raw scancodes.
 * @deprecated Prefer MtKey with mt_input_push_key(). Retained for ABI
 * compatibility.
 */
typedef struct {
  uint64_t time_ns; /**< Timestamp relative to origin in nanoseconds. */
  uint32_t key;     /**< Raw physical key scancode. */
  bool down;        /**< True on press, false on release. */
} MtKeyEvent;

/** @brief Per-step press count and end-of-step held state for an action. */
typedef struct {
  unsigned presses; /**< Number of new presses recorded during this step. */
  bool held;        /**< True if any bound source remained held at step end. */
} MtAction;

/** @brief Completed fixed-step timestamp and snapshot of all actions. */
typedef struct {
  uint64_t end_ns;              /**< Step end timestamp in nanoseconds. */
  MtAction actions[MT_ACTIONS]; /**< Action states indexed by action ID. */
} MtStep;

/**
 * @brief Converts a raw SDL/USB HID scancode into a readable MtKey.
 * @param scancode Raw SDL_Scancode numeric value.
 * @return Matching MtKey, or MT_KEY_UNKNOWN for undefined or out-of-range
 * codes.
 */
MtKey mt_key_from_scancode(uint32_t scancode);

/**
 * @brief Converts a readable MtKey into its raw SDL/USB HID scancode.
 * @param key Key enumerator to convert.
 * @return Matching non-zero scancode, or 0 for MT_KEY_UNKNOWN or invalid keys.
 */
uint32_t mt_key_to_scancode(MtKey key);

/**
 * @brief Reports whether @p key is a recognized non-unknown MtKey enumerator.
 * @param key Key enumerator to validate.
 * @return True if @p key maps to a valid SDL/USB HID scancode.
 */
bool mt_key_valid(MtKey key);

/**
 * @brief Returns a stable English display name for a key.
 * @param key Key enumerator to describe.
 * @return Static NUL-terminated ASCII name, or "Unknown" for invalid keys.
 */
const char *mt_key_name(MtKey key);

/**
 * @brief Creates an action mapper starting at timestamp zero.
 * @param interval_ns Positive fixed-step duration in nanoseconds.
 * @param out Receives the new mapper on success. Destroy with
 * mt_input_destroy().
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT, or MT_ERROR_OUT_OF_MEMORY.
 * On error, @p out is unchanged.
 */
MtResult mt_input_create(uint64_t interval_ns, MtInput **out);

/** @brief Destroys an owned action mapper and its queued events. NULL no-op. */
void mt_input_destroy(MtInput *input);

/**
 * @brief Binds a readable MtKey to an application action index.
 * @param input Active action mapper.
 * @param key Valid MtKey (not MT_KEY_UNKNOWN).
 * @param action Action index in [0, MT_ACTIONS).
 * @return MT_SUCCESS (including idempotent re-bind), MT_ERROR_INVALID_ARGUMENT
 * on invalid input or conflict, or MT_ERROR_OUT_OF_MEMORY when full.
 * On error, existing bindings are preserved.
 */
MtResult mt_input_bind_key(MtInput *input, MtKey key, unsigned action);

/**
 * @brief Queues a readable MtKey transition. Unbound valid keys are ignored.
 * @param input Active action mapper.
 * @param time_ns Non-decreasing timestamp in nanoseconds.
 * @param key Valid MtKey (not MT_KEY_UNKNOWN).
 * @param down True on press, false on release.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid key/order/input, or
 * MT_ERROR_OUT_OF_MEMORY when the event queue is full.
 * On error, the queue is preserved.
 */
MtResult mt_input_push_key(MtInput *input, uint64_t time_ns, MtKey key,
                           bool down);

/**
 * @brief Legacy raw-scancode key binding function.
 * @deprecated Prefer mt_input_bind_key() with MtKey. Retained for backward
 * compatibility.
 * @param input Active action mapper.
 * @param key Non-zero raw physical key scancode.
 * @param action Action index in [0, MT_ACTIONS).
 * @return MT_SUCCESS (including idempotent re-bind), MT_ERROR_INVALID_ARGUMENT
 * on conflict or invalid input, or MT_ERROR_OUT_OF_MEMORY when full.
 * On error, existing bindings are preserved.
 */
MtResult mt_input_bind(MtInput *input, uint32_t key, unsigned action);

/**
 * @brief Legacy raw-scancode key event push function.
 * @deprecated Prefer mt_input_push_key() with MtKey. Retained for backward
 * compatibility.
 * @param input Active action mapper.
 * @param event Non-decreasing timestamped raw key event.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid key/order/input, or
 * MT_ERROR_OUT_OF_MEMORY when the queue is full.
 * On error, the queue is preserved.
 */
MtResult mt_input_push(MtInput *input, MtKeyEvent event);

/**
 * @brief Consumes one fixed physics step when enough elapsed time is ready.
 *
 * Push all events for the current frame in timestamp order, then call in a
 * loop until false.
 * @param input Active action mapper.
 * @param elapsed_ns Total elapsed nanoseconds since origin.
 * @param out Receives a value copy of the completed step on success.
 * @return True if a step was produced; false on NULL or insufficient time
 * (leaving state and @p out unchanged). Events on the exact boundary belong to
 * the step.
 */
bool mt_input_step(MtInput *input, uint64_t elapsed_ns, MtStep *out);

/**
 * @brief Binds a gamepad button to an action index. May share an action with
 * keyboard keys and other devices.
 * @param input Active action mapper.
 * @param button Valid gamepad button.
 * @param action Action index in [0, MT_ACTIONS).
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on conflict/invalid input, or
 * MT_ERROR_OUT_OF_MEMORY when the binding table is full.
 */
MtResult mt_input_bind_gamepad(MtInput *input, MtGamepadButton button,
                               unsigned action);

/**
 * @brief Registers a positive gamepad device identifier as connected.
 * @param input Active action mapper.
 * @param device_id Non-zero gamepad identifier.
 * @return MT_SUCCESS (including already connected), MT_ERROR_INVALID_ARGUMENT,
 * or MT_ERROR_OUT_OF_MEMORY when the gamepad table is full.
 */
MtResult mt_input_gamepad_connect(MtInput *input, uint32_t device_id);

/**
 * @brief Disconnects a connected gamepad and synthesizes release events for
 * any buttons it held at @p event.time_ns.
 * @param input Active action mapper.
 * @param event Disconnected device identifier and non-decreasing timestamp.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid/unconnected device
 * or out-of-order timestamp, or MT_ERROR_OUT_OF_MEMORY when the queue is full.
 */
MtResult mt_input_gamepad_disconnect(MtInput *input, MtGamepadDisconnect event);

/** @brief Reports whether @p device_id is currently connected. */
bool mt_input_gamepad_connected(const MtInput *input, uint32_t device_id);

/**
 * @brief Queues a timestamped button event from a connected gamepad.
 * @param input Active action mapper.
 * @param event Valid button event from a connected gamepad.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid/unconnected device
 * or out-of-order timestamp, or MT_ERROR_OUT_OF_MEMORY when the queue is full.
 */
MtResult mt_input_push_gamepad(MtInput *input, MtGamepadEvent event);

/**
 * @brief Legacy raw-scancode keyboard binding record.
 * @deprecated Retained for backward compatibility with raw scancode bindings.
 */
typedef struct {
  uint32_t key;    /**< Raw physical key scancode (below gamepad range). */
  unsigned action; /**< Action index in [0, MT_ACTIONS). */
} MtKeyBinding;

/**
 * @brief Legacy raw-scancode keyboard rebind specification.
 * @deprecated Retained for backward compatibility with raw scancode bindings.
 */
typedef struct {
  uint32_t old_key; /**< Existing raw key to remove (0 to add only). */
  uint32_t new_key; /**< Non-zero raw key to bind. */
  unsigned action;  /**< Target action index in [0, MT_ACTIONS). */
} MtKeyRebind;

/**
 * @brief Legacy raw-scancode keyboard unbind function.
 * @deprecated Retained for backward compatibility with raw scancode bindings.
 * @param input Active action mapper.
 * @param key Non-zero raw keyboard scancode to unbind.
 * @return MT_SUCCESS (including unbound valid keys) or
 * MT_ERROR_INVALID_ARGUMENT on invalid input. Existing bindings are preserved
 * on error.
 */
MtResult mt_input_unbind(MtInput *input, uint32_t key);

/**
 * @brief Legacy raw-scancode keyboard rebind function.
 * @deprecated Retained for backward compatibility with raw scancode bindings.
 * @param input Active action mapper.
 * @param spec Old key, new key, and target action specification.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY when full. Existing bindings are preserved on error.
 */
MtResult mt_input_rebind(MtInput *input, MtKeyRebind spec);

/**
 * @brief Legacy listing of raw-scancode keyboard bindings.
 * @deprecated Retained for backward compatibility with raw scancode bindings.
 * @param input Read-only action mapper (NULL returns 0).
 * @param out Caller buffer to fill (NULL to query count only).
 * @param capacity Element capacity of @p out.
 * @return Total keyboard binding count.
 */
size_t mt_input_get_bindings(const MtInput *input, MtKeyBinding *out,
                             size_t capacity);

#endif
