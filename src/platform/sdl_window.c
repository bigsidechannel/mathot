#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  int result = EXIT_FAILURE;

  if (!SDL_Init(SDL_INIT_VIDEO)) {
    printf("SDL_Init failed: %s\n", SDL_GetError());
  } else {
    SDL_Window *window = SDL_CreateWindow("mathot", 640, 480, 0);
    if (window == NULL) {
      printf("SDL_CreateWindow failed: %s\n", SDL_GetError());
    } else {
      printf("Window opened using %s\n", SDL_GetCurrentVideoDriver());
      SDL_PumpEvents();
      SDL_DestroyWindow(window);
      result = EXIT_SUCCESS;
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
