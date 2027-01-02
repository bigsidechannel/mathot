/** @file window_repeat.c
 * @brief Tek SDL kuyruğunda tuş tekrarı, genişletilmiş olaylar ve sınır
 * davranışı.
 */
#include "../src/platform/window.h"
#include "check.h"
#include <math.h>
#include <mathot/input.h>
#include <string.h>

static_assert(MT_EVENT_CLOSE == 0, "MT_EVENT_CLOSE ABI value frozen");
static_assert(MT_EVENT_RESIZE == 1, "MT_EVENT_RESIZE ABI value frozen");
static_assert(MT_EVENT_MINIMIZE == 2, "MT_EVENT_MINIMIZE ABI value frozen");
static_assert(MT_EVENT_RESTORE == 3, "MT_EVENT_RESTORE ABI value frozen");
static_assert(MT_EVENT_KEY_DOWN == 4, "MT_EVENT_KEY_DOWN ABI value frozen");
static_assert(MT_EVENT_KEY_UP == 5, "MT_EVENT_KEY_UP ABI value frozen");

enum { MOVE, ACCEPT };
static const uint64_t interval_ns = 10000000;

static void push(SDL_WindowID id, SDL_Scancode key, unsigned ms, bool down,
                 bool repeat) {
  SDL_Event event = {
      .key = {.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP,
              .timestamp = (uint64_t)ms * 1000000,
              .windowID = id,
              .scancode = key,
              .down = down,
              .repeat = repeat}};
  CHECK(SDL_PushEvent(&event));
}

static void replay(MtWindow *window, SDL_Scancode key, bool include_repeats) {
  const unsigned action =
      key == SDL_SCANCODE_SPACE || key == SDL_SCANCODE_RETURN ? ACCEPT : MOVE;
  MtInput *input = NULL;
  CHECK(mt_input_create(interval_ns, &input) == MT_SUCCESS);
  CHECK(mt_input_bind(input, key, action) == MT_SUCCESS);
  // Yabancı pencere ve geçersiz tarama kodu her iki yolda da süzülmeli.
  push(window->id + 1, key, 1, true, true);
  push(window->id, SDL_SCANCODE_UNKNOWN, 1, true, false);
  push(window->id, key, 2, true, false);
  for (unsigned i = 1; i <= 3; ++i)
    push(window->id, key, 2 + i * 10, true, true);
  push(window->id, key, 42, false, false);
  MtEvent event = {.key = 999};
  bool repeat = true;
  CHECK(!mt_window_poll_with_repeat(NULL, &event, &repeat));
  CHECK(!mt_window_poll_with_repeat(window, NULL, &repeat));
  CHECK(event.key == 999 && repeat);

  unsigned received = 0, repeats = 0;
  while (include_repeats ? mt_window_poll_with_repeat(window, &event, &repeat)
                         : mt_window_poll(window, &event)) {
    CHECK(event.key == (uint32_t)key);
    const unsigned index = !include_repeats && received ? 4 : received;
    CHECK(index < 5 && event.time_ns == (2 + index * 10) * 1000000ULL);
    CHECK(event.type == (index < 4 ? MT_EVENT_KEY_DOWN : MT_EVENT_KEY_UP));
    if (include_repeats) {
      CHECK(repeat == (index > 0 && index < 4));
      repeats += repeat;
    }
    // Tekrarlanan basışlar iletilse bile fizik yeni bir basış görmemeli.
    CHECK(mt_input_push(input, (MtKeyEvent){event.time_ns, event.key,
                                            event.type == MT_EVENT_KEY_DOWN}) ==
          MT_SUCCESS);
    ++received;
  }
  CHECK(received == (include_repeats ? 5 : 2));
  CHECK(repeats == (include_repeats ? 3 : 0));
  CHECK(event.type == MT_EVENT_KEY_UP && (!include_repeats || !repeat));
  MtStep step;
  CHECK(!mt_input_step(input, interval_ns - 1, &step));
  for (unsigned i = 0; i < 5; ++i) {
    CHECK(mt_input_step(input, 5 * interval_ns, &step));
    CHECK(step.actions[action].presses == (i == 0 ? 1 : 0));
    CHECK(step.actions[action].held == (i < 4));
  }
  CHECK(!mt_input_step(input, 5 * interval_ns, &step));
  mt_input_destroy(input);
}

static void push_window_event(SDL_WindowID id, SDL_EventType type) {
  SDL_Event event = {.window = {.type = type, .windowID = id}};
  CHECK(SDL_PushEvent(&event));
}

