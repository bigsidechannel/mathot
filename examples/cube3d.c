#include <math.h>
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static MtMat4 rot_yx(MtVec2 angles) {
  const float cy = cosf(angles.y);
  const float sy = sinf(angles.y);
  const float cx = cosf(angles.x);
  const float sx = sinf(angles.x);
  MtMat4 ry = mt_mat4_identity();
  ry.m[0] = cy;
  ry.m[2] = -sy;
  ry.m[8] = sy;
  ry.m[10] = cy;
  MtMat4 rx = mt_mat4_identity();
  rx.m[5] = cx;
  rx.m[6] = sx;
  rx.m[9] = -sx;
  rx.m[10] = cx;
  return mt_mat4_mul(ry, rx);
}

int main(int argc, char **argv) {
  const bool test_mode = (argc == 2 && strcmp(argv[1], "--test") == 0);
  enum { FB_W = 320, FB_H = 180 };

  uint8_t *rgba = calloc((size_t)FB_W * (size_t)FB_H * 4U, sizeof(uint8_t));
  float *depth = calloc((size_t)FB_W * (size_t)FB_H, sizeof(float));
  if (!rgba || !depth) {
    free(rgba);
    free(depth);
    return EXIT_FAILURE;
  }

  MtWindow *win = NULL;
  MtRenderer *ren = NULL;
  bool ok = mt_window_create((MtWindowConfig){"mathot 3D PBR Cube", 960, 540},
                             &win) == MT_SUCCESS &&
            mt_renderer_create(win, &ren) == MT_SUCCESS;

  MtRender3Target target = {FB_W, FB_H, rgba, depth};
  const MtMesh3 cube = mt_mesh3_unit_cube();
  const MtCamera3 cam = {
      .position = {0.0F, 0.3F, 2.8F},
      .target = {0.0F, 0.0F, 0.0F},
      .up = {0.0F, 1.0F, 0.0F},
      .fov_radians = 1.0471975F,
      .aspect = (float)FB_W / (float)FB_H,
      .near_plane = 0.1F,
      .far_plane = 20.0F,
  };
  const MtDirLight3 light = {
      .direction = {0.5F, 0.8F, 0.6F},
      .color = {1.0F, 0.98F, 0.92F, 1.0F},
      .intensity = 1.1F,
      .ambient = 0.22F,
  };

  bool closed = false;
  const uint64_t start = mt_time_ns();
  uint32_t frames = 0;

  while (ok && !closed) {
    MtEvent ev;
    while (mt_window_poll(win, &ev)) {
      if (ev.type == MT_EVENT_CLOSE) {
        closed = true;
      }
    }
    if (closed) {
      break;
    }

    const float t = (float)(mt_time_ns() - start) * 1e-9F;
    const MtDraw3Params params = {
        .model = rot_yx((MtVec2){0.45F + (0.25F * sinf(t)), t * 1.1F}),
        .material = {{0.24F, 0.78F, 0.92F, 1.0F}, 0.35F, 0.30F},
        .light = light,
    };

    MtTexture tex = {0};
    ok =
        mt_render3_clear(&target, (MtColor){0.04F, 0.06F, 0.11F, 1.0F}) ==
            MT_SUCCESS &&
        mt_render3_draw_mesh(&target, &cam, &cube, &params) == MT_SUCCESS &&
        mt_texture_create(ren, (MtImage){FB_W, FB_H, rgba}, &tex) == MT_SUCCESS;
    if (ok) {
      const MtSprite quad = {
          .texture = tex,
          .center = {480.0F, 270.0F},
          .size = {960.0F, 540.0F},
          .tint = {1.0F, 1.0F, 1.0F, 1.0F},
          .screen_space = true,
      };
      const MtCamera2 cam2 = {.zoom = 1.0F};
      ok = mt_renderer_sprites(ren, cam2, &quad, 1U) == MT_SUCCESS &&
           mt_ui_text(ren, (MtVec2){16.0F, 16.0F}, 2.0F,
                      "mathot 3D PBR + Vulkan",
                      (MtColor){0.92F, 0.96F, 1.0F, 1.0F}) == MT_SUCCESS &&
           mt_renderer_present(ren, (MtColor){0.04F, 0.06F, 0.11F, 1.0F}) ==
               MT_SUCCESS;
      mt_texture_release(ren, tex);
    }

    if (test_mode && ++frames >= 4U) {
      break;
    }
    mt_delay_ms(16);
  }

  mt_renderer_destroy(ren);
  mt_window_destroy(win);
  free(rgba);
  free(depth);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
