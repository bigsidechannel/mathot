#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>

static SDL_EventType wait_for_close(SDL_WindowID id) {
  SDL_Event event;
  while (SDL_WaitEvent(&event)) {
    if (event.type == SDL_EVENT_QUIT) {
      puts("Quit requested");
      return SDL_EVENT_QUIT;
    }
    if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
        event.window.windowID == id) {
      puts("Window close requested");
      return SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    }
  }
  printf("SDL_WaitEvent failed: %s\n", SDL_GetError());
  return SDL_EVENT_FIRST;
}

static bool queue_test_events(SDL_WindowID id, bool test_quit) {
  SDL_Event close = {0};
  close.window.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
  close.window.windowID = id;
  if (!test_quit) {
    return SDL_PushEvent(&close);
  }

  // Başka bir pencerenin kapatma isteği döngüyü bitirmemeli.
  close.window.windowID = id == 1 ? 2 : 1;
  SDL_Event quit = {.type = SDL_EVENT_QUIT};
  return SDL_PushEvent(&close) && SDL_PushEvent(&quit);
}

static int run_window(SDL_Window *window, SDL_EventType expected) {
  const SDL_WindowID id = SDL_GetWindowID(window);
  if (id == 0) {
    printf("SDL_GetWindowID failed: %s\n", SDL_GetError());
    return EXIT_FAILURE;
  }

  if (expected != SDL_EVENT_FIRST &&
      !queue_test_events(id, expected == SDL_EVENT_QUIT)) {
    printf("SDL_PushEvent failed: %s\n", SDL_GetError());
    return EXIT_FAILURE;
  }

  const SDL_EventType received = wait_for_close(id);
  if (received == SDL_EVENT_FIRST ||
      (expected != SDL_EVENT_FIRST && received != expected)) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
  SDL_EventType expected = SDL_EVENT_FIRST;
  if (argc == 2 && SDL_strcmp(argv[1], "--test-close") == 0) {
    expected = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
  } else if (argc == 2 && SDL_strcmp(argv[1], "--test-quit") == 0) {
    expected = SDL_EVENT_QUIT;
  } else if (argc != 1) {
    puts("Usage: mathot_sdl_window [--test-close|--test-quit]");
    return EXIT_FAILURE;
  }
  int result = EXIT_FAILURE;

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    printf("SDL_Init failed: %s\n", SDL_GetError());
  } else {
    SDL_Window *window = SDL_CreateWindow("mathot", 640, 480, 0);
    if (window == NULL) {
      printf("SDL_CreateWindow failed: %s\n", SDL_GetError());
    } else {
      printf("Window opened using %s\n", SDL_GetCurrentVideoDriver());
      result = run_window(window, expected);
      SDL_DestroyWindow(window);
    }
  }

  // Başlatma kısmen tamamlanmış olsa da SDL kaynaklarını bırak.
  SDL_Quit();
  if (SDL_WasInit(0) != 0) {
    puts("SDL subsystems still active");
    return EXIT_FAILURE;
  }
  puts("SDL shutdown complete");
  return result;
}
