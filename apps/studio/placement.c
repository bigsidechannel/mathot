#include "studio.h"
#include <math.h>
#include <stdio.h>

// Her adım çizilmiş bir kareyi inceler. Girdiler sonraki karede normal olay
// yolundan geçer.
bool studio_check_placement(const Studio *s, int step) {
  const int scale = s->expected_density;
  const MtEditorApp *a = &s->app;
  const MtRect v = s->layout.viewport;
  int w, h, pw, ph;
  if (!SDL_GetWindowSize(s->window, &w, &h) ||
      !SDL_GetWindowSizeInPixels(s->window, &pw, &ph))
    return false;
  const float d = (float)scale;
  if (step == 0)
    printf("window=%dx%d pixels=%dx%d density=%.2f\n", w, h, pw, ph,
           SDL_GetWindowPixelDensity(s->window));
  if (SDL_GetWindowPixelDensity(s->window) != d || pw != w * scale ||
      ph != h * scale || a->width != (uint32_t)pw || a->height != (uint32_t)ph)
    return false;
  const MtVec2 center = {(v.x + v.width / 2) / d, (v.y + v.height / 2) / d};
  const MtVec2 anchor = {center.x + 40, center.y - 20};
  const MtVec2 target = {center.x - 70, center.y - 110};
  MtVec2 item;
  if (step == 0)
    return studio_test_drag(center, anchor, SDL_BUTTON_RIGHT);
  if (step == 1) {
    SDL_Event wheel = {.wheel = {.type = SDL_EVENT_MOUSE_WHEEL,
                                 .y = 1,
                                 .mouse_x = anchor.x,
                                 .mouse_y = anchor.y}};
    return fabsf(a->camera.position.x * s->home_zoom + 40 * d) < .01f &&
           fabsf(a->camera.position.y * s->home_zoom + 20 * d) < .01f &&
           SDL_PushEvent(&wheel);
  }
  if (step == 2) {
    MtVec2 pixel;
    if (a->camera.zoom <= s->home_zoom ||
        mt_camera2_world_to_screen(a->camera, (uint32_t)v.width,
                                   (uint32_t)v.height, (MtVec2){0},
                                   &pixel) != MT_SUCCESS ||
        fabsf(pixel.x + v.x - anchor.x * d) > .01f ||
        fabsf(pixel.y + v.y - anchor.y * d) > .01f)
      return false;
    return studio_test_hit(s, ASSET, 0, &item) &&
           studio_test_drag(item, target, SDL_BUTTON_LEFT);
  }
  if (step == 3 || step == 4) {
    const size_t count = step == 3 ? 8 : 9;
    if (a->scene.count != count || a->selected != count - 1)
      return false;
    const MtEditorNode *node = &a->scene.nodes[a->selected];
    MtVec2 pixel;
    if (node->id != count ||
        SDL_strcmp(node->asset, s->media[step - 3].path) != 0 ||
        mt_camera2_world_to_screen(
            a->camera, (uint32_t)v.width, (uint32_t)v.height,
            node->transform.translation, &pixel) != MT_SUCCESS)
      return false;
    const float error =
        hypotf(pixel.x + v.x - target.x * d, pixel.y + v.y - target.y * d);
    printf(
        "camera=(%.4f,%.4f) zoom=%.3f id=%zu drop=(%.1f,%.1f) error=%.5f px\n",
        a->camera.position.x, a->camera.position.y, a->camera.zoom, count,
        target.x * d, target.y * d, error);
    if (!(error <= .5f))
      return false;
    if (step == 3)
      return studio_test_hit(s, ASSET, 1, &item) &&
             studio_test_drag(item, target, SDL_BUTTON_LEFT);
    return studio_test_click_at((MtVec2){(v.x + 8) / d, (v.y + 8) / d});
  }
  const uint64_t picked =
      a->selected < a->scene.count ? a->scene.nodes[a->selected].id : 0;
  printf("step=%d picked=%llu\n", step, (unsigned long long)picked);
  if (step == 5)
    return a->selected == SIZE_MAX && studio_test_click_at(target);
  if (step == 6)
    return picked == 9 && studio_test_hit(s, VISIBLE, 8, &item) &&
           studio_test_click_at(item);
  if (step == 7)
    return a->scene.count == 9 && !a->scene.nodes[8].visible &&
           studio_test_click_at(target);
  return step == 8 && picked == 8;
}
