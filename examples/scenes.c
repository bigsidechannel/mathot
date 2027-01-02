#include "overlay.h"
#include <SDL3/SDL_scancode.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

enum { PREVIOUS, NEXT, CONFIRM, INTERVAL_NS = 10000000 };

typedef struct {
  Canvas canvas;
  MtResources *resources;
  MtScenes *scenes;
  MtMenu menu;
  const char *request;
  bool external;
#ifdef MATHOT_HAS_DEBUG
  Overlay overlay;
  struct View *views;
#endif
} Viewer;

typedef struct View {
  Viewer *viewer;
  bool night;
  MtAsset asset;
  MtTexture texture;
} View;

static MtResult load_view(View *view, MtTexture *out) {
  Viewer *v = view->viewer;
  if (!v->external)
    return landscape(v->canvas.renderer, view->night, out);
  const MtImage *image = mt_asset_image(v->resources, view->asset);
  if (!image)
    return MT_ERROR_IO;
  return mt_texture_create(v->canvas.renderer, *image, out);
}

static MtResult enter_view(MtSceneScope *scope, void *user) {
  View *view = user;
  if (view->viewer->external) {
    const char *path = view->night ? "night.png" : "dusk.png";
    MtResult result =
        mt_scene_acquire(scope, path, MT_ASSET_IMAGE, &view->asset);
    if (result != MT_SUCCESS)
      return result;
  }
  return load_view(view, &view->texture);
}

static void exit_view(void *user) {
  View *view = user;
  if (view->texture.id)
    mt_texture_release(view->viewer->canvas.renderer, view->texture);
  view->texture = (MtTexture){0};
  view->asset = (MtAsset){0};
}

static void update_view(void *user, const MtStep *step) {
  View *view = user;
  Viewer *v = view->viewer;
  bool confirmed;
  if (mt_ui_menu_step(&v->menu, step, &confirmed) == MT_SUCCESS && confirmed)
    v->request = v->menu.selected ? "night" : "dusk";
}

static bool draw(View *view, float time) {
  Viewer *v = view->viewer;
  Canvas c = v->canvas;
  MtFrameStats stats = mt_renderer_stats(c.renderer);
  float width = stats.width ? (float)stats.width : 960;
  float height = stats.height ? (float)stats.height : 540;
  MtCamera2 camera = {
      .position = {16 * sinf(time * 0.4f), 4 * cosf(time * 0.6f)},
      .zoom = fmaxf(width / 640, height / 360) * 1.09f};
  const MtColor ink = {0.004f, 0.008f, 0.024f, 0.93f};
  const MtColor white = {1, 1, 1, 1};
  const MtColor accent = view->night ? (MtColor){0.28f, 1, 0.91f, 1}
                                     : (MtColor){1, 0.64f, 0.28f, 1};
  MtSprite world = {
      .texture = view->texture, .size = {640, 360}, .tint = white};
  if (mt_renderer_sprites(c.renderer, camera, &world, 1) != MT_SUCCESS ||
      mt_ui_panel(c.renderer, c.pixel, (MtRect){32, 32, 44, 4}, accent) !=
          MT_SUCCESS ||
      !label(c, (MtVec2){32, 48}, 2, "MATHOT  /  SCENES", white) ||
      !label(c, (MtVec2){32, 78}, 5, view->night ? "NIGHT" : "DUSK", white))
    return false;
  float y = height - 76;
  for (unsigned i = 0; i < 2; ++i) {
    bool selected = v->menu.selected == i;
    float x = 32 + 132 * (float)i;
    if (mt_ui_panel(c.renderer, c.pixel, (MtRect){x, y, 122, 44},
                    selected ? accent : ink) != MT_SUCCESS ||
        !label(c, (MtVec2){x + 14, y + 15}, 2, i ? "02 NIGHT" : "01 DUSK",
               selected ? ink : white))
      return false;
  }
  return width < 620 || label(c, (MtVec2){width - 320, y + 15}, 2,
                              "< > SELECT   ENTER APPLY", white);
}

