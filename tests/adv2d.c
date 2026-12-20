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

int main(void) {
  check_lighting_skeleton_richtext();
  check_raycast_obb_astar_bt();
  return 0;
}
