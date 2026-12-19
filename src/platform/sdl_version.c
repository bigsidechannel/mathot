#include <SDL3/SDL_version.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  const int runtime = SDL_GetVersion();
  if (runtime != SDL_VERSION) {
    printf("SDL version mismatch: headers=%d runtime=%d\n", SDL_VERSION,
           runtime);
    return EXIT_FAILURE;
  }
  printf("SDL %d.%d.%d\n", SDL_MAJOR_VERSION, SDL_MINOR_VERSION,
         SDL_MICRO_VERSION);
  return EXIT_SUCCESS;
}
