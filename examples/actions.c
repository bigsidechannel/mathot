#include <mathot/mathot.h>
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>

enum { CONFIRM, INTERVAL_NS = 10000000 };

static bool push_key(SDL_Scancode code, bool down) {
  SDL_Event event = {0};
  event.key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
  event.key.scancode = code;
  event.key.down = down;
  return SDL_PushEvent(&event);
}

static bool run(MtInput *input, bool test) {
  if (mt_input_bind(input, SDL_SCANCODE_SPACE, CONFIRM) != MT_SUCCESS ||
      mt_input_bind(input, SDL_SCANCODE_RETURN, CONFIRM) != MT_SUCCESS)
    return false;
  const uint64_t origin = SDL_GetTicksNS();
  if (test && !(push_key(SDL_SCANCODE_SPACE, true) &&
                push_key(SDL_SCANCODE_SPACE, false) &&
                push_key(SDL_SCANCODE_RETURN, true) &&
                push_key(SDL_SCANCODE_RETURN, false)))
    return false;
  const uint64_t test_end = SDL_GetTicksNS() - origin + INTERVAL_NS;
  unsigned total = 0;
  for (;;) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT ||
          event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        return !test;
      if ((event.type == SDL_EVENT_KEY_DOWN ||
           event.type == SDL_EVENT_KEY_UP) &&
          !event.key.repeat && event.key.scancode != SDL_SCANCODE_UNKNOWN) {
        const uint64_t time =
            event.key.timestamp > origin ? event.key.timestamp - origin : 0;
        if (mt_input_push(input, (MtKeyEvent){time, event.key.scancode,
                                              event.key.down}) != MT_SUCCESS)
          return false;
      }
    }
    const uint64_t now = SDL_GetTicksNS() - origin;
    MtStep step;
    while (mt_input_step(input, now, &step)) {
      if (step.actions[CONFIRM].presses) {
        total += step.actions[CONFIRM].presses;
        printf("Confirm: %u\n", total);
      }
    }
    if (test && now >= test_end)
      return total == 2;
    SDL_Delay(1);
  }
}

int main(int argc, char **argv) {
  bool test = argc == 2 && SDL_strcmp(argv[1], "--test") == 0;
  MtInput *input = NULL;
  SDL_Window *window = NULL;
  bool ok = false;
  if (SDL_Init(SDL_INIT_VIDEO))
    window = SDL_CreateWindow("mathot | Space / Enter", 480, 270, 0);
  if (!window)
    puts(SDL_GetError());
  else if (mt_input_create(INTERVAL_NS, &input) == MT_SUCCESS)
    ok = run(input, test);
  mt_input_destroy(input);
  if (window)
    SDL_DestroyWindow(window);
  SDL_Quit();
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
