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
  MtWindow *win = NULL;
  MtRenderer *ren = NULL;
  bool ok =
      mt_window_create((MtWindowConfig){"mathot 3D GPU PBR Cube", 960, 540},
                       &win) == MT_SUCCESS &&
      mt_renderer_create(win, &ren) == MT_SUCCESS;

  const MtMesh3 cube = mt_mesh3_unit_cube();
  const MtCamera3 cam = {
      .position = {0.0F, 0.35F, 2.8F},
      .target = {0.0F, 0.0F, 0.0F},
      .up = {0.0F, 1.0F, 0.0F},
      .fov_radians = 1.0471975F,
      .aspect = 960.0F / 540.0F,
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
    const MtDraw3Params planet = {
        .model = rot_yx((MtVec2){0.45F + (0.25F * sinf(t)), t * 1.1F}),
        .material = {{0.24F, 0.78F, 0.92F, 1.0F}, 0.35F, 0.30F},
        .light = light,
    };
    MtMat4 moon_m = rot_yx((MtVec2){t * 1.7F, t * 2.1F});
    moon_m.m[0] *= 0.32F;
    moon_m.m[1] *= 0.32F;
    moon_m.m[2] *= 0.32F;
    moon_m.m[4] *= 0.32F;
    moon_m.m[5] *= 0.32F;
    moon_m.m[6] *= 0.32F;
    moon_m.m[8] *= 0.32F;
    moon_m.m[9] *= 0.32F;
    moon_m.m[10] *= 0.32F;
    moon_m.m[12] = 1.25F * cosf(t * 1.4F);
    moon_m.m[13] = 0.25F * sinf(t * 1.4F);
    moon_m.m[14] = 1.25F * sinf(t * 1.4F);
    const MtDraw3Params moon = {
        .model = moon_m,
        .material = {{0.98F, 0.72F, 0.25F, 1.0F}, 0.55F, 0.25F},
        .light = light,
    };

    ok = mt_renderer_mesh3(ren, &cam, &cube, &planet) == MT_SUCCESS &&
         mt_renderer_mesh3(ren, &cam, &cube, &moon) == MT_SUCCESS &&
         mt_ui_text(ren, (MtVec2){16.0F, 16.0F}, 2.0F,
                    "mathot 3D GPU PBR + Z-Buffer (Vulkan 1.3)",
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
