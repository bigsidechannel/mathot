#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  int room_count;
  int per_room;
} RoomSpec;

typedef struct {
  int room;
  int item;
} NodeTag;

static void write_node_name(MtScene3Node *node, NodeTag tag) {
  node->name[0] = 'R';
  node->name[1] = (char)('0' + (tag.room % 10));
  node->name[2] = '_';
  node->name[3] = (char)('0' + ((tag.item / 10) % 10));
  node->name[4] = (char)('0' + (tag.item % 10));
  node->name[5] = '\0';
}

static int build_rooms(MtScene3 *scene, RoomSpec spec) {
  if (mt_scene3_init(scene) != MT_SUCCESS)
    return 0;
  const MtVec3 room_offsets[4] = {
      {0.0F, 0.0F, 0.0F},
      {0.0F, 0.0F, -40.0F},
      {40.0F, 0.0F, 0.0F},
      {-40.0F, 0.0F, 0.0F},
  };
  for (int r = 0; r < spec.room_count; ++r) {
    MtScene3Node root = {
        .parent = -1,
        .position = room_offsets[r],
        .rotation = {0.0F, 0.0F, 0.0F, 1.0F},
        .scale = {1.0F, 1.0F, 1.0F},
        .material = {{0.25F, 0.55F, 0.85F, 1.0F}, 0.1F, 0.4F},
    };
    write_node_name(&root, (NodeTag){.room = r, .item = 0});
    size_t root_idx = 0;
    if (mt_scene3_add_node(scene, &root, &root_idx) != MT_SUCCESS)
      return 0;

    for (int i = 1; i < spec.per_room; ++i) {
      const int col = (i % 4) - 1;
      const int row = i / 4;
      const float gx = (float)col * 0.9F;
      const float gz = (float)row * -0.9F;
      MtScene3Node child = {
          .parent = (int32_t)root_idx,
          .position = {gx, 0.0F, gz},
          .rotation = {0.0F, 0.0F, 0.0F, 1.0F},
          .scale = {0.45F, 0.45F, 0.45F},
          .material = {{0.2F + (0.15F * (float)r), 0.75F, 0.35F, 1.0F},
                       0.2F,
                       0.35F},
      };
      write_node_name(&child, (NodeTag){.room = r, .item = i});
      if (mt_scene3_add_node(scene, &child, NULL) != MT_SUCCESS)
        return 0;
    }
  }
  return 1;
}

static int render_scene(const MtScene3 *scene, const MtCamera3 *cam,
                        bool enable_cull, MtRender3Target *target,
                        int *out_drawn) {
  const MtMesh3 cube = mt_mesh3_unit_cube();
  const MtDirLight3 light = {
      .direction = {0.2F, 0.7F, 0.6F},
      .color = {1.0F, 1.0F, 1.0F, 1.0F},
      .intensity = 1.0F,
      .ambient = 0.2F,
  };
  const MtColor bg = {0.04F, 0.06F, 0.10F, 1.0F};
  if (mt_render3_clear(target, bg) != MT_SUCCESS)
    return 0;

  int drawn = 0;
  for (size_t i = 0; i < scene->count; ++i) {
    MtMat4 world = mt_mat4_identity();
    if (mt_scene3_world_matrix(scene, i, &world) != MT_SUCCESS)
      return 0;
    const MtVec3 pos = {world.m[12], world.m[13], world.m[14]};
    if (enable_cull) {
      const float max_s =
          fmaxf(scene->nodes[i].scale.x,
                fmaxf(scene->nodes[i].scale.y, scene->nodes[i].scale.z));
      const float radius = max_s * 0.9F;
      bool visible = false;
      if (mt_camera3_in_frustum(cam, pos, radius, &visible) != MT_SUCCESS)
        return 0;
      if (!visible)
        continue;
    }
    const MtDraw3Params params = {
        .model = world,
        .material = scene->nodes[i].material,
        .light = light,
    };
    if (mt_render3_draw_mesh(target, cam, &cube, &params) != MT_SUCCESS)
      return 0;
    ++drawn;
  }
  *out_drawn = drawn;
  return 1;
}

int main(void) {
  MtScene3 small_s = {0};
  MtScene3 large_s = {0};
  if (!build_rooms(&small_s, (RoomSpec){.room_count = 1, .per_room = 8}) ||
      !build_rooms(&large_s, (RoomSpec){.room_count = 4, .per_room = 16}))
    return 1;
  if (small_s.count != 8U || large_s.count != 64U)
    return 1;

  const MtCamera3 cam = {
      .position = {0.0F, 1.5F, 5.0F},
      .target = {0.0F, 0.0F, 0.0F},
      .up = {0.0F, 1.0F, 0.0F},
      .fov_radians = 1.0471975F,
      .aspect = 1.0F,
      .near_plane = 0.1F,
      .far_plane = 12.0F,
  };

  const uint32_t width = 64U;
  const uint32_t height = 64U;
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

  int small_full = 0;
  int small_cull = 0;
  int large_full = 0;
  int large_cull = 0;
  int ok = render_scene(&small_s, &cam, false, &target_a, &small_full) &&
           render_scene(&small_s, &cam, true, &target_b, &small_cull) &&
           small_full == 8 && small_cull == 8 &&
           memcmp(rgba_a, rgba_b, rgba_bytes) == 0;

  if (ok) {
    ok = render_scene(&large_s, &cam, false, &target_a, &large_full) &&
         render_scene(&large_s, &cam, true, &target_b, &large_cull) &&
         large_full == 64 && large_cull == 16 &&
         memcmp(rgba_a, rgba_b, rgba_bytes) == 0;
  }

  /* 64 dugumlu cok odali sahnede isin sorgusu Oda0 kokunu secmeli */
  const MtRay3 ray = {.origin = {0.0F, 0.0F, 5.0F},
                      .direction = {0.0F, 0.0F, -1.0F},
                      .max_dist = 20.0F};
  float best_dist = 1e9F;
  int best_idx = -1;
  for (size_t i = 0; ok && i < large_s.count; ++i) {
    MtMat4 world = mt_mat4_identity();
    if (mt_scene3_world_matrix(&large_s, i, &world) != MT_SUCCESS) {
      ok = 0;
      break;
    }
    const MtVec3 c = {world.m[12], world.m[13], world.m[14]};
    const MtVec3 h = {large_s.nodes[i].scale.x * 0.5F,
                      large_s.nodes[i].scale.y * 0.5F,
                      large_s.nodes[i].scale.z * 0.5F};
    const MtAabb3 box = {.min = mt_vec3_sub(c, h), .max = mt_vec3_add(c, h)};
    MtRayHit3 hit = {0};
    if (mt_raycast_aabb3(ray, box, &hit) != MT_SUCCESS) {
      ok = 0;
      break;
    }
    if (hit.hit && hit.distance < best_dist) {
      best_dist = hit.distance;
      best_idx = (int)i;
    }
  }
  if (ok && best_idx != 0)
    ok = 0;

  free(rgba_a);
  free(depth_a);
  free(rgba_b);
  free(depth_b);

  if (!ok)
    return 1;
  printf("scale3d_ok small=%d large=%d culled=%d cull_match=1 ray_idx=%d\n",
         small_cull, large_full, large_cull, best_idx);
  return 0;
}
