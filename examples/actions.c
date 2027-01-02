#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <mathot/mathot.h>
#include <stdio.h>
#include <stdlib.h>

enum { CONFIRM, MOVE_RIGHT, INTERVAL_NS = 10000000 };

static bool push_key(SDL_Scancode code, bool down) {
  SDL_Event event = {0};
  event.key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
  event.key.scancode = code;
  event.key.down = down;
  return SDL_PushEvent(&event);
}

static bool push_mouse(Uint8 button, bool down) {
  SDL_Event event = {0};
  event.button.type =
      down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
  event.button.button = button;
  event.button.down = down;
  return SDL_PushEvent(&event);
}

static bool push_gamepad_device(SDL_JoystickID id, bool added) {
  SDL_Event event = {0};
  event.gdevice.type =
      added ? SDL_EVENT_GAMEPAD_ADDED : SDL_EVENT_GAMEPAD_REMOVED;
  event.gdevice.which = id;
  return SDL_PushEvent(&event);
}

static bool push_gamepad_button(SDL_GamepadButtonEvent gbutton) {
  SDL_Event event = {0};
  event.gbutton = gbutton;
  event.gbutton.type = gbutton.down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN
                                    : SDL_EVENT_GAMEPAD_BUTTON_UP;
  return SDL_PushEvent(&event);
}

static bool push_gamepad_axis(SDL_GamepadAxisEvent gaxis) {
  SDL_Event event = {0};
  event.gaxis = gaxis;
  event.gaxis.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
  return SDL_PushEvent(&event);
}

static MtMouseButton to_mouse_button(Uint8 button) {
  switch (button) {
  case SDL_BUTTON_LEFT:
    return MT_MOUSE_BUTTON_LEFT;
  case SDL_BUTTON_MIDDLE:
    return MT_MOUSE_BUTTON_MIDDLE;
  case SDL_BUTTON_RIGHT:
    return MT_MOUSE_BUTTON_RIGHT;
  case SDL_BUTTON_X1:
    return MT_MOUSE_BUTTON_X1;
  case SDL_BUTTON_X2:
    return MT_MOUSE_BUTTON_X2;
  default:
    return MT_MOUSE_BUTTON_UNKNOWN;
  }
}

static bool to_gamepad_button(Uint8 button, MtGamepadButton *out) {
  switch (button) {
  case SDL_GAMEPAD_BUTTON_SOUTH:
    *out = MT_PAD_SOUTH;
    return true;
  case SDL_GAMEPAD_BUTTON_EAST:
    *out = MT_PAD_EAST;
    return true;
  case SDL_GAMEPAD_BUTTON_WEST:
    *out = MT_PAD_WEST;
    return true;
  case SDL_GAMEPAD_BUTTON_NORTH:
    *out = MT_PAD_NORTH;
    return true;
  case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
    *out = MT_PAD_DPAD_RIGHT;
    return true;
  default:
    return false;
  }
}

static MtGamepadAxis to_gamepad_axis(Uint8 axis) {
  switch (axis) {
  case SDL_GAMEPAD_AXIS_LEFTX:
    return MT_GAMEPAD_AXIS_LEFT_X;
  case SDL_GAMEPAD_AXIS_LEFTY:
    return MT_GAMEPAD_AXIS_LEFT_Y;
  case SDL_GAMEPAD_AXIS_RIGHTX:
    return MT_GAMEPAD_AXIS_RIGHT_X;
  case SDL_GAMEPAD_AXIS_RIGHTY:
    return MT_GAMEPAD_AXIS_RIGHT_Y;
  case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
    return MT_GAMEPAD_AXIS_LEFT_TRIGGER;
  case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
    return MT_GAMEPAD_AXIS_RIGHT_TRIGGER;
  default:
    return MT_GAMEPAD_AXIS_UNKNOWN;
  }
}

static float normalize_axis(const SDL_GamepadAxisEvent *ev,
                            MtGamepadAxis axis) {
  const Sint16 raw = ev->value;
  float v = raw < 0 ? (float)raw / 32768.0f : (float)raw / 32767.0f;
  if (axis == MT_GAMEPAD_AXIS_LEFT_TRIGGER ||
      axis == MT_GAMEPAD_AXIS_RIGHT_TRIGGER)
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
  return v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
}

static bool bind_defaults(MtInput *input) {
  return mt_input_bind_action(input, CONFIRM, mt_binding_key(MT_KEY_SPACE)) ==
             MT_SUCCESS &&
         mt_input_bind_action(input, CONFIRM, mt_binding_key(MT_KEY_RETURN)) ==
             MT_SUCCESS &&
         mt_input_bind_action(input, CONFIRM,
                              mt_binding_mouse(MT_MOUSE_BUTTON_LEFT)) ==
             MT_SUCCESS &&
         mt_input_bind_action(input, CONFIRM,
                              mt_binding_gamepad_button(MT_PAD_SOUTH)) ==
             MT_SUCCESS &&
         mt_input_bind_action(input, MOVE_RIGHT, mt_binding_key(MT_KEY_D)) ==
             MT_SUCCESS &&
         mt_input_bind_action(input, MOVE_RIGHT,
                              mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_X,
                                                      MT_AXIS_POSITIVE,
                                                      0.5f)) == MT_SUCCESS;
}

