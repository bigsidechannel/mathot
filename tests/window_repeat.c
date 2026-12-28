/** @file window_repeat.c
 * @brief Tek SDL kuyruğunda tuş tekrarı ve sabit adım davranışı.
 */
#include "../src/platform/window.h"
#include "check.h"
#include <mathot/input.h>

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
  SDL_Quit();
  return 0;
}
