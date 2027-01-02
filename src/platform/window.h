#ifndef MT_PLATFORM_WINDOW_H
#define MT_PLATFORM_WINDOW_H
#include <SDL3/SDL.h>
#include <mathot/window.h>

struct MtWindow {
  SDL_Window *handle;
  SDL_WindowID id;
  bool wayland_minimize_pending;
  bool gamepad_initialized;
  MtVsyncMode vsync;
  int min_width;
  int min_height;
  unsigned suppress_restore;
  unsigned suppress_minimize;
  SDL_Gamepad *gamepads[MT_GAMEPADS];
  SDL_JoystickID gamepad_ids[MT_GAMEPADS];
};
MtResult mt_window_create_internal(MtWindowConfig config, bool high_density,
                                   MtWindow **out);
#endif
