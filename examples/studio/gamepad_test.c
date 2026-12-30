#include "editor_internal.h"
#include "virtual_gamepad.h"
#include <stdio.h>

/* Sanal aygıtı güncelle. Sıradaki pencere ve klavye olaylarını tüketme. */
static bool pump_pad(Studio *s) {
  SDL_UpdateJoysticks();
  SDL_PumpEvents();
  SDL_Event ev;
  int n;
  while ((n = SDL_PeepEvents(&ev, 1, SDL_GETEVENT,
                             SDL_EVENT_GAMEPAD_AXIS_MOTION,
                             SDL_EVENT_GAMEPAD_REMAPPED)) == 1)
    if (!editor_event(s, ev))
      return false;
  return n == 0;
}

static bool press(Studio *s, int button, bool down) {
  if (!s->gamepad || !SDL_IsJoystickVirtual(s->gamepad_id))
    return false;
  SDL_Joystick *stick = SDL_GetGamepadJoystick(s->gamepad);
  return SDL_SetJoystickVirtualButton(stick, button, down) && pump_pad(s);
}

static bool check_menu(Studio *s, const char *prefix, const uint32_t ids[3]) {
  if (s->app.playing)
    editor_command(s, MT_ECMD_TOGGLE_PLAY);
  if (!studio_runtime_start_play(s))
    return false;
  const int buttons[] = {SDL_GAMEPAD_BUTTON_DPAD_UP,
                         SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                         SDL_GAMEPAD_BUTTON_DPAD_DOWN,
                         SDL_GAMEPAD_BUTTON_SOUTH};
  const uint32_t focused[] = {ids[2], ids[0], ids[1], ids[1]};
  for (int f = 0; f < 10; ++f) {
    studio_input_map_begin_frame(&s->input_map);
    if (f >= 1 && f <= 8) {
      const int i = (f - 1) / 2;
      if (!press(s, buttons[i], f % 2 != 0) ||
          s->game_ui.focused_id != focused[i] ||
          studio_input_map_held(&s->input_map, "MoveUp") ||
          studio_input_map_held(&s->input_map, "MoveDown") ||
          studio_input_map_held(&s->input_map, "Jump")) {
        fprintf(stderr, "gamepad menu frame=%d focus=%u expected=%u\n", f,
                s->game_ui.focused_id, focused[i]);
        return false;
      }
    }
    if (!studio_project_advance(s, STUDIO_TICK_NS, 0, 0))
      return false;
  }
  const char *state = studio_fsm_state(&s->fsm_bank, 10U);
  char path[1280];
  if (s->game_ui_activations != 1 || !state ||
      SDL_strcmp(state, "Settings") != 0 ||
      SDL_strcmp(s->game_ui_last_action, "fsm:OpenSettings") != 0 ||
      SDL_snprintf(path, sizeof path, "%s_ed_gamepad.state", prefix) >=
          (int)sizeof path ||
      !studio_write_runtime_state(s, 10, path))
    return false;

  /* Uygulama, eylem string'ini içeren arayüzü aynı olayda yeniler. */
  const char *actions[] = {"restart", "scene:main", "restart"};
  for (size_t i = 0; i < SDL_arraysize(actions); ++i) {
    const int index = studio_game_ui_find(&s->game_ui, ids[1]);
    if (index < 0)
      return false;
    s->game_ui.focused_id = ids[1];
    StudioUiWidget *widget = &s->game_ui.items[index];
    SDL_strlcpy(widget->action, actions[i], sizeof widget->action);
    const int before = s->rule_scene_switches;
    if (!press(s, SDL_GAMEPAD_BUTTON_SOUTH, true) ||
        !press(s, SDL_GAMEPAD_BUTTON_SOUTH, false) ||
        s->rule_scene_switches != before + 1 ||
        SDL_strcmp(s->game_ui_last_action, actions[i]) != 0) {
      fprintf(stderr, "gamepad scene action failed: %s\n", actions[i]);
      return false;
    }
  }
  return true;
}