static void check_window_state_events(MtWindow *window) {
  CHECK(mt_window_minimize(NULL, true) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_minimize(window, true) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(!mt_window_minimized(NULL));
  CHECK(!mt_window_minimized(window));
  CHECK(mt_window_set_text_input(NULL, true) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_set_text_input(window, true) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(!mt_window_text_input_active(NULL));
  CHECK(!mt_window_text_input_active(window));

  // Yabancı pencerenin küçültme/geri açma olayları yok sayılmalı.
  push_window_event(window->id + 1, SDL_EVENT_WINDOW_MINIMIZED);
  push_window_event(window->id + 1, SDL_EVENT_WINDOW_RESTORED);
  MtEvent event;
  CHECK(!mt_window_poll(window, &event));

  // Ara sahte olaylar süzülürken gerçek olay sırası korunmalı.
  window->suppress_restore = 1;
  window->suppress_minimize = 1;
  push_window_event(window->id, SDL_EVENT_WINDOW_MINIMIZED);
  push_window_event(window->id, SDL_EVENT_WINDOW_RESTORED);
  push_window_event(window->id, SDL_EVENT_WINDOW_MINIMIZED);
  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_MINIMIZE);
  CHECK(window->suppress_restore == 0);
  CHECK(window->suppress_minimize == 0);
  CHECK(!mt_window_poll(window, &event));

  push_window_event(window->id, SDL_EVENT_WINDOW_RESTORED);
  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_RESTORE);
  CHECK(!mt_window_poll(window, &event));
}

static void check_mouse_events(MtWindow *window) {
  // Foreign window and non-finite coordinates must be filtered out.
  SDL_Event bad_move_win = {.motion = {.type = SDL_EVENT_MOUSE_MOTION,
                                       .timestamp = 100,
                                       .windowID = window->id + 1,
                                       .x = 12.0f,
                                       .y = 34.0f}};
  SDL_Event bad_move_nan = {.motion = {.type = SDL_EVENT_MOUSE_MOTION,
                                       .timestamp = 101,
                                       .windowID = window->id,
                                       .x = NAN,
                                       .y = 5.0f}};
  SDL_Event good_move = {.motion = {.type = SDL_EVENT_MOUSE_MOTION,
                                    .timestamp = 102,
                                    .windowID = window->id,
                                    .state = SDL_BUTTON_LMASK |
                                             SDL_BUTTON_RMASK |
                                             SDL_BUTTON_X2MASK | (1U << 20),
                                    .x = 120.5f,
                                    .y = 64.25f,
                                    .xrel = -3.5f,
                                    .yrel = 7.0f}};
  CHECK(SDL_PushEvent(&bad_move_win));
  CHECK(SDL_PushEvent(&bad_move_nan));
  CHECK(SDL_PushEvent(&good_move));

  MtEvent event = {.key = 777};
  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_MOUSE_MOVE);
  CHECK(event.time_ns == 102);
  CHECK(event.mouse_x == 120.5f && event.mouse_y == 64.25f);
  CHECK(event.mouse_dx == -3.5f && event.mouse_dy == 7.0f);
  const uint32_t expected_mask = (1U << (MT_MOUSE_BUTTON_LEFT - 1)) |
                                 (1U << (MT_MOUSE_BUTTON_RIGHT - 1)) |
                                 (1U << (MT_MOUSE_BUTTON_X2 - 1));
  CHECK(event.mouse_buttons == expected_mask);
  CHECK(event.key == 0 && event.mouse_button == MT_MOUSE_BUTTON_UNKNOWN &&
        event.text[0] == '\0');
  CHECK(!mt_window_poll(window, &event));

  // Mouse button positive & negative paths.
  SDL_Event bad_btn_win = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN,
                                      .timestamp = 200,
                                      .windowID = window->id + 1,
                                      .button = SDL_BUTTON_LEFT,
                                      .down = true,
                                      .clicks = 1,
                                      .x = 10.0f,
                                      .y = 20.0f}};
  SDL_Event bad_btn_id = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN,
                                     .timestamp = 201,
                                     .windowID = window->id,
                                     .button = 99,
                                     .down = true,
                                     .clicks = 1,
                                     .x = 10.0f,
                                     .y = 20.0f}};
  SDL_Event bad_btn_inf = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_UP,
                                      .timestamp = 202,
                                      .windowID = window->id,
                                      .button = SDL_BUTTON_LEFT,
                                      .down = false,
                                      .clicks = 1,
                                      .x = INFINITY,
                                      .y = 20.0f}};
  CHECK(SDL_PushEvent(&bad_btn_win));
  CHECK(SDL_PushEvent(&bad_btn_id));
  CHECK(SDL_PushEvent(&bad_btn_inf));

  static const struct {
    Uint8 sdl;
    MtMouseButton mt;
  } mouse_buttons[] = {
      {SDL_BUTTON_LEFT, MT_MOUSE_BUTTON_LEFT},
      {SDL_BUTTON_MIDDLE, MT_MOUSE_BUTTON_MIDDLE},
      {SDL_BUTTON_RIGHT, MT_MOUSE_BUTTON_RIGHT},
      {SDL_BUTTON_X1, MT_MOUSE_BUTTON_X1},
      {SDL_BUTTON_X2, MT_MOUSE_BUTTON_X2},
  };
  for (size_t i = 0; i < sizeof(mouse_buttons) / sizeof(mouse_buttons[0]);
       ++i) {
    SDL_Event down = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_DOWN,
                                 .timestamp = 210 + i * 2,
                                 .windowID = window->id,
                                 .button = mouse_buttons[i].sdl,
                                 .down = true,
                                 .clicks = 2,
                                 .x = (float)(10 + i),
                                 .y = (float)(20 + i)}};
    SDL_Event up = {.button = {.type = SDL_EVENT_MOUSE_BUTTON_UP,
                               .timestamp = 211 + i * 2,
                               .windowID = window->id,
                               .button = mouse_buttons[i].sdl,
                               .down = false,
                               .clicks = 1,
                               .x = (float)(10 + i),
                               .y = (float)(20 + i)}};
    CHECK(SDL_PushEvent(&down));
    CHECK(SDL_PushEvent(&up));
  }
  for (size_t i = 0; i < sizeof(mouse_buttons) / sizeof(mouse_buttons[0]);
       ++i) {
    CHECK(mt_window_poll(window, &event));
    CHECK(event.type == MT_EVENT_MOUSE_BUTTON_DOWN);
    CHECK(event.mouse_button == mouse_buttons[i].mt);
    CHECK(event.clicks == 2);
    CHECK(event.mouse_x == (float)(10 + i) && event.mouse_y == (float)(20 + i));
    CHECK(mt_window_poll(window, &event));
    CHECK(event.type == MT_EVENT_MOUSE_BUTTON_UP);
    CHECK(event.mouse_button == mouse_buttons[i].mt);
    CHECK(event.clicks == 1);
  }
  CHECK(!mt_window_poll(window, &event));

  // Mouse wheel normal, flipped, and invalid inputs.
  SDL_Event bad_wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL,
                                   .timestamp = 300,
                                   .windowID = window->id,
                                   .x = NAN,
                                   .y = 1.0f}};
  SDL_Event wheel_norm = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL,
                                    .timestamp = 301,
                                    .windowID = window->id,
                                    .x = 1.5f,
                                    .y = -2.0f,
                                    .direction = SDL_MOUSEWHEEL_NORMAL,
                                    .mouse_x = 50.0f,
                                    .mouse_y = 60.0f}};
  SDL_Event wheel_flip = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL,
                                    .timestamp = 302,
                                    .windowID = window->id,
                                    .x = 1.5f,
                                    .y = -2.0f,
                                    .direction = SDL_MOUSEWHEEL_FLIPPED,
                                    .mouse_x = 70.0f,
                                    .mouse_y = 80.0f}};
  CHECK(SDL_PushEvent(&bad_wheel));
  CHECK(SDL_PushEvent(&wheel_norm));
  CHECK(SDL_PushEvent(&wheel_flip));

  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_MOUSE_WHEEL && event.wheel_x == 1.5f &&
        event.wheel_y == -2.0f && event.mouse_x == 50.0f &&
        event.mouse_y == 60.0f);
  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_MOUSE_WHEEL && event.wheel_x == -1.5f &&
        event.wheel_y == 2.0f && event.mouse_x == 70.0f &&
        event.mouse_y == 80.0f);
  CHECK(!mt_window_poll(window, &event));
}

