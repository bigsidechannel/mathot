#include <mathot/mathot.h>
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  enum { W = 64, H = 64 };
  uint8_t *rgba = calloc((size_t)W * (size_t)H * 4U, sizeof(uint8_t));
  float *depth = calloc((size_t)W * (size_t)H, sizeof(float));
  if (!rgba || !depth) {
    free(rgba);
    free(depth);
    return 1;
  }

  MtRender3Target target = {
      .width = W,
      .height = H,
      .rgba = rgba,
      .depth = depth,
  };
  if (mt_render3_clear(&target, (MtColor){0.05F, 0.07F, 0.12F, 1.0F}) !=
      MT_SUCCESS) {
    free(rgba);
    free(depth);
    return 2;
  }

  const MtCamera3 cam = {
      .position = {0.0F, 0.0F, 3.0F},
      .target = {0.0F, 0.0F, 0.0F},
      .up = {0.0F, 1.0F, 0.0F},
      .fov_radians = 1.0471975F,
      .aspect = 1.0F,
      .near_plane = 0.1F,
      .far_plane = 20.0F,
  };
  const MtMesh3 cube = mt_mesh3_unit_cube();
  const MtDirLight3 light = {
      .direction = {0.4F, 0.7F, 0.6F},
      .color = {1.0F, 1.0F, 1.0F, 1.0F},
      .intensity = 1.0F,
      .ambient = 0.2F,
  };

  /* Once yakin yesil kup, sonra uzak kirmizi kup ciz: Z-buffer yakin yesili
     korumali */
  MtMat4 near_model = mt_mat4_identity();
  near_model.m[14] = 0.5F;
  const MtDraw3Params near_p = {
      .model = near_model,
      .material = {{0.1F, 0.9F, 0.3F, 1.0F}, 0.2F, 0.4F},
      .light = light,
  };
  MtMat4 far_model = mt_mat4_identity();
  far_model.m[14] = -0.8F;
  const MtDraw3Params far_p = {
      .model = far_model,
      .material = {{0.95F, 0.1F, 0.1F, 1.0F}, 0.2F, 0.4F},
      .light = light,
  };

  if (mt_render3_draw_mesh(&target, &cam, &cube, &near_p) != MT_SUCCESS ||
      mt_render3_draw_mesh(&target, &cam, &cube, &far_p) != MT_SUCCESS) {
    free(rgba);
    free(depth);
    return 3;
  }

  /* Merkez piksel yakin yesil kupten gelmeli (G > R) ve derinlik < 1.0 */
  const size_t center = ((size_t)(H / 2) * (size_t)W) + (size_t)(W / 2);
  const uint8_t cr = rgba[(center * 4U) + 0U];
  const uint8_t cg = rgba[(center * 4U) + 1U];
  if (!(depth[center] < 1.0F && cg > cr)) {
    fputs("render3: Z-buffer veya PBR golgeleme beklenen sonucu vermedi\n",
          stderr);
    free(rgba);
    free(depth);
    return 4;
  }

  /* v1.21.0: .glb 3B ag yazma, yukleme ve cizme gidis-donusu */
  const char *glb_path = "mathot_test_cube.glb";
  if (mt_gltf_mesh_write_glb(&cube, glb_path) != MT_SUCCESS) {
    free(rgba);
    free(depth);
    return 5;
  }
  MtOwnedMesh3 loaded = {0};
  if (mt_gltf_mesh_load_glb(glb_path, &loaded) != MT_SUCCESS ||
      loaded.vertex_count != cube.vertex_count ||
      loaded.index_count != cube.index_count) {
    (void)remove(glb_path);
    mt_gltf_mesh_free(&loaded);
    free(rgba);
    free(depth);
    return 6;
  }
  const MtMesh3 loaded_view = {
      .vertices = loaded.vertices,
      .vertex_count = loaded.vertex_count,
      .indices = loaded.indices,
      .index_count = loaded.index_count,
  };
  if (mt_render3_clear(&target, (MtColor){0.02F, 0.02F, 0.04F, 1.0F}) !=
          MT_SUCCESS ||
      mt_render3_draw_mesh(&target, &cam, &loaded_view, &near_p) !=
          MT_SUCCESS ||
      depth[center] >= 1.0F) {
    (void)remove(glb_path);
    mt_gltf_mesh_free(&loaded);
    free(rgba);
    free(depth);
    return 7;
  }
  (void)remove(glb_path);
  mt_gltf_mesh_free(&loaded);

  free(rgba);
  free(depth);
  return 0;
}
