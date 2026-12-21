#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>
#include <stdlib.h>

static bool nearf(float a, float b) { return fabsf(a - b) < 1e-4f; }

static MtAabb3 node_aabb(const MtScene3 *scene, size_t idx) {
  MtMat4 world = {0};
  if (mt_scene3_world_matrix(scene, idx, &world) != MT_SUCCESS)
    return (MtAabb3){0};
  const MtVec3 center = {world.m[12], world.m[13], world.m[14]};
  const MtVec3 half = {scene->nodes[idx].scale.x * 0.5f,
                       scene->nodes[idx].scale.y * 0.5f,
                       scene->nodes[idx].scale.z * 0.5f};
  return (MtAabb3){
      .min = {center.x - half.x, center.y - half.y, center.z - half.z},
      .max = {center.x + half.x, center.y + half.y, center.z + half.z}};
}

static int pick_nearest(const MtScene3 *scene, MtRay3 ray, float *out_dist) {
  int best = -1;
  float best_d = ray.max_dist + 1.0f;
  for (size_t i = 0; i < scene->count; ++i) {
    MtRayHit3 hit = {0};
    if (mt_raycast_aabb3(ray, node_aabb(scene, i), &hit) == MT_SUCCESS &&
        hit.hit && hit.distance < best_d) {
      best = (int)i;
      best_d = hit.distance;
    }
  }
  if (out_dist && best >= 0)
    *out_dist = best_d;
  return best;
}

int main(void) {
  MtScene3 scene = {0};
  if (mt_scene3_init(&scene) != MT_SUCCESS)
    return EXIT_FAILURE;

  /* Arka küp önce eklenir; seçim ekleme sırasına değil mesafeye bağlı olmalı.
   */
  const MtQuat id_q = {0.0f, 0.0f, 0.0f, 1.0f};
  MtScene3Node back = {.name = "ArkaKup",
                       .parent = -1,
                       .position = {0.0f, 0.0f, -3.0f},
                       .rotation = id_q,
                       .scale = {1.0f, 1.0f, 1.0f}};
  MtScene3Node front = {.name = "OnKup",
                        .parent = -1,
                        .position = {0.0f, 0.0f, 0.0f},
                        .rotation = id_q,
                        .scale = {1.0f, 1.0f, 1.0f}};
  size_t back_idx = 0, front_idx = 0;
  if (mt_scene3_add_node(&scene, &back, &back_idx) != MT_SUCCESS ||
      mt_scene3_add_node(&scene, &front, &front_idx) != MT_SUCCESS)
    return EXIT_FAILURE;

  const MtRay3 ray = {.origin = {0.0f, 0.0f, 5.0f},
                      .direction = {0.0f, 0.0f, -1.0f},
                      .max_dist = 100.0f};
  float dist = 0.0f;

  /* 1. Örtüşen iki küpte öndeki küp seçilmeli (mesafe = 4.5). */
  if (pick_nearest(&scene, ray, &dist) != (int)front_idx || !nearf(dist, 4.5f))
    return EXIT_FAILURE;

  /* 2. Öndeki küpü taşı (önceki konumu geri alma için sakla). */
  const MtVec3 saved_pos = scene.nodes[front_idx].position;
  scene.nodes[front_idx].position.x = 2.5f;
  if (pick_nearest(&scene, ray, &dist) != (int)back_idx || !nearf(dist, 7.5f))
    return EXIT_FAILURE;

  /* 3. Dönüşümü geri al -> öndeki küp tekrar seçilmeli. */
  scene.nodes[front_idx].position = saved_pos;
  if (pick_nearest(&scene, ray, &dist) != (int)front_idx || !nearf(dist, 4.5f))
    return EXIT_FAILURE;

  /* 4. Kamerayı yaklaştır ve öndeki küpü döndür. */
  if (mt_quat_from_axis_angle((MtVec3){0.0f, 1.0f, 0.0f}, 0.785398f,
                              &scene.nodes[front_idx].rotation) != MT_SUCCESS)
    return EXIT_FAILURE;
  MtMat4 world = {0};
  if (mt_scene3_world_matrix(&scene, front_idx, &world) != MT_SUCCESS ||
      !nearf(world.m[12], 0.0f) || !nearf(world.m[14], 0.0f))
    return EXIT_FAILURE;
  const MtRay3 near_ray = {.origin = {0.0f, 0.0f, 2.5f},
                           .direction = {0.0f, 0.0f, -1.0f},
                           .max_dist = 100.0f};
  if (pick_nearest(&scene, near_ray, &dist) != (int)front_idx ||
      !nearf(dist, 2.0f))
    return EXIT_FAILURE;

  puts("pick3d_ok front=1 back=0 undo=1 near_dist=2.00");
  return EXIT_SUCCESS;
}
