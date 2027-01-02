#include <mathot/mathot.h>
#include "check.h"
#include <string.h>

typedef struct {
  MtScenes *scenes;
  MtResources *resources;
  MtAsset asset;
  unsigned steps, presses, exits;
  bool fail;
#ifdef MATHOT_HAS_GRAPHICS
  MtRenderer *renderer;
  MtTexture texture;
#endif
} State;

static MtResult enter(MtSceneScope *scope, void *user) {
  State *state = user;
  CHECK(mt_scene_acquire(scope, "images/red.png", MT_ASSET_IMAGE,
                         &state->asset) == MT_SUCCESS);
  if (state->fail) {
    MtAsset missing;
    return mt_scene_acquire(scope, "images/missing.png", MT_ASSET_IMAGE,
                            &missing);
  }
#ifdef MATHOT_HAS_GRAPHICS
  if (state->renderer)
    return mt_texture_create(state->renderer,
                             *mt_asset_image(state->resources, state->asset),
                             &state->texture);
#endif
  return MT_SUCCESS;
}

static void leave(void *user) {
  State *state = user;
  CHECK(mt_asset_image(state->resources, state->asset));
#ifdef MATHOT_HAS_GRAPHICS
  if (state->texture.id)
    CHECK(mt_texture_release(state->renderer, state->texture) == MT_SUCCESS);
#endif
  ++state->exits;
}

static void handle_step(void *user, const MtStep *step) {
  State *state = user;
  ++state->steps;
  state->presses += step->actions[0].presses;
  CHECK(mt_scenes_switch(state->scenes, "second") == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_scenes_step(state->scenes, step) == MT_ERROR_INVALID_ARGUMENT);
  mt_scenes_destroy(state->scenes);
}

#ifdef MATHOT_HAS_GRAPHICS
static void queue(State *state, MtCamera2 camera) {
  const MtColor white = {1, 1, 1, 1};
  MtSprite world = {.texture = state->texture, .size = {40, 40}, .tint = white};
  CHECK(mt_renderer_sprites(state->renderer, camera, &world, 1) == MT_SUCCESS);
  CHECK(mt_ui_panel(state->renderer, state->texture, (MtRect){13, 15, 36, 21},
                    white) == MT_SUCCESS);
  CHECK(mt_ui_panel(state->renderer, state->texture, (MtRect){13, 15, -1, 21},
                    white) == MT_ERROR_INVALID_ARGUMENT);
}

static void compare(MtRenderer *renderer, MtImage *first) {
  MtImage second;
  CHECK(mt_renderer_capture(renderer, (MtColor){0, 0, 0, 1}, &second) ==
        MT_SUCCESS);
  CHECK(first->rgba && second.rgba && first->width == second.width &&
        first->height == second.height);
  CHECK(second.width >= 300 && second.height >= 180);
  const size_t center =
      (size_t)(second.height / 2) * second.width + second.width / 2;
  CHECK(first->rgba[center * 4] > 230 && second.rgba[center * 4] < 10);
  for (unsigned y = 14; y <= 36; ++y)
    for (unsigned x = 12; x <= 49; ++x) {
      size_t offset = ((size_t)y * second.width + x) * 4;
      bool inside = x >= 13 && x < 49 && y >= 15 && y < 36;
      CHECK((first->rgba[offset] > 230) == inside);
      CHECK(memcmp(first->rgba + offset, second.rgba + offset, 4) == 0);
    }
  CHECK(mt_renderer_wait(renderer) == MT_SUCCESS);
  CHECK(mt_renderer_stats(renderer).textures_destroyed == 1);
  mt_image_free(first);
  mt_image_free(&second);
}
#endif

