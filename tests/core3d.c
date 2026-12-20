#include <math.h>
#include <mathot/mathot.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int near_f(float a, float b) { return fabsf(a - b) < 1e-3F; }

static void write_u32_le(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xFFU);
  p[1] = (uint8_t)((v >> 8U) & 0xFFU);
  p[2] = (uint8_t)((v >> 16U) & 0xFFU);
  p[3] = (uint8_t)((v >> 24U) & 0xFFU);
}

static int test_math3(void) {
  const MtVec3 a = {1.0F, 0.0F, 0.0F};
  const MtVec3 b = {0.0F, 1.0F, 0.0F};
  const MtVec3 c = mt_vec3_cross(a, b);
  if (!near_f(c.x, 0.0F) || !near_f(c.y, 0.0F) || !near_f(c.z, 1.0F)) {
    return 1;
  }

  MtQuat q = {0};
  if (mt_quat_from_axis_angle((MtVec3){0.0F, 0.0F, 1.0F}, 1.5707963F, &q) !=
      MT_SUCCESS) {
    return 2;
  }
  const MtVec3 rot = mt_quat_rotate_vec3(q, (MtVec3){1.0F, 0.0F, 0.0F});
  if (!near_f(rot.x, 0.0F) || !near_f(rot.y, 1.0F) || !near_f(rot.z, 0.0F)) {
    return 3;
  }

  const MtCamera3 cam = {
      .position = {0.0F, 0.0F, 5.0F},
      .target = {0.0F, 0.0F, 0.0F},
      .up = {0.0F, 1.0F, 0.0F},
      .fov_radians = 1.0471975F,
      .aspect = 16.0F / 9.0F,
      .near_plane = 0.1F,
      .far_plane = 100.0F,
  };
  bool vis_in = false;
  bool vis_out = true;
  if (mt_camera3_in_frustum(&cam, (MtVec3){0.0F, 0.0F, 0.0F}, 0.5F, &vis_in) !=
          MT_SUCCESS ||
      !vis_in) {
    return 4;
  }
  if (mt_camera3_in_frustum(&cam, (MtVec3){0.0F, 0.0F, 20.0F}, 0.5F,
                            &vis_out) != MT_SUCCESS ||
      vis_out) {
    return 5;
  }
  return 0;
}

static int test_physics3(void) {
  const MtAabb3 box1 = {{0.0F, 0.0F, 0.0F}, {2.0F, 2.0F, 2.0F}};
  const MtAabb3 box2 = {{1.5F, 1.5F, 1.5F}, {3.0F, 3.0F, 3.0F}};
  bool hit = false;
  if (mt_collide_aabb3(box1, box2, &hit) != MT_SUCCESS || !hit) {
    return 1;
  }

  const MtSphere3 s1 = {{0.0F, 0.0F, 0.0F}, 1.0F};
  const MtSphere3 s2 = {{3.0F, 0.0F, 0.0F}, 1.0F};
  if (mt_collide_sphere3(s1, s2, &hit) != MT_SUCCESS || hit) {
    return 2;
  }

  const MtRay3 ray = {{-5.0F, 1.0F, 1.0F}, {1.0F, 0.0F, 0.0F}, 20.0F};
  MtRayHit3 rhit = {0};
  if (mt_raycast_aabb3(ray, box1, &rhit) != MT_SUCCESS || !rhit.hit ||
      !near_f(rhit.distance, 5.0F) || !near_f(rhit.normal.x, -1.0F)) {
    return 3;
  }

  const MtRay3 sray = {{-4.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, 10.0F};
  if (mt_raycast_sphere3(sray, s1, &rhit) != MT_SUCCESS || !rhit.hit ||
      !near_f(rhit.distance, 3.0F) || !near_f(rhit.normal.x, -1.0F)) {
    return 4;
  }
  return 0;
}

static int test_scene3_and_gltf(void) {
  MtScene3 scene = {0};
  if (mt_scene3_init(&scene) != MT_SUCCESS) {
    return 1;
  }

  const MtScene3Node root = {
      .name = "kok",
      .parent = -1,
      .position = {10.0F, 0.0F, 0.0F},
      .rotation = {0.0F, 0.0F, 0.0F, 1.0F},
      .scale = {1.0F, 1.0F, 1.0F},
      .material = {{1.0F, 1.0F, 1.0F, 1.0F}, 0.2F, 0.6F},
  };
  size_t root_id = 0;
  if (mt_scene3_add_node(&scene, &root, &root_id) != MT_SUCCESS) {
    return 2;
  }

  const MtScene3Node child = {
      .name = "alt",
      .parent = (int32_t)root_id,
      .position = {0.0F, 5.0F, 0.0F},
      .rotation = {0.0F, 0.0F, 0.0F, 1.0F},
      .scale = {2.0F, 2.0F, 2.0F},
      .material = {{0.8F, 0.2F, 0.2F, 1.0F}, 0.8F, 0.3F},
  };
  size_t child_id = 0;
  if (mt_scene3_add_node(&scene, &child, &child_id) != MT_SUCCESS) {
    return 3;
  }

  MtMat4 world = {0};
  if (mt_scene3_world_matrix(&scene, child_id, &world) != MT_SUCCESS) {
    return 4;
  }
  if (!near_f(world.m[12], 10.0F) || !near_f(world.m[13], 5.0F) ||
      !near_f(world.m[0], 2.0F)) {
    return 5;
  }

  /* Minimal gecerli glTF 2.0 (.glb) paketi: JSON + BIN */
  const char *json = "{\"asset\":{\"version\":\"2.0\"},\"scenes\":[{}],"
                     "\"nodes\":[{}],\"meshes\":[{}],\"materials\":[{}]}   ";
  const uint32_t jlen = (uint32_t)strlen(json);
  const uint32_t blen = 8U;
  const uint32_t total = 12U + 8U + jlen + 8U + blen;
  uint8_t glb[256] = {0};
  write_u32_le(glb + 0U, 0x46546C67U); /* glTF */
  write_u32_le(glb + 4U, 2U);
  write_u32_le(glb + 8U, total);
  write_u32_le(glb + 12U, jlen);
  write_u32_le(glb + 16U, 0x4E4F534AU); /* JSON */
  for (uint32_t i = 0; i < jlen; ++i) {
    glb[20U + i] = (uint8_t)json[i];
  }
  const uint32_t bin_off = 20U + jlen;
  write_u32_le(glb + bin_off, blen);
  write_u32_le(glb + bin_off + 4U, 0x004E4942U); /* BIN\0 */

  MtGltfInfo info = {0};
  if (mt_gltf_inspect(glb, total, &info) != MT_SUCCESS) {
    return 6;
  }
  if (info.version != 2U || info.json_bytes != jlen || info.bin_bytes != blen ||
      !info.has_scenes || !info.has_nodes || !info.has_meshes ||
      !info.has_materials) {
    return 7;
  }

  /* Bozuk sihirli deger reddedilmeli */
  glb[0] = 'X';
  if (mt_gltf_inspect(glb, total, &info) == MT_SUCCESS) {
    return 8;
  }
  return 0;
}

int main(void) {
  if (test_math3() != 0) {
    fputs("core3d: math3 testi basarisiz\n", stderr);
    return 1;
  }
  if (test_physics3() != 0) {
    fputs("core3d: physics3 testi basarisiz\n", stderr);
    return 2;
  }
  if (test_scene3_and_gltf() != 0) {
    fputs("core3d: scene3/gltf testi basarisiz\n", stderr);
    return 3;
  }
  return 0;
}
