#include "studio.h"

/* SDL düğme değerleri sıfırdan başlar ve .input içindeki MtGamepadButton
 * sırasıyla eşleşmez. Tanımsız düğmeleri bir eyleme dönüştürme. */
static int mapped_button(Uint8 button) {
  static const int buttons[] = {
      [SDL_GAMEPAD_BUTTON_SOUTH] = MT_PAD_SOUTH,
      [SDL_GAMEPAD_BUTTON_EAST] = MT_PAD_EAST,
      [SDL_GAMEPAD_BUTTON_WEST] = MT_PAD_WEST,
      [SDL_GAMEPAD_BUTTON_NORTH] = MT_PAD_NORTH,
      [SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = MT_PAD_LEFT_SHOULDER,
      [SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = MT_PAD_RIGHT_SHOULDER,
      [SDL_GAMEPAD_BUTTON_START] = MT_PAD_START,
      [SDL_GAMEPAD_BUTTON_BACK] = MT_PAD_BACK,
      [SDL_GAMEPAD_BUTTON_DPAD_UP] = MT_PAD_DPAD_UP,
      [SDL_GAMEPAD_BUTTON_DPAD_DOWN] = MT_PAD_DPAD_DOWN,
      [SDL_GAMEPAD_BUTTON_DPAD_LEFT] = MT_PAD_DPAD_LEFT,
      [SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = MT_PAD_DPAD_RIGHT};
  return button < SDL_arraysize(buttons) ? buttons[button] : 0;
}

static void close_pad(Studio *s) {
  studio_input_map_release_gamepad(&s->input_map);
  if (s->gamepad)
    SDL_CloseGamepad(s->gamepad);
  s->gamepad = NULL;
  s->gamepad_id = 0;
}

bool studio_gamepad_select(Studio *s, SDL_JoystickID id) {
  if (!id || !s->gamepad_initialized)
    return false;
  if (s->gamepad_id == id)
    return true;
  SDL_Gamepad *pad = SDL_OpenGamepad(id);
  if (!pad)
    return false;
  close_pad(s);
  s->gamepad = pad;
  s->gamepad_id = id;
  return true;
}

static void find_pad(Studio *s, SDL_JoystickID removed) {
  int count = 0;
  SDL_JoystickID *ids = SDL_GetGamepads(&count);
  for (int i = 0; ids && i < count && !s->gamepad; ++i)
    if (ids[i] != removed)
      (void)studio_gamepad_select(s, ids[i]);
  SDL_free(ids);
}

void studio_gamepad_start(Studio *s) {
  if (s->gamepad_initialized)
    return;
  s->gamepad_initialized = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
  if (s->gamepad_initialized)
    find_pad(s, 0);
  else
    SDL_LogWarn(SDL_LOG_CATEGORY_INPUT, "Gamepad unavailable: %s",
                SDL_GetError());
}

void studio_gamepad_stop(Studio *s) {
  if (!s->gamepad_initialized)
    return;
  close_pad(s);
  SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
  s->gamepad_initialized = false;
}

/* Menüde kullanılan basış, aynı karede hareket veya zıplama üretmemeli. */
static bool menu_button(Studio *s, int button) {
  if (button == MT_PAD_DPAD_UP || button == MT_PAD_DPAD_DOWN)
    return studio_game_ui_focus_step(&s->game_ui,
                                     button == MT_PAD_DPAD_UP ? -1 : 1) != 0U;
  if (button != MT_PAD_SOUTH)
    return false;
  const char *action = studio_game_ui_activate_focused(&s->game_ui);
  if (!action)
    return false;
  (void)studio_execute_ui_action(s, action);
  return true;
}

bool studio_gamepad_event(Studio *s, const SDL_Event *event, bool allow_input) {
  if (!s->gamepad_initialized)
    return false;
  switch (event->type) {
  case SDL_EVENT_GAMEPAD_ADDED:
    if (!s->gamepad)
      (void)studio_gamepad_select(s, event->gdevice.which);
    break;
  case SDL_EVENT_GAMEPAD_REMOVED:
    if (s->gamepad && event->gdevice.which == s->gamepad_id) {
      close_pad(s);
      find_pad(s, event->gdevice.which);
    }
    break;
  case SDL_EVENT_GAMEPAD_REMAPPED:
    if (event->gdevice.which == s->gamepad_id)
      studio_input_map_release_gamepad(&s->input_map);
    break;
  case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
  case SDL_EVENT_GAMEPAD_BUTTON_UP: {
    if (!s->gamepad || event->gbutton.which != s->gamepad_id)
      break;
    const int button = mapped_button(event->gbutton.button);
    const bool down = event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    if (!button || (down && (!allow_input || menu_button(s, button))))
      break;
    studio_input_map_apply_gamepad_button(&s->input_map, button, down);
    break;
  }
  case SDL_EVENT_GAMEPAD_AXIS_MOTION:
    if (allow_input && s->gamepad && event->gaxis.which == s->gamepad_id)
      studio_input_map_apply_gamepad_axis(
          &s->input_map, event->gaxis.axis,
          event->gaxis.value / (event->gaxis.value < 0 ? 32768.0f : 32767.0f));
    break;
  default:
    return false;
  }
  return true;
}
