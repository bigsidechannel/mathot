#include <math.h>
#include <mathot/scene3.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1e-3f; }

static void write_u32_le(uint8_t *dst, uint32_t v) {
  dst[0] = (uint8_t)(v & 0xffU);
  dst[1] = (uint8_t)((v >> 8U) & 0xffU);
  dst[2] = (uint8_t)((v >> 16U) & 0xffU);
  dst[3] = (uint8_t)((v >> 24U) & 0xffU);
}

int main(void) {
  /* 1. Gecerli bir glTF 2.0 ikili (.glb) belgesi olustur ve incele. */
  const char *json =
      "{\"asset\":{\"version\":\"2.0\"},\"scenes\":[{\"nodes\":[0]}],"
      "\"nodes\":[{\"name\":\"Govde\",\"children\":[1],\"mesh\":0},"
      "{\"name\":\"Kol\",\"mesh\":0}],"
      "\"meshes\":[{\"primitives\":[{\"material\":0}]}],"
      "\"materials\":[{\"name\":\"Metal\"}]}";
  const size_t raw_json = strlen(json);
  const size_t pad_json = (raw_json + 3U) & ~3U;
  const uint32_t bin_len = 16U;
  const uint32_t total = 12U + 8U + (uint32_t)pad_json + 8U + bin_len;

  uint8_t glb[512];
  if (total > sizeof(glb))
    return EXIT_FAILURE;
  memset(glb, 0, total);
  write_u32_le(glb + 0, 0x46546C67U); /* "glTF" */
  write_u32_le(glb + 4, 2U);
  write_u32_le(glb + 8, total);
  write_u32_le(glb + 12, (uint32_t)pad_json);
  write_u32_le(glb + 16, 0x4E4F534AU); /* "JSON" */
  memcpy(glb + 20, json, raw_json);
  for (size_t i = raw_json; i < pad_json; ++i)
    glb[20 + i] = ' ';
  const size_t bin_off = 20U + pad_json;
  write_u32_le(glb + bin_off + 0, bin_len);
  write_u32_le(glb + bin_off + 4, 0x004E4942U); /* "BIN\0" */

  MtGltfInfo info = {0};
  if (mt_gltf_inspect(glb, total, &info) != MT_SUCCESS)
    return EXIT_FAILURE;
  if (info.version != 2U || info.total_bytes != total ||
      info.json_bytes != (uint32_t)pad_json || info.bin_bytes != bin_len ||
      !info.has_scenes || !info.has_nodes || !info.has_meshes ||
      !info.has_materials)
    return EXIT_FAILURE;

  /* 2. Bozuk sihirli sayi ve kesik dosya guvenle reddedilmeli. */
  uint8_t bad[32];
  memcpy(bad, glb, sizeof(bad));
  write_u32_le(bad, 0xDEADBEEFU);
  if (mt_gltf_inspect(bad, sizeof(bad), &info) == MT_SUCCESS)
    return EXIT_FAILURE;
  if (mt_gltf_inspect(glb, 10U, &info) == MT_SUCCESS)
    return EXIT_FAILURE;

  /* 3. 3B dugum hiyerarsisi, eksen/olcek donusumu ve malzeme baglantisi. */
  MtScene3 scene = {0};
  if (mt_scene3_init(&scene) != MT_SUCCESS)
    return EXIT_FAILURE;

  MtQuat rot_y90 = {0, 0, 0, 1};
  const float pi_half = 1.57079632679f;
  if (mt_quat_from_axis_angle((MtVec3){0.0f, 1.0f, 0.0f}, pi_half, &rot_y90) !=
      MT_SUCCESS)
    return EXIT_FAILURE;

  const MtScene3Node parent_node = {
      .name = "Govde",
      .parent = -1,
      .position = {2.0f, 1.0f, 0.0f},
      .rotation = rot_y90,
      .scale = {2.0f, 2.0f, 2.0f},
      .material = {.base_color = {0.8f, 0.2f, 0.2f, 1.0f},
                   .metallic = 0.8f,
                   .roughness = 0.2f}};
  const MtScene3Node child_node = {
      .name = "Kol",
      .parent = 0,
      .position = {1.0f, 0.0f, 0.0f},
      .rotation = {0.0f, 0.0f, 0.0f, 1.0f},
      .scale = {0.5f, 0.5f, 0.5f},
      .material = {.base_color = {0.2f, 0.7f, 0.9f, 1.0f},
                   .metallic = 0.1f,
                   .roughness = 0.7f}};

  size_t idx_parent = 99, idx_child = 99;
  if (mt_scene3_add_node(&scene, &parent_node, &idx_parent) != MT_SUCCESS ||
      mt_scene3_add_node(&scene, &child_node, &idx_child) != MT_SUCCESS ||
      idx_parent != 0 || idx_child != 1)
    return EXIT_FAILURE;

  MtMat4 world = {0};
  if (mt_scene3_world_matrix(&scene, idx_child, &world) != MT_SUCCESS)
    return EXIT_FAILURE;

  /* Sutun-oncelikli 4x4 matriste oteleme m[12..14]. +X -> -Z (Y +90 deg) * 2.
   */
  const float wx = world.m[12];
  const float wy = world.m[13];
  const float wz = world.m[14];
  if (!nearf(wx, 2.0f) || !nearf(wy, 1.0f) || !nearf(wz, -2.0f)) {
    fprintf(stderr, "Beklenen (2,1,-2), gelen (%.2f,%.2f,%.2f)\n", (double)wx,
            (double)wy, (double)wz);
    return EXIT_FAILURE;
  }
  if (!nearf(scene.nodes[idx_parent].material.metallic, 0.8f) ||
      !nearf(scene.nodes[idx_child].material.roughness, 0.7f))
    return EXIT_FAILURE;

  /* 4. Dongusel ust dugum guvenle reddedilmeli. */
  scene.nodes[idx_parent].parent = (int32_t)idx_child;
  if (mt_scene3_world_matrix(&scene, idx_child, &world) == MT_SUCCESS)
    return EXIT_FAILURE;

  printf("scene3_glb_ok glb_v=%u bin=%u child_world=(%.2f,%.2f,%.2f) "
         "cycle_rejected=1\n",
         info.version, info.bin_bytes, (double)wx, (double)wy, (double)wz);
  return EXIT_SUCCESS;
}
