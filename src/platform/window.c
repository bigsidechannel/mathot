#include "window.h"
#include <math.h>
#include <stdlib.h>

static MtResult video_failure(const char *operation) {
  return MT_FAIL(NULL, MT_ERROR_INTERNAL, "platform", operation,
                 SDL_GetError());
}

static bool is_wayland_driver(void) {
  const char *driver = SDL_GetCurrentVideoDriver();
  return driver && SDL_strcmp(driver, "wayland") == 0;
}

static void open_gamepad_slot(MtWindow *window, SDL_JoystickID id) {
  if (!window || !window->gamepad_initialized || !id)
    return;
  int free_slot = -1;
  for (int i = 0; i < MT_GAMEPADS; ++i) {
    if (window->gamepad_ids[i] == id && window->gamepads[i])
      return;
    if (free_slot < 0 && !window->gamepads[i])
      free_slot = i;
  }
  if (free_slot < 0)
    return;
  SDL_Gamepad *pad = SDL_OpenGamepad(id);
  if (!pad)
    return;
  window->gamepads[free_slot] = pad;
  window->gamepad_ids[free_slot] = id;
}

static void close_gamepad_slot(MtWindow *window, SDL_JoystickID id) {
  if (!window || !id)
    return;
  for (int i = 0; i < MT_GAMEPADS; ++i) {
    if (window->gamepad_ids[i] == id && window->gamepads[i]) {
      SDL_CloseGamepad(window->gamepads[i]);
      window->gamepads[i] = nullptr;
      window->gamepad_ids[i] = 0;
    }
  }
}

static void close_all_gamepads(MtWindow *window) {
  if (!window)
    return;
  for (int i = 0; i < MT_GAMEPADS; ++i) {
    if (window->gamepads[i]) {
      SDL_CloseGamepad(window->gamepads[i]);
      window->gamepads[i] = nullptr;
    }
    window->gamepad_ids[i] = 0;
  }
}

static void open_connected_gamepads(MtWindow *window) {
  if (!window || !window->gamepad_initialized)
    return;
  int count = 0;
  SDL_JoystickID *ids = SDL_GetGamepads(&count);
  for (int i = 0; ids && i < count; ++i)
    open_gamepad_slot(window, ids[i]);
  SDL_free(ids);
}

