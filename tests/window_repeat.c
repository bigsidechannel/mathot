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
  SDL_Quit();
  return 0;
}