static bool dispatch_sdl_event(MtInput *input, uint64_t origin,
                               const SDL_Event *event) {
  const uint64_t time =
      event->common.timestamp > origin ? event->common.timestamp - origin : 0U;
  switch (event->type) {
  case SDL_EVENT_KEY_DOWN:
  case SDL_EVENT_KEY_UP: {
    if (event->key.repeat)
      return true;
    const MtKey key = mt_key_from_scancode((uint32_t)event->key.scancode);
    if (key == MT_KEY_UNKNOWN)
      return true;
    return mt_input_push_key(input, time, key, event->key.down) == MT_SUCCESS;
  }
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP: {
    const MtMouseButton btn = to_mouse_button(event->button.button);
    if (btn == MT_MOUSE_BUTTON_UNKNOWN)
      return true;
    return mt_input_push_mouse(
               input, (MtMouseButtonEvent){
                          .time_ns = time,
                          .button = btn,
                          .down = event->type ==
                                  SDL_EVENT_MOUSE_BUTTON_DOWN}) == MT_SUCCESS;
  }
  case SDL_EVENT_GAMEPAD_ADDED:
    return event->gdevice.which == 0 ||
           mt_input_gamepad_connect(input, (uint32_t)event->gdevice.which) ==
               MT_SUCCESS;
  case SDL_EVENT_GAMEPAD_REMOVED:
    return event->gdevice.which == 0 ||
           !mt_input_gamepad_connected(input, (uint32_t)event->gdevice.which) ||
           mt_input_gamepad_disconnect(
               input, (MtGamepadDisconnect){.device_id =
                                                (uint32_t)event->gdevice.which,
                                            .time_ns = time}) == MT_SUCCESS;
  case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
  case SDL_EVENT_GAMEPAD_BUTTON_UP: {
    MtGamepadButton btn = MT_PAD_SOUTH;
    if (event->gbutton.which == 0 ||
        !to_gamepad_button(event->gbutton.button, &btn))
      return true;
    return mt_input_push_gamepad(
               input, (MtGamepadEvent){
                          .time_ns = time,
                          .device_id = (uint32_t)event->gbutton.which,
                          .button = btn,
                          .down = event->type ==
                                  SDL_EVENT_GAMEPAD_BUTTON_DOWN}) == MT_SUCCESS;
  }
  case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
    const MtGamepadAxis axis = to_gamepad_axis(event->gaxis.axis);
    if (event->gaxis.which == 0 || axis == MT_GAMEPAD_AXIS_UNKNOWN)
      return true;
    return mt_input_push_gamepad_axis(
               input,
               (MtGamepadAxisEvent){
                   .time_ns = time,
                   .device_id = (uint32_t)event->gaxis.which,
                   .axis = axis,
                   .value = normalize_axis(&event->gaxis, axis)}) == MT_SUCCESS;
  }
  default:
    return true;
  }
}

static bool run(MtInput *input, bool test) {
  if (!bind_defaults(input))
    return false;
  const uint64_t origin = SDL_GetTicksNS();
  if (test &&
      !(push_key(SDL_SCANCODE_SPACE, true) &&
        push_key(SDL_SCANCODE_SPACE, false) &&
        push_mouse(SDL_BUTTON_LEFT, true) &&
        push_mouse(SDL_BUTTON_LEFT, false) && push_gamepad_device(1, true) &&
        push_gamepad_button((SDL_GamepadButtonEvent){
            .which = 1, .button = SDL_GAMEPAD_BUTTON_SOUTH, .down = true}) &&
        push_gamepad_button((SDL_GamepadButtonEvent){
            .which = 1, .button = SDL_GAMEPAD_BUTTON_SOUTH, .down = false}) &&
        push_gamepad_axis((SDL_GamepadAxisEvent){
            .which = 1, .axis = SDL_GAMEPAD_AXIS_LEFTX, .value = 24000}) &&
        push_gamepad_axis((SDL_GamepadAxisEvent){
            .which = 1, .axis = SDL_GAMEPAD_AXIS_LEFTX, .value = 0}) &&
        push_gamepad_device(1, false)))
    return false;
  const uint64_t test_end = SDL_GetTicksNS() - origin + INTERVAL_NS;
  unsigned confirm_total = 0;
  unsigned move_total = 0;
  for (;;) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
      if (event.type == SDL_EVENT_QUIT ||
          event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        return !test;
      if (!dispatch_sdl_event(input, origin, &event))
        return false;
    }
    const uint64_t now = SDL_GetTicksNS() - origin;
    MtStep step;
    while (mt_input_step(input, now, &step)) {
      if (step.actions[CONFIRM].presses) {
        confirm_total += step.actions[CONFIRM].presses;
        printf("Confirm: %u\n", confirm_total);
      }
      if (step.actions[MOVE_RIGHT].presses) {
        move_total += step.actions[MOVE_RIGHT].presses;
        printf("MoveRight: %u\n", move_total);
      }
    }
    if (test && now >= test_end)
      return confirm_total == 3U && move_total == 1U;
    SDL_Delay(1);
  }
}

int main(int argc, char **argv) {
  bool test = argc == 2 && SDL_strcmp(argv[1], "--test") == 0;
  MtInput *input = nullptr;
  SDL_Window *window = nullptr;
  bool ok = false;
  if (SDL_Init(SDL_INIT_VIDEO))
    window = SDL_CreateWindow("mathot | Multi-Device Actions", 480, 270, 0);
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