static MtMouseButton map_mouse_button(Uint8 button) {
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

static uint32_t map_mouse_button_mask(SDL_MouseButtonFlags state) {
  uint32_t mask = 0U;
  if ((state & SDL_BUTTON_LMASK) != 0U)
    mask |= 1U << (MT_MOUSE_BUTTON_LEFT - 1);
  if ((state & SDL_BUTTON_MMASK) != 0U)
    mask |= 1U << (MT_MOUSE_BUTTON_MIDDLE - 1);
  if ((state & SDL_BUTTON_RMASK) != 0U)
    mask |= 1U << (MT_MOUSE_BUTTON_RIGHT - 1);
  if ((state & SDL_BUTTON_X1MASK) != 0U)
    mask |= 1U << (MT_MOUSE_BUTTON_X1 - 1);
  if ((state & SDL_BUTTON_X2MASK) != 0U)
    mask |= 1U << (MT_MOUSE_BUTTON_X2 - 1);
  return mask;
}

static bool map_gamepad_button(Uint8 button, MtGamepadButton *out) {
  static const int map[] = {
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
  if (button >= SDL_arraysize(map) || map[button] == 0)
    return false;
  *out = (MtGamepadButton)map[button];
  return true;
}

static MtGamepadAxis map_gamepad_axis(Uint8 axis) {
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

static float normalize_gamepad_axis(const SDL_GamepadAxisEvent *ev,
                                    MtGamepadAxis axis) {
  const Sint16 raw = ev->value;
  float value = raw < 0 ? (float)raw / 32768.0f : (float)raw / 32767.0f;
  if (axis == MT_GAMEPAD_AXIS_LEFT_TRIGGER ||
      axis == MT_GAMEPAD_AXIS_RIGHT_TRIGGER) {
    if (value < 0.0f)
      return 0.0f;
    if (value > 1.0f)
      return 1.0f;
    return value;
  }
  if (value < -1.0f)
    return -1.0f;
  if (value > 1.0f)
    return 1.0f;
  return value;
}

static bool copy_utf8_truncated(char dst[MT_EVENT_TEXT_MAX], const char *src) {
  if (!src || src[0] == '\0')
    return false;
  size_t len = 0;
  while (len + 1 < (size_t)MT_EVENT_TEXT_MAX && src[len] != '\0') {
    dst[len] = src[len];
    ++len;
  }
  if (src[len] != '\0') {
    /* Truncated mid-string: back up over any incomplete trailing UTF-8
     * sequence so dst always contains valid UTF-8 boundaries. */
    size_t back = len;
    while (back > 0 && ((unsigned char)dst[back - 1] & 0xC0U) == 0x80U)
      --back;
    if (back > 0) {
      const unsigned char lead = (unsigned char)dst[back - 1];
      size_t expected = 1;
      if ((lead & 0x80U) == 0U)
        expected = 1;
      else if ((lead & 0xE0U) == 0xC0U)
        expected = 2;
      else if ((lead & 0xF0U) == 0xE0U)
        expected = 3;
      else if ((lead & 0xF8U) == 0xF0U)
        expected = 4;
      if (len - (back - 1) < expected)
        len = back - 1;
    }
  }
  dst[len] = '\0';
  return len > 0;
}

static float clean_zero(float value) { return value == 0.0f ? 0.0f : value; }

static bool translate_event(MtWindow *window, const SDL_Event *event,
                            bool allow_repeat, MtEvent *out, bool *repeat_out) {
  MtEvent next = {.time_ns = event->common.timestamp};
  bool repeat = false;
  switch (event->type) {
  case SDL_EVENT_QUIT:
    next.type = MT_EVENT_CLOSE;
    break;
  case SDL_EVENT_KEY_DOWN:
  case SDL_EVENT_KEY_UP:
    if (event->key.windowID != window->id || !event->key.scancode ||
        (event->key.repeat && (!allow_repeat || !event->key.down)))
      return false;
    repeat = event->key.repeat;
    next.type = event->key.down ? MT_EVENT_KEY_DOWN : MT_EVENT_KEY_UP;
    next.key = event->key.scancode;
    break;
  case SDL_EVENT_MOUSE_MOTION:
    if (event->motion.windowID != window->id || !isfinite(event->motion.x) ||
        !isfinite(event->motion.y) || !isfinite(event->motion.xrel) ||
        !isfinite(event->motion.yrel))
      return false;
    next.type = MT_EVENT_MOUSE_MOVE;
    next.mouse_x = clean_zero(event->motion.x);
    next.mouse_y = clean_zero(event->motion.y);
    next.mouse_dx = clean_zero(event->motion.xrel);
    next.mouse_dy = clean_zero(event->motion.yrel);
    next.mouse_buttons = map_mouse_button_mask(event->motion.state);
    break;
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP: {
    const MtMouseButton btn = map_mouse_button(event->button.button);
    if (event->button.windowID != window->id ||
        btn == MT_MOUSE_BUTTON_UNKNOWN || !isfinite(event->button.x) ||
        !isfinite(event->button.y))
      return false;
    next.type = event->type == SDL_EVENT_MOUSE_BUTTON_DOWN
                    ? MT_EVENT_MOUSE_BUTTON_DOWN
                    : MT_EVENT_MOUSE_BUTTON_UP;
    next.mouse_button = btn;
    next.mouse_x = clean_zero(event->button.x);
    next.mouse_y = clean_zero(event->button.y);
    next.clicks = event->button.clicks;
    break;
  }
  case SDL_EVENT_MOUSE_WHEEL: {
    if (event->wheel.windowID != window->id || !isfinite(event->wheel.x) ||
        !isfinite(event->wheel.y) || !isfinite(event->wheel.mouse_x) ||
        !isfinite(event->wheel.mouse_y))
      return false;
    float wx = event->wheel.x;
    float wy = event->wheel.y;
    if (event->wheel.direction == SDL_MOUSEWHEEL_FLIPPED) {
      wx = -wx;
      wy = -wy;
    }
    next.type = MT_EVENT_MOUSE_WHEEL;
    next.wheel_x = clean_zero(wx);
    next.wheel_y = clean_zero(wy);
    next.mouse_x = clean_zero(event->wheel.mouse_x);
    next.mouse_y = clean_zero(event->wheel.mouse_y);
    break;
  }
  case SDL_EVENT_TEXT_INPUT:
    if (event->text.windowID != window->id ||
        !copy_utf8_truncated(next.text, event->text.text))
      return false;
    next.type = MT_EVENT_TEXT_INPUT;
    break;
  case SDL_EVENT_GAMEPAD_ADDED:
    if (!event->gdevice.which)
      return false;
    open_gamepad_slot(window, event->gdevice.which);
    next.type = MT_EVENT_GAMEPAD_CONNECTED;
    next.gamepad_id = (uint32_t)event->gdevice.which;
    break;
  case SDL_EVENT_GAMEPAD_REMOVED:
    if (!event->gdevice.which)
      return false;
    close_gamepad_slot(window, event->gdevice.which);
    next.type = MT_EVENT_GAMEPAD_DISCONNECTED;
    next.gamepad_id = (uint32_t)event->gdevice.which;
    break;
  case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
  case SDL_EVENT_GAMEPAD_BUTTON_UP: {
    MtGamepadButton btn = MT_PAD_SOUTH;
    if (!event->gbutton.which ||
        !map_gamepad_button(event->gbutton.button, &btn))
      return false;
    next.type = event->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN
                    ? MT_EVENT_GAMEPAD_BUTTON_DOWN
                    : MT_EVENT_GAMEPAD_BUTTON_UP;
    next.gamepad_id = (uint32_t)event->gbutton.which;
    next.gamepad_button = btn;
    break;
  }
  case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
    const MtGamepadAxis axis = map_gamepad_axis(event->gaxis.axis);
    if (!event->gaxis.which || axis == MT_GAMEPAD_AXIS_UNKNOWN)
      return false;
    next.type = MT_EVENT_GAMEPAD_AXIS;
    next.gamepad_id = (uint32_t)event->gaxis.which;
    next.gamepad_axis = axis;
    next.axis_value = clean_zero(normalize_gamepad_axis(&event->gaxis, axis));
    break;
  }
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    if (event->window.windowID != window->id)
      return false;
    next.type = MT_EVENT_CLOSE;
    break;
  case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    if (event->window.windowID != window->id)
      return false;
    next.type = MT_EVENT_RESIZE;
    next.width = event->window.data1;
    next.height = event->window.data2;
    break;
  case SDL_EVENT_WINDOW_MINIMIZED:
    if (event->window.windowID != window->id)
      return false;
    if (window->suppress_minimize > 0) {
      --window->suppress_minimize;
      return false;
    }
    next.type = MT_EVENT_MINIMIZE;
    break;
  case SDL_EVENT_WINDOW_RESTORED:
    if (event->window.windowID != window->id)
      return false;
    if (window->suppress_restore > 0) {
      --window->suppress_restore;
      return false;
    }
    if (window->wayland_minimize_pending && window->handle) {
      window->wayland_minimize_pending = false;
      const bool was_min = mt_window_minimized(window);
      if (SDL_MinimizeWindow(window->handle)) {
        if (!was_min && mt_window_minimized(window))
          ++window->suppress_minimize;
        (void)SDL_SyncWindow(window->handle);
      }
      return false;
    }
    next.type = MT_EVENT_RESTORE;
    break;
  default:
    return false;
  }
  *out = next;
  *repeat_out = repeat;
  return true;
}

static MtResult validate_window_config(MtWindowConfig config) {
  if (!config.title || config.width <= 0 || config.height <= 0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "create",
                   "Invalid window parameters");
  if (config.min_width < 0 || config.min_height < 0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "create",
                   "Minimum window dimensions must be non-negative");
  if ((config.min_width > 0 && config.min_width > config.width) ||
      (config.min_height > 0 && config.min_height > config.height))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "create",
                   "Minimum window dimensions exceed initial window size");
  if ((int)config.vsync < (int)MT_VSYNC_DEFAULT ||
      (int)config.vsync > (int)MT_VSYNC_ADAPTIVE)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "create",
                   "Invalid VSync mode");
  const bool has_icon = config.icon.width != 0U || config.icon.height != 0U ||
                        config.icon.rgba != nullptr;
  if (has_icon && (config.icon.width == 0U || config.icon.height == 0U ||
                   !config.icon.rgba || config.icon.width > 1024U ||
                   config.icon.height > 1024U))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "create",
                   "Invalid window icon dimensions or pixel buffer");
  return MT_SUCCESS;
}

