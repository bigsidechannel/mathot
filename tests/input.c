#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <string.h>

enum { JUMP, SPACE = 44, ENTER = 40 };

static MtInput *make_input(void) {
  MtInput *input = NULL;
  CHECK(mt_input_create(10, &input) == MT_SUCCESS);
  CHECK(mt_input_bind(input, SPACE, JUMP) == MT_SUCCESS);
  CHECK(mt_input_bind(input, ENTER, JUMP) == MT_SUCCESS);
  return input;
}

static void replay(unsigned frame_ns, MtStep steps[10]) {
  const MtKeyEvent events[] = {
      {1, SPACE, true},   {2, SPACE, false}, {11, ENTER, true},
      {12, ENTER, true},  {18, SPACE, true}, {21, ENTER, false},
      {33, SPACE, false}, {50, SPACE, true}, {50, SPACE, false},
      {50, ENTER, true},  {70, ENTER, false}};
  unsigned next = 0;
  unsigned count = 0;
  MtInput *input = make_input();
  for (unsigned time = 0; time < 100 + frame_ns; time += frame_ns) {
    unsigned now = time > 100 ? 100 : time;
    while (next < sizeof(events) / sizeof(events[0]) &&
           events[next].time_ns <= now) {
      CHECK(mt_input_push(input, events[next]) == MT_SUCCESS);
      ++next;
    }
    MtStep step;
    while (mt_input_step(input, now, &step)) {
      CHECK(count < 10);
      steps[count++] = step;
    }
  }
  CHECK(count == 10);
  mt_input_destroy(input);
}

