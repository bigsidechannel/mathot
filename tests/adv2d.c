#include <mathot/mathot.h>
#include "check.h"
#include <math.h>

static void check_lighting_skeleton_richtext(void) {
  const MtLight2 light = {
      .position = {0, 0}, .radius = 10.0f, .intensity = 1.0f};
  const MtOccluder2 wall = {.a = {3, -2}, .b = {3, 2}};
  float level = -1.0f;

  /* Engelsiz nokta aydınlık, duvar arkası gölgede (0). */
  CHECK(mt_light2_sample(light, (MtVec2){5, 0}, NULL, 0, &level) == MT_SUCCESS);
  CHECK(fabsf(level - 0.25f) < 1e-4f);
  CHECK(mt_light2_sample(light, (MtVec2){5, 0}, &wall, 1, &level) ==
        MT_SUCCESS);
  CHECK(level == 0.0f);

  /* 2D iskelet çözümü ve poz karışımı */
  const MtBone2 pose_a[2] = {
      {.parent = -1,
       .local = {.scale = {1, 1}, .radians = 0, .translation = {1, 0}}},
      {.parent = 0,
       .local = {.scale = {1, 1}, .radians = 0, .translation = {2, 0}}},
  };
  const MtBone2 pose_b[2] = {
      {.parent = -1,
       .local = {.scale = {1, 1}, .radians = 0, .translation = {3, 0}}},
      {.parent = 0,
       .local = {.scale = {1, 1}, .radians = 0, .translation = {2, 2}}},
  };
  MtBone2 blended[2];
  MtTransform2 world[2];
  CHECK(mt_skeleton2_blend(
            (MtSkeletonBlendSpec){
                .pose_a = pose_a, .pose_b = pose_b, .count = 2, .weight = 0.5f},
            blended) == MT_SUCCESS);
  CHECK(mt_skeleton2_solve(blended, 2, world) == MT_SUCCESS);
  CHECK(fabsf(world[1].translation.x - 4.0f) < 1e-4f &&
        fabsf(world[1].translation.y - 1.0f) < 1e-4f);

  /* Zengin metin satır kırma: [color=...] etiketi genişliğe dahil olmamalı. */
  MtRichTextMetrics m1 = {0};
  MtRichTextMetrics m2 = {0};
  CHECK(mt_richtext_wrap("Merhaba dünya güzel",
                         (MtRichTextLayout){.scale = 1.0f, .max_width = 70.0f},
                         &m1) == MT_SUCCESS);
  CHECK(mt_richtext_wrap("[color=#ff0000]Merhaba[/color] dünya güzel",
                         (MtRichTextLayout){.scale = 1.0f, .max_width = 70.0f},
                         &m2) == MT_SUCCESS);
  CHECK(m1.line_count >= 2 && m1.line_count == m2.line_count);
  CHECK(fabsf(m1.max_width - m2.max_width) < 1e-4f);
}

static void check_raycast_obb_astar_bt(void) {
  /* Raycast AABB */
  MtRayHit2 rhit = {0};
  CHECK(mt_raycast_aabb2(
            (MtRay2){.origin = {-5, 1}, .direction = {1, 0}, .max_dist = 20},
            (MtAabb2){.min = {0, 0}, .max = {4, 4}}, &rhit) == MT_SUCCESS);
  CHECK(rhit.hit && fabsf(rhit.distance - 5.0f) < 1e-4f &&
        fabsf(rhit.normal.x + 1.0f) < 1e-4f);

  /* OBB SAT çarpışma */
  bool hit = false;
  const MtObb2 a = {.center = {0, 0}, .half_extents = {2, 1}, .radians = 0.4f};
  const MtObb2 b = {
      .center = {2.5f, 0}, .half_extents = {1, 1}, .radians = -0.3f};
  const MtObb2 c = {.center = {10, 0}, .half_extents = {1, 1}, .radians = 0.0f};
  CHECK(mt_collide_obb2(a, b, &hit) == MT_SUCCESS && hit);
  CHECK(mt_collide_obb2(a, c, &hit) == MT_SUCCESS && !hit);

  /* A* yol bulma: ortadaki duvarın etrafından dolaşmalı. */
  static const uint32_t grid[16] = {
      0, 1, 0, 0, /* row 0 */
      0, 1, 0, 0, /* row 1 */
      0, 1, 0, 0, /* row 2 */
      0, 0, 0, 0, /* row 3 */
  };
  const MtTilemap2 map = {
      .tiles = grid, .columns = 4, .rows = 4, .tile_size = {1, 1}};
  MtTileCoord path[16];
  size_t len = 0;
  CHECK(mt_astar_tilemap(map, (MtPathQuery){.start = {0, 0}, .goal = {2, 0}},
                         path, 16, &len) == MT_SUCCESS);
  CHECK(len == 9 && path[0].column == 0 && path[0].row == 0 &&
        path[len - 1].column == 2 && path[len - 1].row == 0);

  /* Davranış ağacı */
  const MtBtStatus seq_ok[2] = {MT_BT_SUCCESS, MT_BT_SUCCESS};
  const MtBtStatus sel_ok[2] = {MT_BT_FAILURE, MT_BT_SUCCESS};
  CHECK(mt_bt_sequence(seq_ok, 2) == MT_BT_SUCCESS);
  CHECK(mt_bt_selector(sel_ok, 2) == MT_BT_SUCCESS);
}