MtResult mt_window_create(MtWindowConfig config, MtWindow **out) {
  return mt_window_create_internal(config, false, out);
}

MtResult mt_window_create_internal(MtWindowConfig config, bool high_density,
                                   MtWindow **out) {
  if (!out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "create",
                   "Missing window output");
  MtResult valid = validate_window_config(config);
  if (valid != MT_SUCCESS)
    return valid;
  MtWindow *w = calloc(1, sizeof(*w));
  if (!w)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "platform", "create",
                   "Window allocation failed");
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    free(w);
    return video_failure("SDL_InitSubSystem");
  }
  const bool use_high_dpi = config.high_dpi || high_density;
  SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN;
  if (use_high_dpi)
    flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
  if (config.fullscreen)
    flags |= SDL_WINDOW_FULLSCREEN;
  w->vsync = config.vsync;
  w->min_width = config.min_width;
  w->min_height = config.min_height;
  w->handle =
      SDL_CreateWindow(config.title, config.width, config.height, flags);
  if (w->handle)
    w->id = SDL_GetWindowID(w->handle);
  if (!w->id) {
    MtResult error =
        video_failure(w->handle ? "SDL_GetWindowID" : "SDL_CreateWindow");
    mt_window_destroy(w);
    return error;
  }
  if ((config.min_width > 0 || config.min_height > 0) &&
      !SDL_SetWindowMinimumSize(w->handle, config.min_width,
                                config.min_height)) {
    MtResult error = video_failure("SDL_SetWindowMinimumSize");
    mt_window_destroy(w);
    return error;
  }
  if (config.icon.rgba) {
    SDL_Surface *surface = SDL_CreateSurfaceFrom(
        (int)config.icon.width, (int)config.icon.height, SDL_PIXELFORMAT_RGBA32,
        config.icon.rgba, (int)(config.icon.width * 4U));
    if (!surface) {
      MtResult error = video_failure("SDL_CreateSurfaceFrom");
      mt_window_destroy(w);
      return error;
    }
    const bool icon_ok = SDL_SetWindowIcon(w->handle, surface);
    SDL_DestroySurface(surface);
    if (!icon_ok) {
      MtResult error = MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "platform", "icon",
                               SDL_GetError());
      mt_window_destroy(w);
      return error;
    }
  }
  if (config.fullscreen) {
    (void)SDL_SyncWindow(w->handle);
    if ((SDL_GetWindowFlags(w->handle) & SDL_WINDOW_FULLSCREEN) == 0) {
      if (!SDL_SetWindowFullscreen(w->handle, true)) {
        MtResult error = MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "platform",
                                 "fullscreen", SDL_GetError());
        mt_window_destroy(w);
        return error;
      }
      (void)SDL_SyncWindow(w->handle);
      if ((SDL_GetWindowFlags(w->handle) & SDL_WINDOW_FULLSCREEN) == 0) {
        MtResult error =
            MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "platform", "fullscreen",
                    "Fullscreen mode is not supported by this display");
        mt_window_destroy(w);
        return error;
      }
    }
  }
  w->gamepad_initialized = SDL_InitSubSystem(SDL_INIT_GAMEPAD);
  if (w->gamepad_initialized)
    open_connected_gamepads(w);
  *out = w;
  return MT_SUCCESS;
}