static void check_mt_key_roundtrip_and_bounds(void) {
  static const MtKey known_keys[] = {
      MT_KEY_A,
      MT_KEY_B,
      MT_KEY_C,
      MT_KEY_D,
      MT_KEY_E,
      MT_KEY_F,
      MT_KEY_G,
      MT_KEY_H,
      MT_KEY_I,
      MT_KEY_J,
      MT_KEY_K,
      MT_KEY_L,
      MT_KEY_M,
      MT_KEY_N,
      MT_KEY_O,
      MT_KEY_P,
      MT_KEY_Q,
      MT_KEY_R,
      MT_KEY_S,
      MT_KEY_T,
      MT_KEY_U,
      MT_KEY_V,
      MT_KEY_W,
      MT_KEY_X,
      MT_KEY_Y,
      MT_KEY_Z,
      MT_KEY_1,
      MT_KEY_2,
      MT_KEY_3,
      MT_KEY_4,
      MT_KEY_5,
      MT_KEY_6,
      MT_KEY_7,
      MT_KEY_8,
      MT_KEY_9,
      MT_KEY_0,
      MT_KEY_RETURN,
      MT_KEY_ESCAPE,
      MT_KEY_BACKSPACE,
      MT_KEY_TAB,
      MT_KEY_SPACE,
      MT_KEY_MINUS,
      MT_KEY_EQUALS,
      MT_KEY_LEFT_BRACKET,
      MT_KEY_RIGHT_BRACKET,
      MT_KEY_BACKSLASH,
      MT_KEY_NON_US_HASH,
      MT_KEY_SEMICOLON,
      MT_KEY_APOSTROPHE,
      MT_KEY_GRAVE,
      MT_KEY_COMMA,
      MT_KEY_PERIOD,
      MT_KEY_SLASH,
      MT_KEY_CAPS_LOCK,
      MT_KEY_F1,
      MT_KEY_F2,
      MT_KEY_F3,
      MT_KEY_F4,
      MT_KEY_F5,
      MT_KEY_F6,
      MT_KEY_F7,
      MT_KEY_F8,
      MT_KEY_F9,
      MT_KEY_F10,
      MT_KEY_F11,
      MT_KEY_F12,
      MT_KEY_PRINT_SCREEN,
      MT_KEY_SCROLL_LOCK,
      MT_KEY_PAUSE,
      MT_KEY_INSERT,
      MT_KEY_HOME,
      MT_KEY_PAGE_UP,
      MT_KEY_DELETE,
      MT_KEY_END,
      MT_KEY_PAGE_DOWN,
      MT_KEY_RIGHT,
      MT_KEY_LEFT,
      MT_KEY_DOWN,
      MT_KEY_UP,
      MT_KEY_NUM_LOCK,
      MT_KEY_KP_DIVIDE,
      MT_KEY_KP_MULTIPLY,
      MT_KEY_KP_MINUS,
      MT_KEY_KP_PLUS,
      MT_KEY_KP_ENTER,
      MT_KEY_KP_1,
      MT_KEY_KP_2,
      MT_KEY_KP_3,
      MT_KEY_KP_4,
      MT_KEY_KP_5,
      MT_KEY_KP_6,
      MT_KEY_KP_7,
      MT_KEY_KP_8,
      MT_KEY_KP_9,
      MT_KEY_KP_0,
      MT_KEY_KP_PERIOD,
      MT_KEY_NON_US_BACKSLASH,
      MT_KEY_APPLICATION,
      MT_KEY_POWER,
      MT_KEY_KP_EQUALS,
      MT_KEY_F13,
      MT_KEY_F14,
      MT_KEY_F15,
      MT_KEY_F16,
      MT_KEY_F17,
      MT_KEY_F18,
      MT_KEY_F19,
      MT_KEY_F20,
      MT_KEY_F21,
      MT_KEY_F22,
      MT_KEY_F23,
      MT_KEY_F24,
      MT_KEY_EXECUTE,
      MT_KEY_HELP,
      MT_KEY_MENU,
      MT_KEY_SELECT,
      MT_KEY_STOP,
      MT_KEY_AGAIN,
      MT_KEY_UNDO,
      MT_KEY_CUT,
      MT_KEY_COPY,
      MT_KEY_PASTE,
      MT_KEY_FIND,
      MT_KEY_MUTE,
      MT_KEY_VOLUME_UP,
      MT_KEY_VOLUME_DOWN,
      MT_KEY_KP_COMMA,
      MT_KEY_KP_EQUALS_AS400,
      MT_KEY_INTERNATIONAL_1,
      MT_KEY_INTERNATIONAL_2,
      MT_KEY_INTERNATIONAL_3,
      MT_KEY_INTERNATIONAL_4,
      MT_KEY_INTERNATIONAL_5,
      MT_KEY_INTERNATIONAL_6,
      MT_KEY_INTERNATIONAL_7,
      MT_KEY_INTERNATIONAL_8,
      MT_KEY_INTERNATIONAL_9,
      MT_KEY_LANG_1,
      MT_KEY_LANG_2,
      MT_KEY_LANG_3,
      MT_KEY_LANG_4,
      MT_KEY_LANG_5,
      MT_KEY_LANG_6,
      MT_KEY_LANG_7,
      MT_KEY_LANG_8,
      MT_KEY_LANG_9,
      MT_KEY_ALT_ERASE,
      MT_KEY_SYSREQ,
      MT_KEY_CANCEL,
      MT_KEY_CLEAR,
      MT_KEY_PRIOR,
      MT_KEY_RETURN2,
      MT_KEY_SEPARATOR,
      MT_KEY_OUT,
      MT_KEY_OPER,
      MT_KEY_CLEAR_AGAIN,
      MT_KEY_CRSEL,
      MT_KEY_EXSEL,
      MT_KEY_FRONT,
      MT_KEY_KP_00,
      MT_KEY_KP_000,
      MT_KEY_THOUSANDS_SEPARATOR,
      MT_KEY_DECIMAL_SEPARATOR,
      MT_KEY_CURRENCY_UNIT,
      MT_KEY_CURRENCY_SUBUNIT,
      MT_KEY_KP_LEFT_PAREN,
      MT_KEY_KP_RIGHT_PAREN,
      MT_KEY_KP_LEFT_BRACE,
      MT_KEY_KP_RIGHT_BRACE,
      MT_KEY_KP_TAB,
      MT_KEY_KP_BACKSPACE,
      MT_KEY_KP_A,
      MT_KEY_KP_B,
      MT_KEY_KP_C,
      MT_KEY_KP_D,
      MT_KEY_KP_E,
      MT_KEY_KP_F,
      MT_KEY_KP_XOR,
      MT_KEY_KP_POWER,
      MT_KEY_KP_PERCENT,
      MT_KEY_KP_LESS,
      MT_KEY_KP_GREATER,
      MT_KEY_KP_AMPERSAND,
      MT_KEY_KP_DBL_AMPERSAND,
      MT_KEY_KP_VERTICAL_BAR,
      MT_KEY_KP_DBL_VERTICAL_BAR,
      MT_KEY_KP_COLON,
      MT_KEY_KP_HASH,
      MT_KEY_KP_SPACE,
      MT_KEY_KP_AT,
      MT_KEY_KP_EXCLAM,
      MT_KEY_KP_MEM_STORE,
      MT_KEY_KP_MEM_RECALL,
      MT_KEY_KP_MEM_CLEAR,
      MT_KEY_KP_MEM_ADD,
      MT_KEY_KP_MEM_SUBTRACT,
      MT_KEY_KP_MEM_MULTIPLY,
      MT_KEY_KP_MEM_DIVIDE,
      MT_KEY_KP_PLUS_MINUS,
      MT_KEY_KP_CLEAR,
      MT_KEY_KP_CLEAR_ENTRY,
      MT_KEY_KP_BINARY,
      MT_KEY_KP_OCTAL,
      MT_KEY_KP_DECIMAL,
      MT_KEY_KP_HEXADECIMAL,
      MT_KEY_LEFT_CTRL,
      MT_KEY_LEFT_SHIFT,
      MT_KEY_LEFT_ALT,
      MT_KEY_LEFT_GUI,
      MT_KEY_RIGHT_CTRL,
      MT_KEY_RIGHT_SHIFT,
      MT_KEY_RIGHT_ALT,
      MT_KEY_RIGHT_GUI,
      MT_KEY_MODE,
      MT_KEY_SLEEP,
      MT_KEY_WAKE,
      MT_KEY_CHANNEL_INCREMENT,
      MT_KEY_CHANNEL_DECREMENT,
      MT_KEY_MEDIA_PLAY,
      MT_KEY_MEDIA_PAUSE,
      MT_KEY_MEDIA_RECORD,
      MT_KEY_MEDIA_FAST_FORWARD,
      MT_KEY_MEDIA_REWIND,
      MT_KEY_MEDIA_NEXT_TRACK,
      MT_KEY_MEDIA_PREVIOUS_TRACK,
      MT_KEY_MEDIA_STOP,
      MT_KEY_MEDIA_EJECT,
      MT_KEY_MEDIA_PLAY_PAUSE,
      MT_KEY_MEDIA_SELECT,
      MT_KEY_AC_NEW,
      MT_KEY_AC_OPEN,
      MT_KEY_AC_CLOSE,
      MT_KEY_AC_EXIT,
      MT_KEY_AC_SAVE,
      MT_KEY_AC_PRINT,
      MT_KEY_AC_PROPERTIES,
      MT_KEY_AC_SEARCH,
      MT_KEY_AC_HOME,
      MT_KEY_AC_BACK,
      MT_KEY_AC_FORWARD,
      MT_KEY_AC_STOP,
      MT_KEY_AC_REFRESH,
      MT_KEY_AC_BOOKMARKS,
      MT_KEY_SOFT_LEFT,
      MT_KEY_SOFT_RIGHT,
      MT_KEY_CALL,
      MT_KEY_END_CALL,
  };
  constexpr size_t k_known = sizeof(known_keys) / sizeof(known_keys[0]);
  bool seen[MT_KEY_COUNT] = {false};

  for (size_t i = 0; i < k_known; ++i) {
    const MtKey k = known_keys[i];
    CHECK(mt_key_valid(k));
    const uint32_t sc = mt_key_to_scancode(k);
    CHECK(sc > 0U && sc < (uint32_t)MT_KEY_COUNT);
    CHECK(mt_key_from_scancode(sc) == k);
    CHECK(!seen[sc]);
    seen[sc] = true;
    const char *name = mt_key_name(k);
    CHECK(name != nullptr && name[0] != '\0' && strcmp(name, "Unknown") != 0);
  }
  CHECK(strcmp(mt_key_name(MT_KEY_SPACE), "Space") == 0);
  CHECK(strcmp(mt_key_name(MT_KEY_RETURN), "Return") == 0);
  CHECK(strcmp(mt_key_name(MT_KEY_LEFT_CTRL), "LeftCtrl") == 0);

  size_t valid_count = 0;
  for (uint32_t sc = 0U; sc < (uint32_t)MT_KEY_COUNT; ++sc) {
    const MtKey mapped = mt_key_from_scancode(sc);
    if (seen[sc]) {
      CHECK(mapped != MT_KEY_UNKNOWN);
      CHECK(mt_key_to_scancode(mapped) == sc);
      ++valid_count;
    } else {
      CHECK(mapped == MT_KEY_UNKNOWN);
      // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
      const MtKey gap = (MtKey)sc;
      CHECK(!mt_key_valid(gap));
      CHECK(mt_key_to_scancode(gap) == 0U);
      CHECK(strcmp(mt_key_name(gap), "Unknown") == 0);
    }
  }
  CHECK(valid_count == k_known);

  static const uint32_t bad_codes[] = {
      0U,   1U,   3U,   130U, 132U, 166U, 175U,        222U,
      232U, 256U, 291U, 400U, 511U, 512U, 0x80000000U, UINT32_MAX};
  for (size_t i = 0; i < sizeof(bad_codes) / sizeof(bad_codes[0]); ++i)
    CHECK(mt_key_from_scancode(bad_codes[i]) == MT_KEY_UNKNOWN);
  CHECK(!mt_key_valid(MT_KEY_UNKNOWN));
  CHECK(!mt_key_valid(MT_KEY_COUNT));
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(!mt_key_valid((MtKey)-1));
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(mt_key_to_scancode((MtKey)-1) == 0U);
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(strcmp(mt_key_name((MtKey)-1), "Unknown") == 0);

  /* Dual-path mt_input_bind_key / mt_input_push_key + legacy interop. */
  MtInput *in = nullptr;
  CHECK(mt_input_create(10, &in) == MT_SUCCESS);
  CHECK(mt_input_bind_key(nullptr, MT_KEY_SPACE, JUMP) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_key(in, MT_KEY_UNKNOWN, JUMP) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_key(in, MT_KEY_COUNT, JUMP) == MT_ERROR_INVALID_ARGUMENT);
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(mt_input_bind_key(in, (MtKey)1, JUMP) == MT_ERROR_INVALID_ARGUMENT);
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(mt_input_bind_key(in, (MtKey)130, JUMP) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_key(in, MT_KEY_SPACE, MT_ACTIONS) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_key(in, MT_KEY_SPACE, JUMP) == MT_SUCCESS);
  CHECK(mt_input_bind_key(in, MT_KEY_SPACE, JUMP) == MT_SUCCESS);
  CHECK(mt_input_bind_key(in, MT_KEY_SPACE, 1U) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind(in, 0x80000001U, JUMP) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push(in, (MtKeyEvent){1, 0x80000001U, true}) ==
        MT_ERROR_INVALID_ARGUMENT);

  CHECK(mt_input_push_key(nullptr, 1, MT_KEY_SPACE, true) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push_key(in, 1, MT_KEY_UNKNOWN, true) ==
        MT_ERROR_INVALID_ARGUMENT);
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(mt_input_push_key(in, 1, (MtKey)130, true) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push_key(in, 2, MT_KEY_A, true) == MT_SUCCESS);
  CHECK(mt_input_push_key(in, 5, MT_KEY_SPACE, true) == MT_SUCCESS);
  CHECK(mt_input_push_key(in, 4, MT_KEY_SPACE, false) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* Legacy raw scancode release matches MtKey press seamlessly. */
  CHECK(mt_input_push(in, (MtKeyEvent){8, mt_key_to_scancode(MT_KEY_SPACE),
                                       false}) == MT_SUCCESS);
  MtStep step = {0};
  CHECK(mt_input_step(in, 10, &step));
  CHECK(step.actions[JUMP].presses == 1U && !step.actions[JUMP].held);
  mt_input_destroy(in);
}

static void check_multidevice_bindings_and_errors(void) {
  enum { FIRE = 0, MOVE_R = 1, MOVE_L = 2, BOOST = 3 };
  MtInput *in = nullptr;
  CHECK(mt_input_create(10, &in) == MT_SUCCESS);

  /* Bind key, mouse, gamepad button, and gamepad axes (pos/neg/trigger). */
  const MtInputBinding b_key = mt_binding_key(MT_KEY_SPACE);
  const MtInputBinding b_mouse = mt_binding_mouse(MT_MOUSE_BUTTON_LEFT);
  const MtInputBinding b_pad = mt_binding_gamepad_button(MT_PAD_SOUTH);
  const MtInputBinding b_axis_pos =
      mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_X, MT_AXIS_POSITIVE, 0.5f);
  const MtInputBinding b_axis_neg =
      mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_X, MT_AXIS_NEGATIVE, 0.5f);
  const MtInputBinding b_trig = mt_binding_gamepad_axis(
      MT_GAMEPAD_AXIS_RIGHT_TRIGGER, MT_AXIS_POSITIVE, 0.4f);

  CHECK(mt_input_bind_action(in, FIRE, b_key) == MT_SUCCESS);
  CHECK(mt_input_bind_action(in, FIRE, b_mouse) == MT_SUCCESS);
  CHECK(mt_input_bind_action(in, FIRE, b_pad) == MT_SUCCESS);
  CHECK(mt_input_bind_action(in, MOVE_R, b_axis_pos) == MT_SUCCESS);
  CHECK(mt_input_bind_action(in, MOVE_L, b_axis_neg) == MT_SUCCESS);
  CHECK(mt_input_bind_action(in, BOOST, b_trig) == MT_SUCCESS);
  /* Idempotent bind succeeds. */
  CHECK(mt_input_bind_action(in, MOVE_R, b_axis_pos) == MT_SUCCESS);
  CHECK(mt_input_list_bindings(in, nullptr, 0) == 6U);

  /* Negative paths: empty binding, invalid inputs, conflicts must preserve
   * existing bindings intact. */
  const MtInputBinding empty = {0};
  CHECK(mt_input_bind_action(nullptr, FIRE, b_key) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(in, MT_ACTIONS, b_key) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(in, FIRE, empty) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(in, FIRE, mt_binding_key(MT_KEY_UNKNOWN)) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(in, FIRE,
                             mt_binding_mouse(MT_MOUSE_BUTTON_UNKNOWN)) ==
        MT_ERROR_INVALID_ARGUMENT);
  // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
  CHECK(mt_input_bind_action(in, FIRE,
                             mt_binding_gamepad_button((MtGamepadButton)99)) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(in, FIRE,
                             mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_UNKNOWN,
                                                     MT_AXIS_POSITIVE, 0.5f)) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* Triggers cannot bind MT_AXIS_NEGATIVE. */
  CHECK(mt_input_bind_action(
            in, FIRE,
            mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                    MT_AXIS_NEGATIVE, 0.5f)) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* Invalid axis thresholds: 0, negative, >1, NaN, Inf. */
  CHECK(mt_input_bind_action(in, FIRE,
                             mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_Y,
                                                     MT_AXIS_POSITIVE, 0.0f)) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(
            in, FIRE,
            mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_Y, MT_AXIS_POSITIVE,
                                    -0.2f)) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(in, FIRE,
                             mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_Y,
                                                     MT_AXIS_POSITIVE, 1.1f)) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(in, FIRE,
                             mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_Y,
                                                     MT_AXIS_POSITIVE, NAN)) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(
            in, FIRE,
            mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_Y, MT_AXIS_POSITIVE,
                                    INFINITY)) == MT_ERROR_INVALID_ARGUMENT);
  /* Conflicts: bound source to another action or different axis threshold. */
  CHECK(mt_input_bind_action(in, MOVE_R, b_mouse) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(in, MOVE_L, b_axis_pos) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_action(
            in, MOVE_R,
            mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_X, MT_AXIS_POSITIVE,
                                    0.75f)) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_mouse(in, MT_MOUSE_BUTTON_LEFT, MOVE_R) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind_gamepad_axis(in, MT_GAMEPAD_AXIS_LEFT_X, MT_AXIS_POSITIVE,
                                   0.5f, MOVE_L) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_list_bindings(in, nullptr, 0) == 6U);

  /* Shared action across keyboard + mouse + gamepad button + axis events. */
  CHECK(mt_input_gamepad_connect(in, 1U) == MT_SUCCESS);
  CHECK(mt_input_push_mouse(
            nullptr, (MtMouseButtonEvent){1, MT_MOUSE_BUTTON_LEFT, true}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push_mouse(
            in, (MtMouseButtonEvent){1, MT_MOUSE_BUTTON_UNKNOWN, true}) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* Unbound mouse button succeeds as no-op. */
  CHECK(mt_input_push_mouse(in, (MtMouseButtonEvent){1, MT_MOUSE_BUTTON_RIGHT,
                                                     true}) == MT_SUCCESS);
  CHECK(mt_input_push_mouse(in, (MtMouseButtonEvent){2, MT_MOUSE_BUTTON_LEFT,
                                                     true}) == MT_SUCCESS);
  CHECK(mt_input_push_key(in, 3, MT_KEY_SPACE, true) == MT_SUCCESS);
  CHECK(mt_input_push_gamepad(
            in, (MtGamepadEvent){4, 1U, MT_PAD_SOUTH, true}) == MT_SUCCESS);
  /* Axis negative/invalid value rejections. */
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){5, 99U, MT_GAMEPAD_AXIS_LEFT_X, 0.8f}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){5, 1U, MT_GAMEPAD_AXIS_LEFT_X, NAN}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){5, 1U, MT_GAMEPAD_AXIS_LEFT_X, 1.5f}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){5, 1U, MT_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                     -0.1f}) == MT_ERROR_INVALID_ARGUMENT);
  /* Below threshold stays inactive, crossing >= 0.5 activates MOVE_R. */
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){5, 1U, MT_GAMEPAD_AXIS_LEFT_X, 0.49f}) ==
        MT_SUCCESS);
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){6, 1U, MT_GAMEPAD_AXIS_LEFT_X, 0.60f}) ==
        MT_SUCCESS);
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){7, 1U, MT_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                     0.80f}) == MT_SUCCESS);

  MtStep step = {0};
  CHECK(mt_input_step(in, 10, &step));
  CHECK(step.actions[FIRE].presses == 1U && step.actions[FIRE].held);
  CHECK(step.actions[MOVE_R].presses == 1U && step.actions[MOVE_R].held);
  CHECK(step.actions[MOVE_L].presses == 0U && !step.actions[MOVE_L].held);
  CHECK(step.actions[BOOST].presses == 1U && step.actions[BOOST].held);

  /* Direct polarity flip +0.60 -> -0.70 releases MOVE_R and presses MOVE_L. */
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){15, 1U, MT_GAMEPAD_AXIS_LEFT_X, -0.70f}) ==
        MT_SUCCESS);
  CHECK(mt_input_step(in, 20, &step));
  CHECK(!step.actions[MOVE_R].held && step.actions[MOVE_L].presses == 1U &&
        step.actions[MOVE_L].held);

  /* Disconnect releases held gamepad button AND active axes (MOVE_L & BOOST),
   * while FIRE remains held by keyboard + mouse. */
  CHECK(mt_input_gamepad_disconnect(
            in, (MtGamepadDisconnect){.device_id = 1U, .time_ns = 25U}) ==
        MT_SUCCESS);
  CHECK(mt_input_step(in, 30, &step));
  CHECK(step.actions[FIRE].held);
  CHECK(!step.actions[MOVE_L].held && !step.actions[BOOST].held);

  /* Rebind errors must not corrupt existing bindings. */
  CHECK(mt_input_unbind_action(in, empty) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_rebind_action(in, (MtActionRebind){b_mouse, empty, FIRE}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_rebind_action(in, (MtActionRebind){empty, empty, FIRE}) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* old_binding bound to wrong action (b_axis_pos is on MOVE_R, not FIRE). */
  CHECK(mt_input_rebind_action(
            in, (MtActionRebind){b_axis_pos,
                                 mt_binding_mouse(MT_MOUSE_BUTTON_X1), FIRE}) ==
        MT_ERROR_INVALID_ARGUMENT);
  /* old_binding not bound at all. */
  CHECK(mt_input_rebind_action(
            in, (MtActionRebind){mt_binding_key(MT_KEY_Q),
                                 mt_binding_mouse(MT_MOUSE_BUTTON_X1), FIRE}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_list_bindings(in, nullptr, 0) == 6U);

  /* Valid rebind: move held mouse left to mouse right + update axis threshold
   * in place + cross-device rebind (key -> gamepad button). */
  CHECK(
      mt_input_rebind_action(
          in, (MtActionRebind){b_mouse, mt_binding_mouse(MT_MOUSE_BUTTON_RIGHT),
                               FIRE}) == MT_SUCCESS);
  CHECK(mt_input_rebind_action(in, (MtActionRebind){b_axis_pos,
                                                    mt_binding_gamepad_axis(
                                                        MT_GAMEPAD_AXIS_LEFT_X,
                                                        MT_AXIS_POSITIVE, 0.8f),
                                                    MOVE_R}) == MT_SUCCESS);
  CHECK(mt_input_unbind_action(in, b_key) == MT_SUCCESS);
  CHECK(mt_input_step(in, 40, &step));
  /* Both held sources on FIRE (b_mouse and b_key) were replaced/unbound. */
  CHECK(!step.actions[FIRE].held);

  /* Verify updated axis threshold 0.8f ignores 0.7f and triggers at 0.85f. */
  CHECK(mt_input_gamepad_connect(in, 2U) == MT_SUCCESS);
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){42, 2U, MT_GAMEPAD_AXIS_LEFT_X, 0.70f}) ==
        MT_SUCCESS);
  CHECK(mt_input_step(in, 50, &step));
  CHECK(!step.actions[MOVE_R].held && step.actions[MOVE_R].presses == 0U);
  CHECK(mt_input_push_gamepad_axis(
            in, (MtGamepadAxisEvent){52, 2U, MT_GAMEPAD_AXIS_LEFT_X, 0.85f}) ==
        MT_SUCCESS);
  CHECK(mt_input_step(in, 60, &step));
  CHECK(step.actions[MOVE_R].held && step.actions[MOVE_R].presses == 1U);

  /* List all multi-device bindings and verify exact reload into fresh mapper.
   */
  MtActionBinding listed[MT_BINDINGS];
  const size_t n_listed = mt_input_list_bindings(in, listed, MT_BINDINGS);
  CHECK(n_listed == 5U);
  MtInput *copy = nullptr;
  CHECK(mt_input_create(10, &copy) == MT_SUCCESS);
  for (size_t i = 0; i < n_listed; ++i)
    CHECK(mt_input_bind_action(copy, listed[i].action, listed[i].binding) ==
          MT_SUCCESS);
  CHECK(mt_input_list_bindings(copy, nullptr, 0) == n_listed);
  mt_input_destroy(copy);

  /* Capacity limit (MT_BINDINGS == 64): add fails with OOM, in-place rebind
   * succeeds cleanly without losing bindings. */
  size_t cur = mt_input_list_bindings(in, nullptr, 0);
  for (uint32_t sc = (uint32_t)MT_KEY_A; cur < MT_BINDINGS; ++sc) {
    const MtKey k = mt_key_from_scancode(sc);
    if (k == MT_KEY_UNKNOWN)
      continue;
    if (mt_input_bind_action(in, 5U, mt_binding_key(k)) == MT_SUCCESS)
      ++cur;
  }
  CHECK(mt_input_list_bindings(in, nullptr, 0) == MT_BINDINGS);
  CHECK(mt_input_bind_action(in, 6U, mt_binding_key(MT_KEY_F12)) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(mt_input_rebind_action(
            in, (MtActionRebind){empty, mt_binding_key(MT_KEY_F12), 6U}) ==
        MT_ERROR_OUT_OF_MEMORY);
  /* In-place replace at full capacity succeeds. */
  CHECK(mt_input_rebind_action(
            in, (MtActionRebind){mt_binding_mouse(MT_MOUSE_BUTTON_RIGHT),
                                 mt_binding_key(MT_KEY_F12), FIRE}) ==
        MT_SUCCESS);
  CHECK(mt_input_list_bindings(in, nullptr, 0) == MT_BINDINGS);
  mt_input_destroy(in);
}

