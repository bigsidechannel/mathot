#include "studio.h"

// SDL olayları pencere biriminde, kamera ve panel sınırları yüzey
// pikselindedir.
static bool button(MtVec2 point, Uint8 key, bool down) {
  SDL_Event e = {.button = {.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN
                                         : SDL_EVENT_MOUSE_BUTTON_UP,
                            .button = key,
                            .down = down,
                            .x = point.x,
                            .y = point.y}};
  return SDL_PushEvent(&e);
}

bool studio_test_drag(MtVec2 start, MtVec2 end, Uint8 key) {
  SDL_Event e = {.motion = {.type = SDL_EVENT_MOUSE_MOTION,
                            .x = end.x,
                            .y = end.y,
                            .xrel = end.x - start.x,
                            .yrel = end.y - start.y}};
  return button(start, key, true) && SDL_PushEvent(&e) &&
         button(end, key, false);
}

bool studio_test_click_at(MtVec2 point) {
  return button(point, SDL_BUTTON_LEFT, true) &&
         button(point, SDL_BUTTON_LEFT, false);
}

bool studio_test_hit(const Studio *s, Action action, int index, MtVec2 *out) {
  const float density = SDL_GetWindowPixelDensity(s->window);
  for (int i = 0; i < s->hit_count; i++) {
    Hit h = s->edit->hits[i];
    if (!h.disabled && h.action == action && h.index == index) {
      if (out)
        *out = (MtVec2){(h.area.x + h.area.width / 2) / density,
                        (h.area.y + h.area.height / 2) / density};
      return true;
    }
  }
  return false;
}

bool studio_test_hit_disabled(const Studio *s, Action action, int index,
                              MtVec2 *out) {
  const float density = SDL_GetWindowPixelDensity(s->window);
  for (int i = 0; i < s->hit_count; i++) {
    Hit h = s->edit->hits[i];
    if (h.disabled && h.action == action && h.index == index) {
      if (out)
        *out = (MtVec2){(h.area.x + h.area.width / 2) / density,
                        (h.area.y + h.area.height / 2) / density};
      return true;
    }
  }
  return false;
}

bool studio_test_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

bool studio_test_click(const Studio *s, Action action, int index) {
  MtVec2 point = {0};
  return studio_test_hit(s, action, index, &point) &&
         studio_test_click_at(point);
}

bool studio_test_world_point(const Studio *s, MtVec2 wpos, MtVec2 *out) {
  const MtRect v = s->layout.viewport;
  const float d = SDL_GetWindowPixelDensity(s->window);
  MtVec2 px = {0};
  if (mt_camera2_world_to_screen(s->app.camera, (uint32_t)v.width,
                                 (uint32_t)v.height, wpos, &px) != MT_SUCCESS)
    return false;
  *out = (MtVec2){(v.x + px.x) / d, (v.y + px.y) / d};
  return true;
}

static bool push_text(const char *text) {
  SDL_Event e = {.text = {.type = SDL_EVENT_TEXT_INPUT, .text = text}};
  return SDL_PushEvent(&e);
}

bool studio_test_edit(const Studio *s, Action action, int index,
                      const char *text) {
  return studio_test_click(s, action, index) && studio_test_key(SDLK_DELETE) &&
         push_text(text) && studio_test_key(SDLK_RETURN);
}

bool studio_test_capture_png(Studio *s, const char *path) {
  if (!path || !path[0])
    return true;
  const MtColor clear_bg =
      studio_theme_color(studio_theme_current()->background, 1.0f);
  MtImage img = {0};
  for (int attempt = 0; attempt < 4; ++attempt) {
    if (!studio_draw(s))
      return false;
    if (mt_renderer_capture(s->renderer, clear_bg, &img) != MT_SUCCESS)
      return false;
    if (img.rgba && img.width > 0 && img.height > 0)
      break;
    mt_image_free(&img);
  }
  if (!img.rgba || img.width == 0 || img.height == 0) {
    mt_image_free(&img);
    return false;
  }
  SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                            SDL_PIXELFORMAT_RGBA32, img.rgba,
                                            (int)img.width * 4);
  const bool saved = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  mt_image_free(&img);
  return saved;
}