void mt_window_destroy(MtWindow *window) {
  if (!window)
    return;
  close_all_gamepads(window);
  if (window->gamepad_initialized) {
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    window->gamepad_initialized = false;
  }
  if (window->handle)
    SDL_DestroyWindow(window->handle);
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  free(window);
}

bool mt_window_poll(MtWindow *window, MtEvent *out) {
  return mt_window_poll_with_repeat(window, out, nullptr);
}

bool mt_window_poll_with_repeat(MtWindow *window, MtEvent *out,
                                bool *repeated) {
  if (!window || !out)
    return false;
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    bool repeat = false;
    if (translate_event(window, &event, repeated != nullptr, out, &repeat)) {
      if (repeated)
        *repeated = repeat;
      return true;
    }
  }
  return false;
}

MtResult mt_window_set_text_input(MtWindow *window, bool enabled) {
  if (!window || !window->handle)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "text_input",
                   "Missing window");
  const bool ok = enabled ? SDL_StartTextInput(window->handle)
                          : SDL_StopTextInput(window->handle);
  return ok ? MT_SUCCESS
            : video_failure(enabled ? "SDL_StartTextInput"
                                    : "SDL_StopTextInput");
}

bool mt_window_text_input_active(const MtWindow *window) {
  return window && window->handle && SDL_TextInputActive(window->handle);
}

