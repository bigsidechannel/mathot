#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int render_pair(MtRender3Target *target, const MtCamera3 *cam,
                       const MtMesh3 *cube, const MtDraw3Params draws[2]) {
  const MtColor bg = {0.04F, 0.06F, 0.10F, 1.0F};
  if (mt_render3_clear(target, bg) != MT_SUCCESS)
    return 0;
  if (mt_render3_draw_mesh(target, cam, cube, &draws[0]) != MT_SUCCESS)
    return 0;
  if (mt_render3_draw_mesh(target, cam, cube, &draws[1]) != MT_SUCCESS)
    return 0;
  return 1;
}

int main(void) {
  const uint32_t width = 128U;
  const uint32_t height = 128U;
  const size_t px_count = (size_t)width * (size_t)height;
  const size_t rgba_bytes = px_count * 4U;

  uint8_t *rgba_a = calloc(rgba_bytes, sizeof(uint8_t));
  float *depth_a = calloc(px_count, sizeof(float));
  uint8_t *rgba_b = calloc(rgba_bytes, sizeof(uint8_t));
  float *depth_b = calloc(px_count, sizeof(float));
  if (!rgba_a || !depth_a || !rgba_b || !depth_b) {
    free(rgba_a);
    free(depth_a);
    free(rgba_b);
    free(depth_b);
    return 1;
  }

  MtRender3Target target_a = {
      .width = width, .height = height, .rgba = rgba_a, .depth = depth_a};
  MtRender3Target target_b = {
      .width = width, .height = height, .rgba = rgba_b, .depth = depth_b};

  const MtCamera3 cam = {
      .position = {0.0F, 0.0F, 3.2F},
      .target = {0.0F, 0.0F, 0.0F},
      .up = {0.0F, 1.0F, 0.0F},
      .fov_radians = 1.0471975F,
      .aspect = 1.0F,
      .near_plane = 0.1F,
      .far_plane = 20.0F,
  };
  const MtMesh3 cube = mt_mesh3_unit_cube();
  const MtDirLight3 light = {
      .direction = {0.2F, 0.4F, 0.9F},
      .color = {1.0F, 1.0F, 1.0F, 1.0F},
      .intensity = 1.0F,
      .ambient = 0.15F,
  };

  MtMat4 near_model = mt_mat4_identity();
  near_model.m[14] = 0.4F;
  const MtDraw3Params near_p = {
      .model = near_model,
      .material = {{0.15F, 0.85F, 0.25F, 1.0F}, 0.2F, 0.35F},
      .light = light,
  };

  MtMat4 far_model = mt_mat4_identity();
  far_model.m[14] = -1.2F;
  const MtDraw3Params far_p = {
      .model = far_model,
      .material = {{0.90F, 0.15F, 0.15F, 1.0F}, 0.2F, 0.35F},
      .light = light,
  };

  /* Z-buffer sira bagimsizligi: (uzak -> yakin) == (yakin -> uzak) */
  const MtDraw3Params far_then_near[2] = {far_p, near_p};
  const MtDraw3Params near_then_far[2] = {near_p, far_p};
  int ok = render_pair(&target_a, &cam, &cube, far_then_near) &&
           render_pair(&target_b, &cam, &cube, near_then_far);
  if (ok && memcmp(rgba_a, rgba_b, rgba_bytes) != 0)
    ok = 0;
  for (size_t i = 0; ok && i < px_count; ++i) {
    if (fabsf(depth_a[i] - depth_b[i]) > 1e-5F)
      ok = 0;
  }

  /* Merkez piksel yakin yesil kupten gelmeli (G > R) */
  const size_t center =
      ((size_t)(height / 2U) * (size_t)width) + (size_t)(width / 2U);
  if (ok && !(depth_a[center] < 1.0F &&
              rgba_a[(center * 4U) + 1U] > rgba_a[(center * 4U) + 0U])) {
    ok = 0;
  }

  /* Yuzey normali aydinlatma tepkisi: isiga bakan vs karanlik arka yuz */
  const MtVec3 view_dir = {0.0F, 0.0F, 1.0F};
  const MtColor lit =
      mt_pbr_shade((MtVec3){0.0F, 0.0F, 1.0F}, view_dir, &far_p);
  const MtColor dark =
      mt_pbr_shade((MtVec3){0.0F, 0.0F, -1.0F}, view_dir, &far_p);
  const float lit_ratio = dark.r > 1e-4F ? (lit.r / dark.r) : 0.0F;
  if (ok && !(lit.r > dark.r * 2.0F))
    ok = 0;

  /* Gecersiz hedef reddi */
  MtRender3Target bad = {
      .width = 0U, .height = 16U, .rgba = NULL, .depth = NULL};
  const int invalid_rejected =
      mt_render3_clear(&bad, (MtColor){0.0F, 0.0F, 0.0F, 1.0F}) ==
                  MT_ERROR_INVALID_ARGUMENT &&
              mt_render3_draw_mesh(&bad, &cam, &cube, &near_p) ==
                  MT_ERROR_INVALID_ARGUMENT
          ? 1
          : 0;
  if (!invalid_rejected)
    ok = 0;

  free(rgba_a);
  free(depth_a);
  free(rgba_b);
  free(depth_b);

  if (!ok) {
    fputs("render3_quality: derinlik veya aydinlatma dogrulamasi basarisiz\n",
          stderr);
    return 2;
  }

  printf("render3_quality_ok z_order_match=1 lit_ratio=%.2f "
         "invalid_rejected=%d\n",
         (double)lit_ratio, invalid_rejected);
  return 0;
}
