#include <SDL3/SDL.h>
#include <math.h>
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
  const bool test_mode = (argc == 2 && strcmp(argv[1], "--test") == 0);
  MtWindow *win = NULL;
  MtRenderer *ren = NULL;
  bool ok =
      mt_window_create((MtWindowConfig){"mathot 3D Orbit Scene", 960, 540},
                       &win) == MT_SUCCESS &&
      mt_renderer_create(win, &ren) == MT_SUCCESS;

  const MtMesh3 cube = mt_mesh3_unit_cube();
  MtOrbitCamera3 orbit = {
      .target = {0.0F, 0.0F, 0.0F},
      .yaw = 0.4F,
      .pitch = 0.25F,
      .distance = 3.2F,
      .fov_radians = 1.0471975F,
      .aspect = 960.0F / 540.0F,
      .near_plane = 0.1F,
      .far_plane = 30.0F,
  };
  const MtDirLight3 light = {
      .direction = {0.5F, 0.8F, 0.6F},
      .color = {1.0F, 0.98F, 0.92F, 1.0F},
      .intensity = 1.1F,
      .ambient = 0.22F,
  };

  MtScene3 scene = {0};
  (void)mt_scene3_init(&scene);
  const MtScene3Node planet = {
      .name = "gezegen",
      .parent = -1,
      .position = {0.0F, 0.0F, 0.0F},
      .rotation = {0.0F, 0.0F, 0.0F, 1.0F},
      .scale = {1.0F, 1.0F, 1.0F},
      .material = {{0.24F, 0.78F, 0.92F, 1.0F}, 0.35F, 0.30F},
  };
  const MtScene3Node moon = {
      .name = "uydu",
      .parent = 0,
      .position = {1.45F, 0.2F, 0.0F},
      .rotation = {0.0F, 0.0F, 0.0F, 1.0F},
      .scale = {0.30F, 0.30F, 0.30F},
      .material = {{0.98F, 0.72F, 0.25F, 1.0F}, 0.55F, 0.25F},
  };
  (void)mt_scene3_add_node(&scene, &planet, NULL);
  (void)mt_scene3_add_node(&scene, &moon, NULL);

  bool closed = false;
  bool dragging = false;
  const uint64_t start = mt_time_ns();
  uint32_t frames = 0;

  while (ok && !closed) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT ||
          ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED ||
          (ev.type == SDL_EVENT_KEY_DOWN && ev.key.key == SDLK_ESCAPE)) {
        closed = true;
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                 ev.button.button == SDL_BUTTON_LEFT) {
        dragging = true;
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                 ev.button.button == SDL_BUTTON_LEFT) {
        dragging = false;
      } else if (ev.type == SDL_EVENT_MOUSE_MOTION && dragging) {
        (void)mt_orbit_camera3_rotate(
            &orbit, (MtVec2){-ev.motion.xrel * 0.01F, ev.motion.yrel * 0.01F});
      } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
        (void)mt_orbit_camera3_zoom(&orbit, ev.wheel.y > 0.0F ? 0.9F : 1.1F);
      }
    }
    if (closed) {
      break;
    }

    const float t = (float)(mt_time_ns() - start) * 1e-9F;
    (void)mt_quat_from_axis_angle((MtVec3){0.2F, 1.0F, 0.1F}, t * 1.1F,
                                  &scene.nodes[0].rotation);
    (void)mt_quat_from_axis_angle((MtVec3){0.0F, 1.0F, 0.0F}, t * 2.0F,
                                  &scene.nodes[1].rotation);

    MtCamera3 cam = {0};
    ok = mt_orbit_camera3_to_camera(&orbit, &cam) == MT_SUCCESS &&
         mt_renderer_scene3(ren, &cam, &scene, &cube, light) == MT_SUCCESS &&
         mt_ui_text(ren, (MtVec2){16.0F, 16.0F}, 1.8F,
                    "mathot 3D Scene3 + Orbit Camera (Sol Tik: Dondur, Teker: "
                    "Yakinlas)",
                    (MtColor){0.92F, 0.96F, 1.0F, 1.0F}) == MT_SUCCESS &&
         mt_renderer_present(ren, (MtColor){0.04F, 0.06F, 0.11F, 1.0F}) ==
             MT_SUCCESS;

    if (test_mode && ++frames >= 4U) {
      break;
    }
    mt_delay_ms(16);
  }

  mt_renderer_destroy(ren);
  mt_window_destroy(win);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