int main(int argc, char **argv) {
  CHECK(argc == 2 || argc == 3);
  MtVfs *files;
  MtResources *resources;
  CHECK(mt_vfs_open(argv[1], &files) == MT_SUCCESS);
  CHECK(mt_resources_create(files, &resources) == MT_SUCCESS);
  State a = {.resources = resources}, b = a, broken = a;
  broken.fail = true;
#ifdef MATHOT_HAS_GRAPHICS
  MtWindow *window = NULL;
  MtImage before = {0};
  if (argc == 3) {
    CHECK(mt_window_create((MtWindowConfig){.title = "mathot | Scene test",
                                            .width = 320,
                                            .height = 200},
                           &window) == MT_SUCCESS);
    CHECK(mt_renderer_create(window, &a.renderer) == MT_SUCCESS);
    b.renderer = a.renderer;
  }
#endif
  MtScene table[] = {{"first", &a, enter, handle_step, leave},
                     {"second", &b, enter, handle_step, leave},
                     {"broken", &broken, enter, handle_step, leave}};
  MtScene duplicates[] = {table[0], table[0]};
  MtScenes *scenes = NULL;
  CHECK(mt_scenes_create(resources, duplicates, 2, &scenes) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(!scenes);
  CHECK(mt_scenes_create(resources, table, 3, &scenes) == MT_SUCCESS);
  a.scenes = b.scenes = scenes;
  CHECK(!mt_scenes_active(scenes));
  MtInput *input;
  CHECK(mt_input_create(10, &input) == MT_SUCCESS);
  CHECK(mt_input_bind(input, 1, 0) == MT_SUCCESS);
  CHECK(mt_input_push(input, (MtKeyEvent){5, 1, true}) == MT_SUCCESS);
  CHECK(mt_input_push(input, (MtKeyEvent){15, 1, false}) == MT_SUCCESS);
  CHECK(mt_input_push(input, (MtKeyEvent){22, 1, true}) == MT_SUCCESS);
  MtStep step;
  CHECK(mt_input_step(input, 30, &step));
  CHECK(mt_scenes_step(scenes, &step) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_scenes_switch(scenes, "first") == MT_SUCCESS);
  CHECK(mt_scenes_step(scenes, &step) == MT_SUCCESS && a.presses == 1);
  const MtImage *shared = mt_asset_image(resources, a.asset);
  CHECK(shared);
  CHECK(mt_scenes_switch(scenes, "first") == MT_SUCCESS && !a.exits);
  CHECK(mt_scenes_switch(scenes, "unknown") == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_scenes_switch(scenes, "broken") == MT_ERROR_IO);
  CHECK(broken.exits == 1 && !mt_asset_image(resources, broken.asset));
  CHECK(!a.exits && strcmp(mt_scenes_active(scenes), "first") == 0);
  CHECK(mt_asset_image(resources, a.asset) == shared);
#ifdef MATHOT_HAS_GRAPHICS
  if (window) {
    queue(&a, (MtCamera2){.zoom = 1});
    CHECK(mt_renderer_capture(a.renderer, (MtColor){0, 0, 0, 1}, &before) ==
          MT_SUCCESS);
    queue(&a, (MtCamera2){.position = {-48, 0}, .radians = 0.3f, .zoom = 2});
  }
#endif
  CHECK(mt_scenes_switch(scenes, "second") == MT_SUCCESS);
#ifdef MATHOT_HAS_GRAPHICS
  if (window) {
    CHECK(mt_renderer_stats(a.renderer).textures_destroyed == 0);
    CHECK(mt_renderer_background(a.renderer, a.texture) ==
          MT_ERROR_INVALID_ARGUMENT);
    compare(a.renderer, &before);
  }
#endif
  CHECK(a.exits == 1 && !mt_asset_image(resources, a.asset));
  CHECK(mt_asset_image(resources, b.asset) == shared);
  CHECK(mt_scenes_step(scenes, &step) == MT_ERROR_INVALID_ARGUMENT);
  while (mt_input_step(input, 30, &step))
    CHECK(mt_scenes_step(scenes, &step) == MT_SUCCESS);
  CHECK(a.steps == 1 && a.presses == 1 && b.steps == 2 && b.presses == 1);
  CHECK(mt_resources_stats(resources).loaded == 1);
  CHECK(mt_resources_stats(resources).released == 0);
  mt_scenes_destroy(scenes);
  CHECK(b.exits == 1 && !mt_asset_image(resources, b.asset));
  CHECK(mt_resources_stats(resources).released == 1);
#ifdef MATHOT_HAS_GRAPHICS
  if (window) {
    CHECK(mt_renderer_stats(a.renderer).textures_destroyed == 2);
    mt_renderer_destroy(a.renderer);
    mt_window_destroy(window);
  }
#endif
  mt_input_destroy(input);
  mt_resources_destroy(resources);
  mt_vfs_close(files);
  return 0;
}