static bool setup_input(MtInput **input, bool test) {
  if (mt_input_create(INTERVAL_NS, input) != MT_SUCCESS ||
      mt_input_bind(*input, SDL_SCANCODE_LEFT, PREVIOUS) != MT_SUCCESS ||
      mt_input_bind(*input, SDL_SCANCODE_RIGHT, NEXT) != MT_SUCCESS ||
      mt_input_bind(*input, SDL_SCANCODE_RETURN, CONFIRM) != MT_SUCCESS ||
      mt_input_bind(*input, SDL_SCANCODE_SPACE, CONFIRM) != MT_SUCCESS)
    return false;
  if (!test)
    return true;
  return mt_input_push(*input, (MtKeyEvent){1, SDL_SCANCODE_RIGHT, true}) ==
             MT_SUCCESS &&
         mt_input_push(*input, (MtKeyEvent){INTERVAL_NS + 1,
                                            SDL_SCANCODE_RETURN, true}) ==
             MT_SUCCESS;
}

#ifdef MATHOT_HAS_DEBUG
static MtResult select_scene(void *user, const char *name) {
  Viewer *v = user;
  MtResult result = mt_scenes_switch(v->scenes, name);
  if (result == MT_SUCCESS)
    v->menu.selected = strcmp(name, "night") == 0 ? 1u : 0u;
  return result;
}

static MtResult reload_view(void *user) {
  Viewer *v = user;
  MtResult result = mt_resources_refresh(v->resources);
  if (result != MT_SUCCESS)
    return result;
  View *view =
      &v->views[strcmp(mt_scenes_active(v->scenes), "night") == 0 ? 1 : 0];
  MtTexture replacement;
  result = load_view(view, &replacement);
  if (result == MT_SUCCESS) {
    mt_texture_release(v->canvas.renderer, view->texture);
    view->texture = replacement;
  }
  return result;
}

static bool open_overlay(Viewer *v, View *views) {
  v->views = views;
  MtConsoleActions actions = {v, select_scene, reload_view};
  if (mt_console_create(actions, &v->overlay.console) != MT_SUCCESS)
    return false;
  MtLogger logger = mt_console_logger(v->overlay.console);
  MT_LOG(&logger, MT_LOG_INFO, "example", "open", "SCENES READY");
  puts("F1: console / fps / log / scene dusk / scene night / reload");
  return true;
}

static bool verify_commands(Viewer *v) {
  MtConsole *c = v->overlay.console;
  return mt_console_command(c, "scene unknown") == MT_ERROR_INVALID_ARGUMENT &&
         strcmp(mt_scenes_active(v->scenes), "night") == 0 &&
         mt_console_command(c, "scene dusk") == MT_SUCCESS &&
         strcmp(mt_scenes_active(v->scenes), "dusk") == 0 &&
         mt_console_command(c, "reload") == MT_SUCCESS &&
         mt_console_command(c, "scene night") == MT_SUCCESS &&
         mt_console_command(c, "log") == MT_SUCCESS &&
         mt_console_command(c, "fps") == MT_SUCCESS;
}
#endif