MtResult mt_window_resize(MtWindow *window, int width, int height) {
  if (!window || !window->handle || width <= 0 || height <= 0 ||
      (window->min_width > 0 && width < window->min_width) ||
      (window->min_height > 0 && height < window->min_height))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "resize",
                   "Invalid window size");
  return SDL_SetWindowSize(window->handle, width, height)
             ? MT_SUCCESS
             : video_failure("SDL_SetWindowSize");
}

MtResult mt_window_minimize(MtWindow *window, bool minimized) {
  if (!window || !window->handle)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "minimize",
                   "Missing window");
  if (!minimized) {
    window->wayland_minimize_pending = false;
    if (mt_window_minimized(window) && is_wayland_driver())
      return MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "platform", "restore",
                     "Wayland xdg-shell does not support programmatic restore");
    return SDL_RestoreWindow(window->handle)
               ? MT_SUCCESS
               : video_failure("SDL_RestoreWindow");
  }
  if (is_wayland_driver()) {
    (void)SDL_SyncWindow(window->handle);
    bool had_focus =
        (SDL_GetWindowFlags(window->handle) & SDL_WINDOW_INPUT_FOCUS) != 0;
    unsigned emitted_minimize = 0;
    for (int attempt = 0; attempt < 3; ++attempt) {
      const bool was_min = mt_window_minimized(window);
      if (!SDL_MinimizeWindow(window->handle))
        return video_failure("SDL_MinimizeWindow");
      const bool now_min = mt_window_minimized(window);
      if (!was_min && now_min)
        ++emitted_minimize;
      (void)SDL_SyncWindow(window->handle);
      if ((SDL_GetWindowFlags(window->handle) & SDL_WINDOW_INPUT_FOCUS) != 0)
        had_focus = true;
      if (mt_window_minimized(window)) {
        if (emitted_minimize > 1)
          window->suppress_minimize += emitted_minimize - 1;
        window->wayland_minimize_pending = !had_focus;
        return MT_SUCCESS;
      }
      if (now_min)
        ++window->suppress_restore;
    }
    return video_failure("SDL_MinimizeWindow");
  }
  return SDL_MinimizeWindow(window->handle)
             ? MT_SUCCESS
             : video_failure("SDL_MinimizeWindow");
}