static void check_raycast_layer_filter(void) {
  const uint32_t layer_player_ray = 1U << 0U;
  const uint32_t layer_solid = 1U << 1U;
  const uint32_t layer_enemy = 1U << 2U;
  const uint32_t layer_ghost = 1U << 3U;

  const MtRay2 ray = {
      .origin = {-5.0f, 1.0f}, .direction = {1.0f, 0.0f}, .max_dist = 30.0f};
  const MtRayTarget2 targets[] = {
      {.bounds = {.min = {0.0f, 0.0f}, .max = {2.0f, 4.0f}},
       .filter = {.layer = layer_ghost, .mask = layer_ghost},
       .id = 101U},
      {.bounds = {.min = {4.0f, 0.0f}, .max = {6.0f, 4.0f}},
       .filter = {.layer = layer_enemy, .mask = layer_solid},
       .id = 102U},
      {.bounds = {.min = {12.0f, 0.0f}, .max = {15.0f, 4.0f}},
       .filter = {.layer = layer_solid, .mask = layer_player_ray},
       .id = 103U},
      {.bounds = {.min = {8.0f, 0.0f}, .max = {10.0f, 4.0f}},
       .filter = {.layer = layer_enemy, .mask = layer_player_ray},
       .id = 104U},
  };
  const size_t target_count = sizeof(targets) / sizeof(targets[0]);

  /* Daha yakın ghost ve tek yönlü eşleşmeyen enemy atlanır, en yakın
   * eşleşen hedef (id=104) döner. */
  MtRayLayerHit2 hit = {0};
  const MtLayerFilter ray_both = {.layer = layer_player_ray,
                                  .mask = layer_enemy | layer_solid};
  CHECK(mt_raycast_aabb2_filtered(ray, ray_both, targets, target_count, &hit) ==
        MT_SUCCESS);
  CHECK(hit.hit.hit && hit.index == 3 && hit.id == 104U);
  CHECK(fabsf(hit.hit.distance - 13.0f) < 1e-4f);
  CHECK(fabsf(hit.hit.point.x - 8.0f) < 1e-4f &&
        fabsf(hit.hit.point.y - 1.0f) < 1e-4f);
  CHECK(fabsf(hit.hit.normal.x + 1.0f) < 1e-4f &&
        fabsf(hit.hit.normal.y) < 1e-4f);

  /* Aynı hedef dizisinde maske değişince ilgili katman seçilir. */
  const MtLayerFilter ray_solid = {.layer = layer_player_ray,
                                   .mask = layer_solid};
  CHECK(mt_raycast_aabb2_filtered(ray, ray_solid, targets, target_count,
                                  &hit) == MT_SUCCESS);
  CHECK(hit.hit.hit && hit.index == 2 && hit.id == 103U);
  CHECK(fabsf(hit.hit.distance - 17.0f) < 1e-4f);

  const MtLayerFilter ray_ghost = {.layer = layer_ghost, .mask = layer_ghost};
  CHECK(mt_raycast_aabb2_filtered(ray, ray_ghost, targets, target_count,
                                  &hit) == MT_SUCCESS);
  CHECK(hit.hit.hit && hit.index == 0 && hit.id == 101U);
  CHECK(fabsf(hit.hit.distance - 5.0f) < 1e-4f);

  /* Eşleşme yok, menzil dışı ve boş hedef dizisi temiz sıfır sonuç döndürür. */
  hit = (MtRayLayerHit2){
      .hit = {.hit = true, .distance = 7.0f}, .index = 9, .id = 999U};
  const MtLayerFilter ray_none = {.layer = layer_player_ray, .mask = 1U << 4U};
  CHECK(mt_raycast_aabb2_filtered(ray, ray_none, targets, target_count, &hit) ==
        MT_SUCCESS);
  CHECK(!hit.hit.hit && hit.hit.distance == 0.0f && hit.index == 0 &&
        hit.id == 0U);

  const MtRay2 short_ray = {
      .origin = {-5.0f, 1.0f}, .direction = {1.0f, 0.0f}, .max_dist = 10.0f};
  CHECK(mt_raycast_aabb2_filtered(short_ray, ray_both, targets, target_count,
                                  &hit) == MT_SUCCESS);
  CHECK(!hit.hit.hit && hit.index == 0 && hit.id == 0U);

  CHECK(mt_raycast_aabb2_filtered(ray, ray_both, NULL, 0, &hit) == MT_SUCCESS);
  CHECK(!hit.hit.hit && hit.index == 0 && hit.id == 0U);

  /* Eşit uzaklıkta en düşük dizi dizini deterministik olarak seçilir. */
  const MtRayTarget2 tied[] = {
      {.bounds = {.min = {8.0f, 0.0f}, .max = {10.0f, 4.0f}},
       .filter = {.layer = layer_solid, .mask = layer_player_ray},
       .id = 201U},
      {.bounds = {.min = {8.0f, 0.0f}, .max = {10.0f, 4.0f}},
       .filter = {.layer = layer_enemy, .mask = layer_player_ray},
       .id = 202U},
  };
  CHECK(mt_raycast_aabb2_filtered(ray, ray_both, tied, 2, &hit) == MT_SUCCESS);
  CHECK(hit.hit.hit && hit.index == 0 && hit.id == 201U);

  /* Başlangıç noktası eşleşmeyen kutu içindeyse atlanır, eşleşen kutu içindeyse
   * distance == 0 döner. */
  const MtRay2 inside_ghost = {
      .origin = {1.0f, 1.0f}, .direction = {1.0f, 0.0f}, .max_dist = 20.0f};
  CHECK(mt_raycast_aabb2_filtered(inside_ghost, ray_both, targets, target_count,
                                  &hit) == MT_SUCCESS);
  CHECK(hit.hit.hit && hit.index == 3 && hit.id == 104U);
  CHECK(fabsf(hit.hit.distance - 7.0f) < 1e-4f);

  const MtRay2 inside_enemy = {
      .origin = {9.0f, 1.0f}, .direction = {1.0f, 0.0f}, .max_dist = 20.0f};
  CHECK(mt_raycast_aabb2_filtered(inside_enemy, ray_both, targets, target_count,
                                  &hit) == MT_SUCCESS);
  CHECK(hit.hit.hit && hit.index == 3 && hit.id == 104U);
  CHECK(hit.hit.distance == 0.0f);

  /* Hata yolları çıktı belleğini (sentinel) değiştirmeden reddedilir. */
  MtRayLayerHit2 sentinel = {
      .hit = {.hit = true, .distance = 42.0f}, .index = 7, .id = 777U};
  CHECK(mt_raycast_aabb2_filtered(ray, ray_both, targets, target_count, NULL) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_raycast_aabb2_filtered(ray, ray_both, NULL, 1, &sentinel) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_raycast_aabb2_filtered((MtRay2){.origin = {0.0f, 0.0f},
                                           .direction = {0.0f, 0.0f},
                                           .max_dist = 10.0f},
                                  ray_both, targets, target_count,
                                  &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_raycast_aabb2_filtered((MtRay2){.origin = {0.0f, 0.0f},
                                           .direction = {1.0f, 0.0f},
                                           .max_dist = 0.0f},
                                  ray_both, targets, target_count,
                                  &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_raycast_aabb2_filtered((MtRay2){.origin = {NAN, 0.0f},
                                           .direction = {1.0f, 0.0f},
                                           .max_dist = 10.0f},
                                  ray_both, targets, target_count,
                                  &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  const MtRayTarget2 bad_nonmatching = {
      .bounds = {.min = {5.0f, 0.0f}, .max = {2.0f, 1.0f}},
      .filter = {.layer = layer_ghost, .mask = layer_ghost},
      .id = 301U};
  CHECK(mt_raycast_aabb2_filtered(ray, ray_both, &bad_nonmatching, 1,
                                  &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  const MtRayTarget2 nan_nonmatching = {
      .bounds = {.min = {0.0f, NAN}, .max = {2.0f, 1.0f}},
      .filter = {.layer = layer_ghost, .mask = layer_ghost},
      .id = 302U};
  CHECK(mt_raycast_aabb2_filtered(ray, ray_both, &nan_nonmatching, 1,
                                  &sentinel) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(sentinel.hit.hit && sentinel.hit.distance == 42.0f &&
        sentinel.index == 7 && sentinel.id == 777U);
}

static void check_astar_obstacle_removal(void) {
  /* Senaryo A: tamamen kapalı dikey duvar -> tek hücre silinince yol açılır. */
  uint32_t wall[35] = {0};
  for (uint32_t r = 0; r < 5; ++r) {
    wall[(size_t)r * 7u + 3u] = 1u;
  }
  const MtTilemap2 map_a = {
      .tiles = wall,
      .columns = 7,
      .rows = 5,
      .tile_size = {1.0f, 1.0f},
  };
  MtTileCoord path[64];
  size_t len = 99;
  CHECK(mt_astar_tilemap(map_a, (MtPathQuery){.start = {0, 2}, .goal = {6, 2}},
                         path, 64, &len) == MT_SUCCESS);
  CHECK(len == 0);

  wall[2u * 7u + 3u] = 0u;
  CHECK(mt_astar_tilemap(map_a, (MtPathQuery){.start = {0, 2}, .goal = {6, 2}},
                         path, 64, &len) == MT_SUCCESS);
  CHECK(len == 7 && path[0].column == 0 && path[0].row == 2 &&
        path[len - 1].column == 6 && path[len - 1].row == 2);
  bool passed_gap = false;
  for (size_t i = 0; i < len; ++i) {
    uint32_t tid = 9u;
    CHECK(mt_tilemap_get(map_a, path[i], &tid) == MT_SUCCESS && tid == 0u);
    if (path[i].column == 3 && path[i].row == 2) {
      passed_gap = true;
    }
    if (i > 0) {
      const int32_t dc = path[i].column - path[i - 1].column;
      const int32_t dr = path[i].row - path[i - 1].row;
      CHECK((dc < 0 ? -dc : dc) + (dr < 0 ? -dr : dr) == 1);
    }
  }
  CHECK(passed_gap);

  /* Senaryo B: dolambaçlı yol -> engel silinince kısa yol -> geri ekleme. */
  uint32_t maze[25] = {
      0, 0, 1, 0, 0, /* row 0 */
      0, 0, 1, 0, 0, /* row 1 */
      0, 0, 1, 0, 0, /* row 2 */
      0, 0, 1, 0, 0, /* row 3 */
      0, 0, 0, 0, 0, /* row 4 */
  };
  const MtTilemap2 map_b = {
      .tiles = maze,
      .columns = 5,
      .rows = 5,
      .tile_size = {1.0f, 1.0f},
  };
  CHECK(mt_astar_tilemap(map_b, (MtPathQuery){.start = {0, 0}, .goal = {4, 0}},
                         path, 64, &len) == MT_SUCCESS);
  CHECK(len == 13);

  maze[0u * 5u + 2u] = 0u;
  CHECK(mt_astar_tilemap(map_b, (MtPathQuery){.start = {0, 0}, .goal = {4, 0}},
                         path, 64, &len) == MT_SUCCESS);
  CHECK(len == 5 && path[2].column == 2 && path[2].row == 0);

  maze[0u * 5u + 2u] = 1u;
  CHECK(mt_astar_tilemap(map_b, (MtPathQuery){.start = {0, 0}, .goal = {4, 0}},
                         path, 64, &len) == MT_SUCCESS);
  CHECK(len == 13);

  /* Hata yolları: sınır dışı sorgu ve NULL çıktı. */
  CHECK(mt_astar_tilemap(map_b, (MtPathQuery){.start = {-1, 0}, .goal = {4, 0}},
                         path, 64, &len) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_astar_tilemap(map_b, (MtPathQuery){.start = {0, 0}, .goal = {5, 0}},
                         path, 64, &len) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_astar_tilemap(map_b, (MtPathQuery){.start = {0, 0}, .goal = {4, 0}},
                         path, 64, NULL) == MT_ERROR_INVALID_ARGUMENT);
}

int main(void) {
  check_lighting_skeleton_richtext();
  check_raycast_obb_astar_bt();
  check_raycast_layer_filter();
  check_astar_obstacle_removal();
  return 0;
}