static bool run(MtWindow *window, Viewer *v, View views[2], MtInput *input,
                bool test) {
  const uint64_t start = mt_time_ns();
  MtRenderer *r = v->canvas.renderer;
  for (;;) {
#ifdef MATHOT_HAS_DEBUG
    MtConsole *console = v->overlay.console;
    if (mt_console_begin_frame(console, mt_time_ns()) != MT_SUCCESS)
      return false;
#endif
    MtEvent event;
    while (mt_window_poll(window, &event)) {
      if (event.type == MT_EVENT_CLOSE)
        return !test;
      if (test ||
          (event.type != MT_EVENT_KEY_DOWN && event.type != MT_EVENT_KEY_UP))
        continue;
#ifdef MATHOT_HAS_DEBUG
      // Açılıştan önce basılan oyun tuşlarının bırakılmasını da eşleyiciye
      // ilet.
      if (event.type == MT_EVENT_KEY_DOWN &&
          overlay_key(&v->overlay, event.key))
        continue;
#endif
      uint64_t stamp = event.time_ns > start ? event.time_ns - start : 0;
      if (mt_input_push(input, (MtKeyEvent){stamp, event.key,
                                            event.type == MT_EVENT_KEY_DOWN}) !=
          MT_SUCCESS)
        return false;
    }
    uint64_t frames = mt_renderer_stats(r).frames;
    uint64_t now = test ? frames * INTERVAL_NS : mt_time_ns() - start;
    MtStep step;
    while (mt_input_step(input, now, &step)) {
      if (mt_scenes_step(v->scenes, &step) != MT_SUCCESS)
        return false;
      if (v->request) {
        mt_scenes_switch(v->scenes, v->request);
        v->request = NULL;
      }
    }
#ifdef MATHOT_HAS_DEBUG
    if (test && frames == 3 && !verify_commands(v))
      return false;
#endif
    bool night = strcmp(mt_scenes_active(v->scenes), "night") == 0;
    if (test && (night != (frames >= 2)))
      return false;
    if (!draw(&views[night ? 1 : 0], (float)now * 1e-9f))
      return false;
#ifdef MATHOT_HAS_DEBUG
    if (!overlay_draw(&v->overlay, v->canvas))
      return false;
#endif
    if (mt_renderer_present(r, (MtColor){0, 0, 0, 1}) != MT_SUCCESS)
      return false;
#ifdef MATHOT_HAS_DEBUG
    MtFrameStats end = mt_renderer_stats(r);
    if (end.frames == frames)
      mt_console_cancel_frame(console);
    else if (mt_console_end_frame(console,
                                  (MtFrameEnd){mt_time_ns(), end.draw_calls}) !=
             MT_SUCCESS)
      return false;
#endif
    if (mt_window_minimized(window))
      mt_delay_ms(20);
    if (test && mt_renderer_stats(r).frames >= 6) {
#ifdef MATHOT_HAS_DEBUG
      MtMetrics m = mt_console_metrics(console);
      printf("CPU frame: %.4f ms, %.2f FPS, %u draws\n", m.milliseconds, m.fps,
             m.draw_calls);
      if (m.frames != 6 || m.draw_calls != 2 || m.milliseconds <= 0 ||
          !mt_console_fps_visible(console))
        return false;
#endif
      printf("Scene: %s, draw calls: %u\n", mt_scenes_active(v->scenes),
             mt_renderer_stats(r).draw_calls);
      return mt_renderer_stats(r).draw_calls == 2;
    }
  }
}

int main(int argc, char **argv) {
  bool test = argc > 1 && strcmp(argv[1], "--test") == 0;
  int arg = test ? 2 : 1;
  MtWindow *window = NULL;
  MtVfs *files = NULL;
  MtInput *input = NULL;
  Viewer v = {.menu = {2, 0, PREVIOUS, NEXT, CONFIRM}, .external = argc > arg};
  View views[] = {{.viewer = &v}, {.viewer = &v, .night = true}};
  const MtScene scenes[] = {
      {"dusk", &views[0], enter_view, update_view, exit_view},
      {"night", &views[1], enter_view, update_view, exit_view}};
  uint8_t white[4] = {255, 255, 255, 255};
  bool ok = mt_vfs_open(v.external ? argv[arg] : ".", &files) == MT_SUCCESS &&
            mt_resources_create(files, &v.resources) == MT_SUCCESS &&
            mt_window_create((MtWindowConfig){.title = "mathot | Scenes",
                                              .width = 960,
                                              .height = 540},
                             &window) == MT_SUCCESS &&
            mt_renderer_create(window, &v.canvas.renderer) == MT_SUCCESS &&
            mt_texture_create(v.canvas.renderer, (MtImage){1, 1, white},
                              &v.canvas.pixel) == MT_SUCCESS &&
            setup_input(&input, test) &&
            mt_scenes_create(v.resources, scenes, 2, &v.scenes) == MT_SUCCESS &&
            mt_scenes_switch(v.scenes, "dusk") == MT_SUCCESS &&
#ifdef MATHOT_HAS_DEBUG
            open_overlay(&v, views) &&
#endif
            run(window, &v, views, input, test);
#ifdef MATHOT_HAS_DEBUG
  mt_console_destroy(v.overlay.console);
#endif
  mt_scenes_destroy(v.scenes);
  mt_input_destroy(input);
  if (v.canvas.pixel.id)
    mt_texture_release(v.canvas.renderer, v.canvas.pixel);
  mt_renderer_destroy(v.canvas.renderer);
  mt_window_destroy(window);
  mt_resources_destroy(v.resources);
  mt_vfs_close(files);
  return ok ? 0 : 1;
}
