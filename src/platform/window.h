#ifndef MT_PLATFORM_WINDOW_H
#define MT_PLATFORM_WINDOW_H
#include <mathot/window.h>
#include <SDL3/SDL.h>

struct MtWindow {
  SDL_Window *handle;
  SDL_WindowID id;
};
MtResult mt_window_create_internal(MtWindowConfig config, bool high_density,
                                   MtWindow **out);
#endif
