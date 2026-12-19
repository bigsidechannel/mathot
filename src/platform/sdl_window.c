#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>

enum { TEST_WIDTH = 800, TEST_HEIGHT = 600 };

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

static SDL_EventType wait_for_close(SDL_WindowID id, bool test_resize) {
  SDL_Event event;
  while (SDL_WaitEvent(&event)) {
    if (event.type == SDL_EVENT_QUIT) {
      puts("Quit requested");
      return SDL_EVENT_QUIT;
    }
    if (event.type == SDL_EVENT_WINDOW_RESIZED && event.window.windowID == id) {
      printf("Window resized: %d x %d\n", event.window.data1,
             event.window.data2);
      // Boyut isteği eşzamansız olabilir. Kapatmadan önce olayı bekle.
      if (test_resize && event.window.data1 == TEST_WIDTH &&
          event.window.data2 == TEST_HEIGHT) {
        if (!queue_test_events(id, false)) {
          printf("SDL_PushEvent failed: %s\n", SDL_GetError());
          return SDL_EVENT_FIRST;
        }
        test_resize = false;
      }
    }
    if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
        event.window.windowID == id) {
      if (test_resize) {
        puts("Window closed before resize");
        return SDL_EVENT_FIRST;
      }
      puts("Window close requested");
      return SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    }
  }
  printf("SDL_WaitEvent failed: %s\n", SDL_GetError());
  return SDL_EVENT_FIRST;
}

static int run_window(SDL_Window *window, SDL_EventType expected) {
  const SDL_WindowID id = SDL_GetWindowID(window);
  if (id == 0) {
    printf("SDL_GetWindowID failed: %s\n", SDL_GetError());
    return EXIT_FAILURE;
  }

  const bool test_resize = expected == SDL_EVENT_WINDOW_RESIZED;
  if (test_resize) {
    if (!(SDL_GetWindowFlags(window) & SDL_WINDOW_RESIZABLE)) {
      puts("Window is not resizable");
      return EXIT_FAILURE;
    }
    if (!SDL_SetWindowSize(window, TEST_WIDTH, TEST_HEIGHT)) {
      printf("SDL_SetWindowSize failed: %s\n", SDL_GetError());
      return EXIT_FAILURE;
    }
    expected = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
  } else if (expected != SDL_EVENT_FIRST &&
             !queue_test_events(id, expected == SDL_EVENT_QUIT)) {
    printf("SDL_PushEvent failed: %s\n", SDL_GetError());
    return EXIT_FAILURE;
  }

  const SDL_EventType received = wait_for_close(id, test_resize);
  if (received == SDL_EVENT_FIRST ||
      (expected != SDL_EVENT_FIRST && received != expected)) {
    return EXIT_FAILURE;
  }
  return EXIT_SUCCESS;
}

int main(int argc, char **argv) {
  SDL_EventType expected = SDL_EVENT_FIRST;
  SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
  if (argc == 2 && SDL_strcmp(argv[1], "--test-close") == 0) {
    expected = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
  } else if (argc == 2 && SDL_strcmp(argv[1], "--test-quit") == 0) {
    expected = SDL_EVENT_QUIT;
  } else if (argc == 2 && SDL_strcmp(argv[1], "--test-resize") == 0) {
    expected = SDL_EVENT_WINDOW_RESIZED;
  } else if (argc == 2 && SDL_strcmp(argv[1], "--test-create-failure") == 0) {
    // Birbirini dışlayan bayraklarla sürücüden bağımsız gerçek bir SDL hatası.
    flags |= SDL_WINDOW_OPENGL | SDL_WINDOW_VULKAN;
  } else if (argc != 1) {
    puts("Usage: mathot_sdl_window "
         "[--test-close|--test-quit|--test-resize|--test-create-failure]");
    return EXIT_FAILURE;
  }
  int result = EXIT_FAILURE;

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    printf("SDL_Init failed: %s\n", SDL_GetError());
  } else {
    SDL_Window *window = SDL_CreateWindow("mathot", 640, 480, flags);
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