int main(void) {
  MtInput *input = make_input();
  CHECK(mt_input_create(0, &input) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind(input, SPACE, JUMP + 1) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_bind(input, ENTER, MT_ACTIONS) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_push(input, (MtKeyEvent){3, SPACE, true}) == MT_SUCCESS);
  CHECK(mt_input_push(input, (MtKeyEvent){2, ENTER, true}) ==
        MT_ERROR_INVALID_ARGUMENT);
  MtStep step = {.end_ns = 99};
  CHECK(!mt_input_step(input, 9, &step) && step.end_ns == 99);
  for (unsigned i = 0; i < 3; ++i) {
    CHECK(mt_input_step(input, 30, &step));
    CHECK(step.actions[JUMP].presses == (i == 0));
    CHECK(step.actions[JUMP].held);
  }
  CHECK(!mt_input_step(input, 30, &step));
  for (unsigned i = 0; i < MT_INPUT_EVENTS; ++i)
    CHECK(mt_input_push(input, (MtKeyEvent){31, SPACE, i % 2 != 0}) ==
          MT_SUCCESS);
  CHECK(mt_input_push(input, (MtKeyEvent){31, ENTER, false}) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(mt_input_step(input, 40, &step));
  CHECK(step.actions[JUMP].presses == MT_INPUT_EVENTS / 2);
  mt_input_destroy(input);

  MtStep fast[10], slow[10];
  replay(4, fast);
  replay(33, slow);
  const unsigned presses[] = {1, 1, 0, 0, 2, 0, 0, 0, 0, 0};
  const bool held[] = {false, true,  true,  false, true,
                       true,  false, false, false, false};
  for (unsigned i = 0; i < 10; ++i) {
    CHECK(fast[i].end_ns == slow[i].end_ns &&
          fast[i].end_ns == (i + 1) * UINT64_C(10));
    CHECK(fast[i].actions[JUMP].presses == presses[i]);
    CHECK(slow[i].actions[JUMP].presses == presses[i]);
    CHECK(fast[i].actions[JUMP].held == held[i]);
    CHECK(slow[i].actions[JUMP].held == held[i]);
  }

  /* 09.03: rebind, unbind, cakismali devir, tam kapasite ve geri yukleme. */
  MtInput *rb = NULL;
  CHECK(mt_input_create(10, &rb) == MT_SUCCESS);
  CHECK(mt_input_bind(rb, SPACE, JUMP) == MT_SUCCESS);
  CHECK(mt_input_bind(rb, ENTER, 1U) == MT_SUCCESS);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){0U, 0U, JUMP}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){SPACE, 0x80000001U, JUMP}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){SPACE, 50U, MT_ACTIONS}) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_unbind(rb, 0U) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_unbind(rb, 0x80000001U) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_input_unbind(rb, 999U) == MT_SUCCESS);

  /* Basili tus baska eyleme devredilirken held sayaci takili kalmamali. */
  CHECK(mt_input_push(rb, (MtKeyEvent){1, SPACE, true}) == MT_SUCCESS);
  CHECK(mt_input_push(rb, (MtKeyEvent){2, ENTER, true}) == MT_SUCCESS);
  CHECK(mt_input_step(rb, 10, &step));
  CHECK(step.actions[JUMP].held && step.actions[1U].held);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){SPACE, ENTER, JUMP}) == MT_SUCCESS);
  CHECK(mt_input_step(rb, 20, &step));
  CHECK(!step.actions[JUMP].held && !step.actions[1U].held);
  CHECK(mt_input_push(rb, (MtKeyEvent){21, ENTER, true}) == MT_SUCCESS);
  CHECK(mt_input_step(rb, 30, &step));
  CHECK(step.actions[JUMP].held && step.actions[JUMP].presses == 1U &&
        !step.actions[1U].held);

  /* Tam kapasite (64) doluyken yeni tus reddedilir, yerinde rebind gecer. */
  for (unsigned k = 100U; k < 100U + (MT_BINDINGS - 1U); ++k)
    CHECK(mt_input_bind(rb, k, 2U) == MT_SUCCESS);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){0U, 500U, 3U}) ==
        MT_ERROR_OUT_OF_MEMORY);
  CHECK(mt_input_get_bindings(rb, NULL, 0) == MT_BINDINGS);
  CHECK(mt_input_rebind(rb, (MtKeyRebind){ENTER, 500U, JUMP}) == MT_SUCCESS);
  MtKeyBinding saved[MT_BINDINGS];
  const size_t nsaved = mt_input_get_bindings(rb, saved, MT_BINDINGS);
  CHECK(nsaved == MT_BINDINGS);
  mt_input_destroy(rb);

  /* Baglari yeni MtInput ornegine yukle; eski tus etkisiz, yeni tus etkin. */
  MtInput *reloaded = NULL;
  CHECK(mt_input_create(10, &reloaded) == MT_SUCCESS);
  for (size_t i = 0; i < nsaved; ++i)
    CHECK(mt_input_bind(reloaded, saved[i].key, saved[i].action) == MT_SUCCESS);
  CHECK(mt_input_push(reloaded, (MtKeyEvent){1, ENTER, true}) == MT_SUCCESS);
  CHECK(mt_input_step(reloaded, 10, &step));
  CHECK(!step.actions[JUMP].held && step.actions[JUMP].presses == 0U);
  CHECK(mt_input_push(reloaded, (MtKeyEvent){11, 500U, true}) == MT_SUCCESS);
  CHECK(mt_input_step(reloaded, 20, &step));
  CHECK(step.actions[JUMP].held && step.actions[JUMP].presses == 1U);
  CHECK(mt_input_unbind(reloaded, 500U) == MT_SUCCESS);
  CHECK(mt_input_step(reloaded, 30, &step));
  CHECK(!step.actions[JUMP].held);
  mt_input_destroy(reloaded);
  check_mt_key_roundtrip_and_bounds();
  check_multidevice_bindings_and_errors();
  return 0;
}