static void check_text_input_events(MtWindow *window) {
  static const char utf8_sample[] = "Mathot \xC5\x9E"
                                    "eker \xE2\x82\xAC";
  char long_utf8[80];
  for (size_t i = 0; i < 62; ++i)
    long_utf8[i] = 'a';
  /* Place a 3-byte UTF-8 euro sign starting at offset 62 (bytes 62, 63, 64),
   * crossing the 63-byte payload boundary of MT_EVENT_TEXT_MAX == 64. */
  long_utf8[62] = '\xE2';
  long_utf8[63] = '\x82';
  long_utf8[64] = '\xAC';
  long_utf8[65] = '\0';

  SDL_Event bad_win = {.text = {.type = SDL_EVENT_TEXT_INPUT,
                                .timestamp = 400,
                                .windowID = window->id + 1,
                                .text = utf8_sample}};
  SDL_Event bad_null = {.text = {.type = SDL_EVENT_TEXT_INPUT,
                                 .timestamp = 401,
                                 .windowID = window->id,
                                 .text = nullptr}};
  SDL_Event bad_empty = {.text = {.type = SDL_EVENT_TEXT_INPUT,
                                  .timestamp = 402,
                                  .windowID = window->id,
                                  .text = ""}};
  SDL_Event good_utf8 = {.text = {.type = SDL_EVENT_TEXT_INPUT,
                                  .timestamp = 403,
                                  .windowID = window->id,
                                  .text = utf8_sample}};
  SDL_Event trunc_utf8 = {.text = {.type = SDL_EVENT_TEXT_INPUT,
                                   .timestamp = 404,
                                   .windowID = window->id,
                                   .text = long_utf8}};
  CHECK(SDL_PushEvent(&bad_win));
  CHECK(SDL_PushEvent(&bad_null));
  CHECK(SDL_PushEvent(&bad_empty));
  CHECK(SDL_PushEvent(&good_utf8));
  CHECK(SDL_PushEvent(&trunc_utf8));

  MtEvent event;
  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_TEXT_INPUT && event.time_ns == 403);
  CHECK(strcmp(event.text, utf8_sample) == 0);
  CHECK(event.key == 0 && event.gamepad_id == 0);

  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_TEXT_INPUT && event.time_ns == 404);
  CHECK(strlen(event.text) == 62);
  for (size_t i = 0; i < 62; ++i)
    CHECK(event.text[i] == 'a');
  CHECK(event.text[62] == '\0');
  CHECK(!mt_window_poll(window, &event));
}

