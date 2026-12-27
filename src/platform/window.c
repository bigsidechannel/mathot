#include "window.h"
#include <stdlib.h>

static MtResult video_failure(const char *operation) {
  return MT_FAIL(NULL, MT_ERROR_INTERNAL, "platform", operation,
                 SDL_GetError());
}

MtResult mt_window_create(MtWindowConfig config, MtWindow **out) {
  return mt_window_create_internal(config, false, out);
}

MtResult mt_window_create_internal(MtWindowConfig config, bool high_density,
                                   MtWindow **out) {
  if (!out || !config.title || config.width <= 0 || config.height <= 0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "create",
                   "Invalid window parameters");
  MtWindow *w = calloc(1, sizeof(*w));
  if (!w)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "platform", "create",
                   "Window allocation failed");
  if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
    free(w);
    return video_failure("SDL_InitSubSystem");
  }
  w->handle =
      SDL_CreateWindow(config.title, config.width, config.height,
                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_VULKAN |
                           (high_density ? SDL_WINDOW_HIGH_PIXEL_DENSITY : 0));
  if (w->handle)
    w->id = SDL_GetWindowID(w->handle);
  if (!w->id) {
    MtResult error =
        video_failure(w->handle ? "SDL_GetWindowID" : "SDL_CreateWindow");
    mt_window_destroy(w);
    return error;
  }
  *out = w;
  return MT_SUCCESS;
}

void mt_window_destroy(MtWindow *window) {
  if (!window)
    return;
  if (window->handle)
    SDL_DestroyWindow(window->handle);
  SDL_QuitSubSystem(SDL_INIT_VIDEO);
  free(window);
}

bool mt_window_poll(MtWindow *window, MtEvent *out) {
  return mt_window_poll_with_repeat(window, out, NULL);
}

bool mt_window_poll_with_repeat(MtWindow *window, MtEvent *out,
                                bool *repeated) {
  if (!window || !out)
    return false;
  SDL_Event event;
  while (SDL_PollEvent(&event)) {
    bool repeat = false;
    MtEvent next = {.time_ns = event.common.timestamp};
    if (event.type == SDL_EVENT_QUIT) {
      next.type = MT_EVENT_CLOSE;
    } else if (event.type == SDL_EVENT_KEY_DOWN ||
               event.type == SDL_EVENT_KEY_UP) {
      if (event.key.windowID != window->id || !event.key.scancode ||
          (event.key.repeat && (!repeated || !event.key.down)))
        continue;
      repeat = event.key.repeat;
      next.type = event.key.down ? MT_EVENT_KEY_DOWN : MT_EVENT_KEY_UP;
      next.key = event.key.scancode;
    } else {
      if (event.type < SDL_EVENT_WINDOW_FIRST ||
          event.type > SDL_EVENT_WINDOW_LAST ||
          event.window.windowID != window->id)
        continue;
      switch (event.type) {
      case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        next.type = MT_EVENT_CLOSE;
        break;
      case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        next.type = MT_EVENT_RESIZE;
        next.width = event.window.data1;
        next.height = event.window.data2;
        break;
      case SDL_EVENT_WINDOW_MINIMIZED:
        next.type = MT_EVENT_MINIMIZE;
        break;
      case SDL_EVENT_WINDOW_RESTORED:
        next.type = MT_EVENT_RESTORE;
        break;
      default:
        continue;
      }
    }
    *out = next;
    if (repeated)
      *repeated = repeat;
    return true;
  }
  return false;
}

MtResult mt_window_resize(MtWindow *window, int width, int height) {
  if (!window || width <= 0 || height <= 0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "resize",
                   "Invalid window size");
  return SDL_SetWindowSize(window->handle, width, height)
             ? MT_SUCCESS
             : video_failure("SDL_SetWindowSize");
}

MtResult mt_window_minimize(MtWindow *window, bool minimized) {
  if (!window)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "platform", "minimize",
                   "Missing window");
  if (!minimized && mt_window_minimized(window)) {
    const char *driver = SDL_GetCurrentVideoDriver();
    if (driver && SDL_strcmp(driver, "wayland") == 0)
      return MT_FAIL(NULL, MT_ERROR_UNSUPPORTED, "platform", "restore",
                     "Wayland xdg-shell does not support programmatic restore");
  }
  bool ok = minimized ? SDL_MinimizeWindow(window->handle)
                      : SDL_RestoreWindow(window->handle);
  return ok ? MT_SUCCESS
            : video_failure(minimized ? "SDL_MinimizeWindow"
                                      : "SDL_RestoreWindow");
}

bool mt_window_minimized(const MtWindow *window) {
  return window &&
         (SDL_GetWindowFlags(window->handle) & SDL_WINDOW_MINIMIZED) != 0;
}

uint64_t mt_time_ns(void) { return SDL_GetTicksNS(); }
void mt_delay_ms(uint32_t milliseconds) { SDL_Delay(milliseconds); }