static bool check_bindings(Studio *s) {
  /* Her Mathot düğmesine farklı bir eylem bağla. */
  const int buttons[] = {
      SDL_GAMEPAD_BUTTON_SOUTH,         SDL_GAMEPAD_BUTTON_EAST,
      SDL_GAMEPAD_BUTTON_WEST,          SDL_GAMEPAD_BUTTON_NORTH,
      SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER,
      SDL_GAMEPAD_BUTTON_START,         SDL_GAMEPAD_BUTTON_BACK,
      SDL_GAMEPAD_BUTTON_DPAD_UP,       SDL_GAMEPAD_BUTTON_DPAD_DOWN,
      SDL_GAMEPAD_BUTTON_DPAD_LEFT,     SDL_GAMEPAD_BUTTON_DPAD_RIGHT};
  studio_game_ui_clear(&s->game_ui);
  StudioInputMap *m = &s->input_map;
  studio_input_map_clear(m);
  for (int i = 0; i < (int)SDL_arraysize(buttons); ++i) {
    char name[32];
    SDL_snprintf(name, sizeof name, "Pad%d", i + 1);
    if (studio_input_map_add(m, name, 0, 0, i + 1, -1, 0.20f) != i)
      return false;
  }
  for (int i = 0; i < m->count; ++i) {
    studio_input_map_begin_frame(m);
    if (!press(s, buttons[i], true))
      return false;
    for (int j = 0; j < m->count; ++j)
      if (m->items[j].held != (j == i) || m->items[j].pressed != (j == i))
        return false;
    if (!press(s, buttons[i], false) || !m->items[i].released ||
        m->items[i].held)
      return false;
  }
  studio_input_map_begin_frame(m);
  if (!press(s, SDL_GAMEPAD_BUTTON_GUIDE, true) ||
      !press(s, SDL_GAMEPAD_BUTTON_GUIDE, false))
    return false;
  for (int i = 0; i < m->count; ++i)
    if (m->items[i].held || m->items[i].pressed)
      return false;
  studio_input_map_defaults(m);
  return true;
}

bool studio_check_gamepad(Studio *s, const char *prefix, const uint32_t ids[3]) {
  const bool already_connected = s->gamepad != NULL;
  SDL_JoystickID first = studio_attach_test_gamepad();
  SDL_JoystickID second = 0;
  const char *step = "connect";
  bool ok = false;
  if (!first || !pump_pad(s) ||
      (already_connected && !studio_gamepad_select(s, first)) ||
      s->gamepad_id != first || !SDL_IsJoystickVirtual(first))
    goto done;
  step = "menu";
  if (!check_menu(s, prefix, ids))
    goto done;
  step = "bindings";
  if (!check_bindings(s))
    goto done;
  step = "disconnect";
  second = studio_attach_test_gamepad();
  if (!second || !pump_pad(s) || s->gamepad_id != first)
    goto done;
  SDL_Event foreign = {.gbutton = {.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                                  .which = second,
                                  .button = SDL_GAMEPAD_BUTTON_SOUTH}};
  StudioInputMap *m = &s->input_map;
  studio_input_map_apply_key(m, SDL_SCANCODE_A, true);
  if (!editor_event(s, foreign) || studio_input_map_held(m, "Jump") ||
      !SDL_SetJoystickVirtualAxis(SDL_GetGamepadJoystick(s->gamepad),
                                  SDL_GAMEPAD_AXIS_LEFTY, -32768) ||
      !press(s, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true) ||
      !studio_input_map_held(m, "MoveRight") ||
      !studio_input_map_held(m, "MoveUp") ||
      !SDL_DetachVirtualJoystick(first))
    goto done;
  first = 0;
  if (!pump_pad(s) || studio_input_map_held(m, "MoveRight") ||
      studio_input_map_held(m, "MoveUp") ||
      !studio_input_map_held(m, "MoveLeft") ||
      !studio_input_map_released(m, "MoveRight"))
    goto done;
  studio_input_map_apply_key(m, SDL_SCANCODE_A, false);
  step = "reconnect";
  if ((already_connected && !studio_gamepad_select(s, second)) ||
      s->gamepad_id != second || !press(s, SDL_GAMEPAD_BUTTON_SOUTH, true) ||
      !studio_input_map_held(m, "Jump") ||
      !press(s, SDL_GAMEPAD_BUTTON_SOUTH, false) ||
      studio_input_map_held(m, "Jump"))
    goto done;
  ok = true;
done:
  if (first)
    (void)SDL_DetachVirtualJoystick(first);
  if (second)
    (void)SDL_DetachVirtualJoystick(second);
  if (!pump_pad(s) || !ok) {
    fprintf(stderr, "virtual gamepad failed at %s: %s\n", step, SDL_GetError());
    return false;
  }
  printf("INPUT_UI_GAMEPAD_OK virtual=1 buttons=12 restart=1 disconnect=1 "
         "fallback=1 keyboard_kept=1 up=%d down=%d south=%d\n",
         SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_DOWN,
         SDL_GAMEPAD_BUTTON_SOUTH);
  return true;
}