static void check_gamepad_events(MtWindow *window) {
  // Invalid device id 0, unknown button, and unknown axis must be ignored.
  SDL_Event bad_add = {.gdevice = {.type = SDL_EVENT_GAMEPAD_ADDED,
                                   .timestamp = 500,
                                   .which = 0}};
  SDL_Event bad_btn = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                                   .timestamp = 501,
                                   .which = 11,
                                   .button = SDL_GAMEPAD_BUTTON_MISC1,
                                   .down = true}};
  SDL_Event bad_axis = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION,
                                  .timestamp = 502,
                                  .which = 11,
                                  .axis = SDL_GAMEPAD_AXIS_COUNT,
                                  .value = 1000}};
  SDL_Event add_ev = {.gdevice = {.type = SDL_EVENT_GAMEPAD_ADDED,
                                  .timestamp = 503,
                                  .which = 11}};
  SDL_Event btn_down = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                                    .timestamp = 504,
                                    .which = 11,
                                    .button = SDL_GAMEPAD_BUTTON_SOUTH,
                                    .down = true}};
  SDL_Event btn_up = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_UP,
                                  .timestamp = 505,
                                  .which = 11,
                                  .button = SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
                                  .down = false}};
  SDL_Event axis_min = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION,
                                  .timestamp = 506,
                                  .which = 11,
                                  .axis = SDL_GAMEPAD_AXIS_LEFTX,
                                  .value = -32768}};
  SDL_Event axis_trig = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION,
                                   .timestamp = 507,
                                   .which = 11,
                                   .axis = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                   .value = 32767}};
  SDL_Event axis_trig_neg = {.gaxis = {.type = SDL_EVENT_GAMEPAD_AXIS_MOTION,
                                       .timestamp = 508,
                                       .which = 11,
                                       .axis = SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
                                       .value = -1000}};
  SDL_Event rem_ev = {.gdevice = {.type = SDL_EVENT_GAMEPAD_REMOVED,
                                  .timestamp = 509,
                                  .which = 11}};
  CHECK(SDL_PushEvent(&bad_add));
  CHECK(SDL_PushEvent(&bad_btn));
  CHECK(SDL_PushEvent(&bad_axis));
  CHECK(SDL_PushEvent(&add_ev));
  CHECK(SDL_PushEvent(&btn_down));
  CHECK(SDL_PushEvent(&btn_up));
  CHECK(SDL_PushEvent(&axis_min));
  CHECK(SDL_PushEvent(&axis_trig));
  CHECK(SDL_PushEvent(&axis_trig_neg));
  CHECK(SDL_PushEvent(&rem_ev));

  MtInput *input = nullptr;
  CHECK(mt_input_create(interval_ns, &input) == MT_SUCCESS);
  CHECK(mt_input_bind_gamepad(input, MT_PAD_SOUTH, ACCEPT) == MT_SUCCESS);

  MtEvent event;
  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_GAMEPAD_CONNECTED && event.gamepad_id == 11 &&
        (int)event.gamepad_button == 0 &&
        event.gamepad_axis == MT_GAMEPAD_AXIS_UNKNOWN);
  CHECK(mt_input_gamepad_connect(input, event.gamepad_id) == MT_SUCCESS);

  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_GAMEPAD_BUTTON_DOWN && event.gamepad_id == 11 &&
        event.gamepad_button == MT_PAD_SOUTH);
  CHECK(mt_input_push_gamepad(input,
                              (MtGamepadEvent){.time_ns = event.time_ns,
                                               .device_id = event.gamepad_id,
                                               .button = event.gamepad_button,
                                               .down = true}) == MT_SUCCESS);

  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_GAMEPAD_BUTTON_UP && event.gamepad_id == 11 &&
        event.gamepad_button == MT_PAD_DPAD_RIGHT);

  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_GAMEPAD_AXIS && event.gamepad_id == 11 &&
        event.gamepad_axis == MT_GAMEPAD_AXIS_LEFT_X &&
        fabsf(event.axis_value + 1.0f) < 1e-6f);

  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_GAMEPAD_AXIS && event.gamepad_id == 11 &&
        event.gamepad_axis == MT_GAMEPAD_AXIS_RIGHT_TRIGGER &&
        fabsf(event.axis_value - 1.0f) < 1e-6f);

  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_GAMEPAD_AXIS && event.gamepad_id == 11 &&
        event.gamepad_axis == MT_GAMEPAD_AXIS_LEFT_TRIGGER &&
        event.axis_value == 0.0f);

  CHECK(mt_window_poll(window, &event));
  CHECK(event.type == MT_EVENT_GAMEPAD_DISCONNECTED && event.gamepad_id == 11);
  CHECK(mt_input_gamepad_disconnect(
            input, (MtGamepadDisconnect){.device_id = event.gamepad_id,
                                         .time_ns = event.time_ns}) ==
        MT_SUCCESS);
  CHECK(!mt_window_poll(window, &event));
  mt_input_destroy(input);
}