bool mt_window_minimized(const MtWindow *window) {
  return window && window->handle &&
         (SDL_GetWindowFlags(window->handle) & SDL_WINDOW_MINIMIZED) != 0;
}

bool mt_window_fullscreen(const MtWindow *window) {
  return window && window->handle &&
         (SDL_GetWindowFlags(window->handle) & SDL_WINDOW_FULLSCREEN) != 0;
}

bool mt_window_high_dpi(const MtWindow *window) {
  return window && window->handle &&
         (SDL_GetWindowFlags(window->handle) & SDL_WINDOW_HIGH_PIXEL_DENSITY) !=
             0;
}

MtVsyncMode mt_window_vsync(const MtWindow *window) {
  return window ? window->vsync : MT_VSYNC_DEFAULT;
}

MtResult mt_input_push_window_event(MtInput *input, uint64_t origin_ns,
                                    MtEvent event) {
  if (!input)
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "platform",
                   "push_window_event", "Missing input mapper");
  const uint64_t rel_ns =
      event.time_ns > origin_ns ? event.time_ns - origin_ns : 0U;
  switch (event.type) {
  case MT_EVENT_KEY_DOWN:
  case MT_EVENT_KEY_UP: {
    const bool down = event.type == MT_EVENT_KEY_DOWN;
    const MtKey key = mt_key_from_scancode(event.key);
    if (key != MT_KEY_UNKNOWN)
      return mt_input_push_key(input, rel_ns, key, down);
    if (event.key != 0U && event.key < 0x80000000U)
      return mt_input_push(
          input,
          (MtKeyEvent){.time_ns = rel_ns, .key = event.key, .down = down});
    return MT_SUCCESS;
  }
  case MT_EVENT_MOUSE_BUTTON_DOWN:
  case MT_EVENT_MOUSE_BUTTON_UP:
    return mt_input_push_mouse(
        input,
        (MtMouseButtonEvent){.time_ns = rel_ns,
                             .button = event.mouse_button,
                             .down = event.type == MT_EVENT_MOUSE_BUTTON_DOWN});
  case MT_EVENT_GAMEPAD_CONNECTED:
    return mt_input_gamepad_connect(input, event.gamepad_id);
  case MT_EVENT_GAMEPAD_DISCONNECTED:
    if (!mt_input_gamepad_connected(input, event.gamepad_id))
      return MT_SUCCESS;
    return mt_input_gamepad_disconnect(
        input, (MtGamepadDisconnect){.device_id = event.gamepad_id,
                                     .time_ns = rel_ns});
  case MT_EVENT_GAMEPAD_BUTTON_DOWN:
  case MT_EVENT_GAMEPAD_BUTTON_UP:
    return mt_input_push_gamepad(
        input,
        (MtGamepadEvent){.time_ns = rel_ns,
                         .device_id = event.gamepad_id,
                         .button = event.gamepad_button,
                         .down = event.type == MT_EVENT_GAMEPAD_BUTTON_DOWN});
  case MT_EVENT_GAMEPAD_AXIS:
    return mt_input_push_gamepad_axis(
        input, (MtGamepadAxisEvent){.time_ns = rel_ns,
                                    .device_id = event.gamepad_id,
                                    .axis = event.gamepad_axis,
                                    .value = event.axis_value});
  case MT_EVENT_CLOSE:
  case MT_EVENT_RESIZE:
  case MT_EVENT_MINIMIZE:
  case MT_EVENT_RESTORE:
  case MT_EVENT_MOUSE_MOVE:
  case MT_EVENT_MOUSE_WHEEL:
  case MT_EVENT_TEXT_INPUT:
    return MT_SUCCESS;
  default:
    return MT_FAIL(nullptr, MT_ERROR_INVALID_ARGUMENT, "platform",
                   "push_window_event", "Unknown event type");
  }
}

uint64_t mt_time_ns(void) { return SDL_GetTicksNS(); }
void mt_delay_ms(uint32_t milliseconds) { SDL_Delay(milliseconds); }
