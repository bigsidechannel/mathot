#ifndef MATHOT_STUDIO_VIRTUAL_GAMEPAD_H
#define MATHOT_STUDIO_VIRTUAL_GAMEPAD_H
#include <SDL3/SDL.h>

/* Yalnız test kipleri için. Düğmeler normal SDL olay kuyruğundan geçer. */
static inline SDL_JoystickID studio_attach_test_gamepad(void) {
  SDL_VirtualJoystickDesc desc;
  SDL_INIT_INTERFACE(&desc);
  desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  desc.name = "Mathot virtual gamepad";
  desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
  desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
  return SDL_AttachVirtualJoystick(&desc);
}
#endif