static void check_unknown_and_overflow(MtWindow *window) {
  // Unknown / unsupported SDL event types must be skipped without mutating out.
  const Uint32 unknown_types[] = {SDL_EVENT_USER,         SDL_EVENT_USER + 77U,
                                  SDL_EVENT_FINGER_DOWN,  SDL_EVENT_DROP_FILE,
                                  SDL_EVENT_WINDOW_SHOWN, 0x7FFFU};
  for (size_t i = 0; i < sizeof(unknown_types) / sizeof(unknown_types[0]);
       ++i) {
    SDL_Event ev = {.common = {.type = unknown_types[i], .timestamp = 600 + i}};
    (void)SDL_PushEvent(&ev);
  }
  MtEvent sentinel = {.type = MT_EVENT_KEY_UP, .key = 12345};
  CHECK(!mt_window_poll(window, &sentinel));
  CHECK(sentinel.type == MT_EVENT_KEY_UP && sentinel.key == 12345);

  // Queue overflow: exceed SDL's 65535 queued event cap and ensure safe drain
  // and full recovery with no crash, UB, or stuck queue.
  unsigned pushed_valid = 0;
  bool overflow_hit = false;
  for (unsigned i = 0; i < 70000U; ++i) {
    SDL_Event ev = {0};
    if ((i & 3U) == 0U) {
      ev.common.type = SDL_EVENT_USER;
      ev.common.timestamp = 1000 + i;
    } else {
      ev.motion.type = SDL_EVENT_MOUSE_MOTION;
      ev.motion.timestamp = 1000 + i;
      ev.motion.windowID = window->id;
      ev.motion.x = (float)(i & 255U);
      ev.motion.y = 1.0f;
    }
    if (SDL_PushEvent(&ev)) {
      if ((i & 3U) != 0U)
        ++pushed_valid;
    } else {
      overflow_hit = true;
    }
  }
  CHECK(overflow_hit);
  CHECK(pushed_valid > 0);
  unsigned drained = 0;
  MtEvent ev = {0};
  while (mt_window_poll(window, &ev)) {
    CHECK(ev.type == MT_EVENT_MOUSE_MOVE);
    ++drained;
  }
  CHECK(drained == pushed_valid);

  // Queue must accept and deliver new events cleanly after overflow recovery.
  SDL_Event quit = {.common = {.type = SDL_EVENT_QUIT, .timestamp = 999999}};
  CHECK(SDL_PushEvent(&quit));
  CHECK(mt_window_poll(window, &ev));
  CHECK(ev.type == MT_EVENT_CLOSE && ev.time_ns == 999999);
  CHECK(!mt_window_poll(window, &ev));
}

static void check_window_config_validation(void) {
  /* Zero-initialized legacy config must preserve old defaults. */
  const MtWindowConfig legacy = {
      .title = "legacy", .width = 640, .height = 480};
  CHECK(!legacy.fullscreen);
  CHECK(legacy.vsync == MT_VSYNC_DEFAULT);
  CHECK(!legacy.high_dpi);
  CHECK(legacy.min_width == 0 && legacy.min_height == 0);
  CHECK(legacy.icon.width == 0U && legacy.icon.height == 0U &&
        legacy.icon.rgba == nullptr);

  /* Null getters must stay safe. */
  CHECK(!mt_window_fullscreen(nullptr));
  CHECK(!mt_window_high_dpi(nullptr));
  CHECK(mt_window_vsync(nullptr) == MT_VSYNC_DEFAULT);

  MtWindow *sentinel = (MtWindow *)(uintptr_t)0x1234U;
  MtWindow *out = sentinel;
  uint8_t icon_px[16] = {255, 0, 0,   255, 0,   255, 0,   255,
                         0,   0, 255, 255, 255, 255, 255, 255};

  /* NULL out or title, non-positive size. */
  CHECK(mt_window_create(legacy, nullptr) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_create(
            (MtWindowConfig){.title = nullptr, .width = 320, .height = 240},
            &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel);
  CHECK(mt_window_create(
            (MtWindowConfig){.title = "bad", .width = 0, .height = 240},
            &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_create(
            (MtWindowConfig){.title = "bad", .width = 320, .height = -10},
            &out) == MT_ERROR_INVALID_ARGUMENT);

  /* Invalid minimum dimensions (negative or larger than initial size). */
  CHECK(mt_window_create((MtWindowConfig){.title = "bad_min",
                                          .width = 320,
                                          .height = 240,
                                          .min_width = -1},
                         &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_create((MtWindowConfig){.title = "bad_min",
                                          .width = 320,
                                          .height = 240,
                                          .min_height = -5},
                         &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_create((MtWindowConfig){.title = "bad_min",
                                          .width = 320,
                                          .height = 240,
                                          .min_width = 400},
                         &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_create((MtWindowConfig){.title = "bad_min",
                                          .width = 320,
                                          .height = 240,
                                          .min_height = 300},
                         &out) == MT_ERROR_INVALID_ARGUMENT);

  /* Corrupt / incomplete / oversized window icons. */
  CHECK(
      mt_window_create(
          (MtWindowConfig){.title = "bad_icon",
                           .width = 320,
                           .height = 240,
                           .icon = {.width = 2, .height = 2, .rgba = nullptr}},
          &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(
      mt_window_create(
          (MtWindowConfig){.title = "bad_icon",
                           .width = 320,
                           .height = 240,
                           .icon = {.width = 0, .height = 2, .rgba = icon_px}},
          &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(
      mt_window_create(
          (MtWindowConfig){.title = "bad_icon",
                           .width = 320,
                           .height = 240,
                           .icon = {.width = 2, .height = 0, .rgba = icon_px}},
          &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(
      mt_window_create(
          (MtWindowConfig){.title = "bad_icon",
                           .width = 320,
                           .height = 240,
                           .icon = {.width = 0, .height = 0, .rgba = icon_px}},
          &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_create(
            (MtWindowConfig){
                .title = "bad_icon",
                .width = 320,
                .height = 240,
                .icon = {.width = 2048, .height = 2, .rgba = icon_px}},
            &out) == MT_ERROR_INVALID_ARGUMENT);

  /* Invalid VSync mode enum values. */
  CHECK(mt_window_create(
            (MtWindowConfig){
                .title = "bad_vsync",
                .width = 320,
                .height = 240,
                // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
                .vsync = (MtVsyncMode)-1},
            &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_window_create(
            (MtWindowConfig){
                .title = "bad_vsync",
                .width = 320,
                .height = 240,
                // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
                .vsync = (MtVsyncMode)99},
            &out) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(out == sentinel);
}

static void check_mt_key_sdl_roundtrip(void) {
  static_assert((uint32_t)MT_KEY_UNKNOWN == (uint32_t)SDL_SCANCODE_UNKNOWN,
                "MT_KEY_UNKNOWN matches SDL_SCANCODE_UNKNOWN");
  static_assert((uint32_t)MT_KEY_COUNT == (uint32_t)SDL_SCANCODE_COUNT,
                "MT_KEY_COUNT matches SDL_SCANCODE_COUNT");

  static const struct {
    SDL_Scancode sdl;
    MtKey mt;
  } pairs[] = {
      {SDL_SCANCODE_A, MT_KEY_A},
      {SDL_SCANCODE_Z, MT_KEY_Z},
      {SDL_SCANCODE_1, MT_KEY_1},
      {SDL_SCANCODE_0, MT_KEY_0},
      {SDL_SCANCODE_RETURN, MT_KEY_RETURN},
      {SDL_SCANCODE_ESCAPE, MT_KEY_ESCAPE},
      {SDL_SCANCODE_BACKSPACE, MT_KEY_BACKSPACE},
      {SDL_SCANCODE_TAB, MT_KEY_TAB},
      {SDL_SCANCODE_SPACE, MT_KEY_SPACE},
      {SDL_SCANCODE_MINUS, MT_KEY_MINUS},
      {SDL_SCANCODE_EQUALS, MT_KEY_EQUALS},
      {SDL_SCANCODE_LEFTBRACKET, MT_KEY_LEFT_BRACKET},
      {SDL_SCANCODE_RIGHTBRACKET, MT_KEY_RIGHT_BRACKET},
      {SDL_SCANCODE_BACKSLASH, MT_KEY_BACKSLASH},
      {SDL_SCANCODE_NONUSHASH, MT_KEY_NON_US_HASH},
      {SDL_SCANCODE_SEMICOLON, MT_KEY_SEMICOLON},
      {SDL_SCANCODE_APOSTROPHE, MT_KEY_APOSTROPHE},
      {SDL_SCANCODE_GRAVE, MT_KEY_GRAVE},
      {SDL_SCANCODE_COMMA, MT_KEY_COMMA},
      {SDL_SCANCODE_PERIOD, MT_KEY_PERIOD},
      {SDL_SCANCODE_SLASH, MT_KEY_SLASH},
      {SDL_SCANCODE_CAPSLOCK, MT_KEY_CAPS_LOCK},
      {SDL_SCANCODE_F1, MT_KEY_F1},
      {SDL_SCANCODE_F12, MT_KEY_F12},
      {SDL_SCANCODE_PRINTSCREEN, MT_KEY_PRINT_SCREEN},
      {SDL_SCANCODE_SCROLLLOCK, MT_KEY_SCROLL_LOCK},
      {SDL_SCANCODE_PAUSE, MT_KEY_PAUSE},
      {SDL_SCANCODE_INSERT, MT_KEY_INSERT},
      {SDL_SCANCODE_HOME, MT_KEY_HOME},
      {SDL_SCANCODE_PAGEUP, MT_KEY_PAGE_UP},
      {SDL_SCANCODE_DELETE, MT_KEY_DELETE},
      {SDL_SCANCODE_END, MT_KEY_END},
      {SDL_SCANCODE_PAGEDOWN, MT_KEY_PAGE_DOWN},
      {SDL_SCANCODE_RIGHT, MT_KEY_RIGHT},
      {SDL_SCANCODE_LEFT, MT_KEY_LEFT},
      {SDL_SCANCODE_DOWN, MT_KEY_DOWN},
      {SDL_SCANCODE_UP, MT_KEY_UP},
      {SDL_SCANCODE_NUMLOCKCLEAR, MT_KEY_NUM_LOCK},
      {SDL_SCANCODE_KP_DIVIDE, MT_KEY_KP_DIVIDE},
      {SDL_SCANCODE_KP_ENTER, MT_KEY_KP_ENTER},
      {SDL_SCANCODE_KP_0, MT_KEY_KP_0},
      {SDL_SCANCODE_KP_PERIOD, MT_KEY_KP_PERIOD},
      {SDL_SCANCODE_NONUSBACKSLASH, MT_KEY_NON_US_BACKSLASH},
      {SDL_SCANCODE_APPLICATION, MT_KEY_APPLICATION},
      {SDL_SCANCODE_F13, MT_KEY_F13},
      {SDL_SCANCODE_F24, MT_KEY_F24},
      {SDL_SCANCODE_MUTE, MT_KEY_MUTE},
      {SDL_SCANCODE_VOLUMEUP, MT_KEY_VOLUME_UP},
      {SDL_SCANCODE_VOLUMEDOWN, MT_KEY_VOLUME_DOWN},
      {SDL_SCANCODE_KP_COMMA, MT_KEY_KP_COMMA},
      {SDL_SCANCODE_INTERNATIONAL1, MT_KEY_INTERNATIONAL_1},
      {SDL_SCANCODE_LANG1, MT_KEY_LANG_1},
      {SDL_SCANCODE_FRONT, MT_KEY_FRONT},
      {SDL_SCANCODE_KP_00, MT_KEY_KP_00},
      {SDL_SCANCODE_KP_HEXADECIMAL, MT_KEY_KP_HEXADECIMAL},
      {SDL_SCANCODE_LCTRL, MT_KEY_LEFT_CTRL},
      {SDL_SCANCODE_LSHIFT, MT_KEY_LEFT_SHIFT},
      {SDL_SCANCODE_LALT, MT_KEY_LEFT_ALT},
      {SDL_SCANCODE_LGUI, MT_KEY_LEFT_GUI},
      {SDL_SCANCODE_RCTRL, MT_KEY_RIGHT_CTRL},
      {SDL_SCANCODE_RSHIFT, MT_KEY_RIGHT_SHIFT},
      {SDL_SCANCODE_RALT, MT_KEY_RIGHT_ALT},
      {SDL_SCANCODE_RGUI, MT_KEY_RIGHT_GUI},
      {SDL_SCANCODE_MODE, MT_KEY_MODE},
      {SDL_SCANCODE_SLEEP, MT_KEY_SLEEP},
      {SDL_SCANCODE_MEDIA_PLAY, MT_KEY_MEDIA_PLAY},
      {SDL_SCANCODE_MEDIA_PLAY_PAUSE, MT_KEY_MEDIA_PLAY_PAUSE},
      {SDL_SCANCODE_AC_NEW, MT_KEY_AC_NEW},
      {SDL_SCANCODE_AC_BOOKMARKS, MT_KEY_AC_BOOKMARKS},
      {SDL_SCANCODE_SOFTLEFT, MT_KEY_SOFT_LEFT},
      {SDL_SCANCODE_ENDCALL, MT_KEY_END_CALL},
  };
  for (size_t i = 0; i < sizeof(pairs) / sizeof(pairs[0]); ++i) {
    const uint32_t sc = (uint32_t)pairs[i].sdl;
    CHECK(mt_key_from_scancode(sc) == pairs[i].mt);
    CHECK(mt_key_to_scancode(pairs[i].mt) == sc);
    CHECK(mt_key_valid(pairs[i].mt));
  }
  /* Every SDL scancode with a non-empty SDL name must map and round-trip. */
  for (int sc = 0; sc < (int)SDL_SCANCODE_COUNT; ++sc) {
    const char *sdl_name = SDL_GetScancodeName((SDL_Scancode)sc);
    if (sdl_name != nullptr && sdl_name[0] != '\0') {
      const MtKey mapped = mt_key_from_scancode((uint32_t)sc);
      CHECK(mapped != MT_KEY_UNKNOWN);
      CHECK(mt_key_to_scancode(mapped) == (uint32_t)sc);
    }
  }
  /* Known undefined/reserved SDL scancode gaps map to MT_KEY_UNKNOWN. */
  static const uint32_t sdl_gaps[] = {
      (uint32_t)SDL_SCANCODE_UNKNOWN,
      1U,
      2U,
      3U,
      130U,
      131U,
      132U,
      166U,
      175U,
      222U,
      223U,
      232U,
      256U,
      291U,
      (uint32_t)SDL_SCANCODE_RESERVED,
      (uint32_t)SDL_SCANCODE_COUNT,
      UINT32_MAX,
  };
  for (size_t i = 0; i < sizeof(sdl_gaps) / sizeof(sdl_gaps[0]); ++i)
    CHECK(mt_key_from_scancode(sdl_gaps[i]) == MT_KEY_UNKNOWN);
}

static void check_window_event_to_input_bridge(MtWindow *window) {
  enum { ACTION_FIRE = 0, ACTION_RIGHT = 1 };
  MtInput *input = nullptr;
  CHECK(mt_input_create(interval_ns, &input) == MT_SUCCESS);
  CHECK(mt_input_bind_action(input, ACTION_FIRE,
                             mt_binding_key(MT_KEY_SPACE)) == MT_SUCCESS);
  CHECK(mt_input_bind_action(input, ACTION_FIRE,
                             mt_binding_mouse(MT_MOUSE_BUTTON_LEFT)) ==
        MT_SUCCESS);
  CHECK(mt_input_bind_action(input, ACTION_FIRE,
                             mt_binding_gamepad_button(MT_PAD_SOUTH)) ==
        MT_SUCCESS);
  CHECK(mt_input_bind_action(input, ACTION_RIGHT,
                             mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_X,
                                                     MT_AXIS_POSITIVE, 0.5f)) ==
        MT_SUCCESS);

  /* Invalid NULL input rejected. */
  CHECK(mt_input_push_window_event(nullptr, 0U, (MtEvent){0}) ==
        MT_ERROR_INVALID_ARGUMENT);

  const uint64_t origin = 100000000ULL;
  /* Push keyboard, mouse, gamepad connect/button/axis/disconnect via SDL. */
  SDL_Event ev = {0};
  ev.key = (SDL_KeyboardEvent){.type = SDL_EVENT_KEY_DOWN,
                               .timestamp = origin + 1000000ULL,
                               .windowID = window->id,
                               .scancode = SDL_SCANCODE_SPACE,
                               .down = true};
  CHECK(SDL_PushEvent(&ev));
  ev.key.type = SDL_EVENT_KEY_UP;
  ev.key.timestamp = origin + 2000000ULL;
  ev.key.down = false;
  CHECK(SDL_PushEvent(&ev));

  ev = (SDL_Event){0};
  ev.button = (SDL_MouseButtonEvent){.type = SDL_EVENT_MOUSE_BUTTON_DOWN,
                                     .timestamp = origin + 3000000ULL,
                                     .windowID = window->id,
                                     .button = SDL_BUTTON_LEFT,
                                     .down = true,
                                     .clicks = 1};
  CHECK(SDL_PushEvent(&ev));
  ev.button.type = SDL_EVENT_MOUSE_BUTTON_UP;
  ev.button.timestamp = origin + 4000000ULL;
  ev.button.down = false;
  CHECK(SDL_PushEvent(&ev));

  ev = (SDL_Event){0};
  ev.gdevice = (SDL_GamepadDeviceEvent){.type = SDL_EVENT_GAMEPAD_ADDED,
                                        .timestamp = origin + 5000000ULL,
                                        .which = 42};
  CHECK(SDL_PushEvent(&ev));
  ev = (SDL_Event){0};
  ev.gbutton = (SDL_GamepadButtonEvent){.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                                        .timestamp = origin + 6000000ULL,
                                        .which = 42,
                                        .button = SDL_GAMEPAD_BUTTON_SOUTH,
                                        .down = true};
  CHECK(SDL_PushEvent(&ev));
  ev = (SDL_Event){0};
  ev.gaxis = (SDL_GamepadAxisEvent){.type = SDL_EVENT_GAMEPAD_AXIS_MOTION,
                                    .timestamp = origin + 7000000ULL,
                                    .which = 42,
                                    .axis = SDL_GAMEPAD_AXIS_LEFTX,
                                    .value = 26000};
  CHECK(SDL_PushEvent(&ev));
  ev = (SDL_Event){0};
  ev.gdevice = (SDL_GamepadDeviceEvent){.type = SDL_EVENT_GAMEPAD_REMOVED,
                                        .timestamp = origin + 15000000ULL,
                                        .which = 42};
  CHECK(SDL_PushEvent(&ev));

  MtEvent polled = {0};
  unsigned polled_count = 0;
  while (mt_window_poll(window, &polled)) {
    CHECK(mt_input_push_window_event(input, origin, polled) == MT_SUCCESS);
    ++polled_count;
  }
  CHECK(polled_count == 8U);

  MtStep step = {0};
  CHECK(mt_input_step(input, interval_ns, &step));
  CHECK(step.actions[ACTION_FIRE].presses == 3U &&
        step.actions[ACTION_FIRE].held);
  CHECK(step.actions[ACTION_RIGHT].presses == 1U &&
        step.actions[ACTION_RIGHT].held);
  CHECK(mt_input_step(input, 2U * interval_ns, &step));
  CHECK(!step.actions[ACTION_FIRE].held && !step.actions[ACTION_RIGHT].held);
  mt_input_destroy(input);
}

int main(void) {
  CHECK(SDL_Init(SDL_INIT_EVENTS));
  // Olay süzme yalnız pencere kimliğine bakar. Vulkan yüzeyi gerekmez.
  MtWindow window = {.id = 7};
  const SDL_Scancode keys[] = {SDL_SCANCODE_LEFT,  SDL_SCANCODE_RIGHT,
                               SDL_SCANCODE_UP,    SDL_SCANCODE_DOWN,
                               SDL_SCANCODE_SPACE, SDL_SCANCODE_RETURN};
  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
    replay(&window, keys[i], false);
    replay(&window, keys[i], true);
  }
  push(window.id, SDL_SCANCODE_LEFT, 1, true, true);
  SDL_Event quit = {.type = SDL_EVENT_QUIT};
  CHECK(SDL_PushEvent(&quit));
  MtEvent event;
  CHECK(mt_window_poll_with_repeat(&window, &event, NULL));
  CHECK(event.type == MT_EVENT_CLOSE);
  CHECK(!mt_window_poll(&window, &event));
  CHECK(SDL_PushEvent(&quit));
  bool repeat = true;
  CHECK(mt_window_poll_with_repeat(&window, &event, &repeat));
  CHECK(event.type == MT_EVENT_CLOSE && !repeat);
  check_window_state_events(&window);
  check_mouse_events(&window);
  check_text_input_events(&window);
  check_gamepad_events(&window);
  check_unknown_and_overflow(&window);
  check_window_config_validation();
  check_mt_key_sdl_roundtrip();
  check_window_event_to_input_bridge(&window);
  SDL_Quit();
  return 0;
}
