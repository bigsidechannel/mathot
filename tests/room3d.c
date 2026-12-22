#include <math.h>
#include <mathot/mathot.h>
#include <stdio.h>
#include <stdlib.h>

enum {
  ACT_MOVE_X = 0,
  ACT_MOVE_Z = 1,
  KEY_RIGHT = 101,
  KEY_FORWARD = 102,
  TOTAL_TICKS = 70
};

static const uint64_t kTickNs = UINT64_C(16000000);

typedef struct {
  MtVec3 pos;
  int blocked_steps;
  int score;
  int restarts;
  int ticks;
  MtStereoGains goal_gains;
} RoomOutcome;

static MtAabb3 player_box(MtVec3 pos) {
  return (MtAabb3){
      .min = {pos.x - 0.4F, pos.y - 0.4F, pos.z - 0.4F},
      .max = {pos.x + 0.4F, pos.y + 0.4F, pos.z + 0.4F},
  };
}

static int run_room_sim(bool variable_pacing, RoomOutcome *out) {
  MtInput *input = NULL;
  if (mt_input_create(kTickNs, &input) != MT_SUCCESS)
    return 0;
  if (mt_input_bind(input, KEY_RIGHT, ACT_MOVE_X) != MT_SUCCESS ||
      mt_input_bind(input, KEY_FORWARD, ACT_MOVE_Z) != MT_SUCCESS) {
    mt_input_destroy(input);
    return 0;
  }

  /* Sabit zaman damgalı girdi dizisi: +X (engele çarp), +Z (dolan), +X (hedef)
   */
  const MtKeyEvent events[] = {
      {.time_ns = 0U, .key = KEY_RIGHT, .down = true},
      {.time_ns = 20U * kTickNs, .key = KEY_RIGHT, .down = false},
      {.time_ns = 20U * kTickNs, .key = KEY_FORWARD, .down = true},
      {.time_ns = 35U * kTickNs, .key = KEY_FORWARD, .down = false},
      {.time_ns = 35U * kTickNs, .key = KEY_RIGHT, .down = true},
      {.time_ns = 70U * kTickNs, .key = KEY_RIGHT, .down = false},
  };
  size_t ev_idx = 0;
  const size_t ev_count = sizeof(events) / sizeof(events[0]);

  const MtVec3 start_pos = {-2.0F, 0.0F, 0.0F};
  const MtAabb3 wall = {.min = {-0.4F, -0.8F, -0.6F},
                        .max = {0.4F, 0.8F, 0.6F}};
  const MtAabb3 goal = {.min = {1.6F, -0.5F, 1.0F}, .max = {2.4F, 0.5F, 2.0F}};
  const MtSpatialListener listener = {.position = {0.0F, 3.0F, 6.0F},
                                      .right = {1.0F, 0.0F, 0.0F}};
  const MtSpatialSource goal_sound = {.position = {2.0F, 0.0F, 1.5F},
                                      .ref_dist = 1.0F,
                                      .max_dist = 20.0F,
                                      .rolloff = 1.0F};

  RoomOutcome res = {.pos = start_pos};
  const float step_dist = 0.1F;

  const uint64_t pattern[4] = {
      kTickNs / 2U,
      (kTickNs * 5U) / 2U,
      kTickNs * 2U,
      kTickNs * 2U,
  };
  const int frame_count = variable_pacing ? 40 : TOTAL_TICKS;
  uint64_t now_ns = 0;

  for (int f = 0; f < frame_count; ++f) {
    now_ns += variable_pacing ? pattern[f % 4] : kTickNs;
    while (ev_idx < ev_count && events[ev_idx].time_ns <= now_ns) {
      if (mt_input_push(input, events[ev_idx]) != MT_SUCCESS) {
        mt_input_destroy(input);
        return 0;
      }
      ++ev_idx;
    }
    MtStep st = {0};
    while (mt_input_step(input, now_ns, &st)) {
      MtVec3 next = res.pos;
      if (st.actions[ACT_MOVE_X].held)
        next.x += step_dist;
      if (st.actions[ACT_MOVE_Z].held)
        next.z += step_dist;

      bool hit_wall = false;
      if (mt_collide_aabb3(player_box(next), wall, &hit_wall) != MT_SUCCESS) {
        mt_input_destroy(input);
        return 0;
      }
      if (hit_wall)
        ++res.blocked_steps;
      else
        res.pos = next;

      bool hit_goal = false;
      if (mt_collide_aabb3(player_box(res.pos), goal, &hit_goal) !=
          MT_SUCCESS) {
        mt_input_destroy(input);
        return 0;
      }
      if (hit_goal) {
        if (mt_audio_spatial_gains(&listener, &goal_sound, &res.goal_gains) !=
            MT_SUCCESS) {
          mt_input_destroy(input);
          return 0;
        }
        res.score += 10;
        ++res.restarts;
        res.pos = start_pos;
      }
      ++res.ticks;
    }
  }

  mt_input_destroy(input);
  *out = res;
  return 1;
}

static size_t render_room_frame(MtVec3 player_pos) {
  const uint32_t width = 64U;
  const uint32_t height = 64U;
  const size_t px_count = (size_t)width * (size_t)height;
  uint8_t *rgba = calloc(px_count * 4U, sizeof(uint8_t));
  float *depth = calloc(px_count, sizeof(float));
  if (!rgba || !depth) {
    free(rgba);
    free(depth);
    return 0;
  }

  MtRender3Target target = {
      .width = width, .height = height, .rgba = rgba, .depth = depth};
  const MtCamera3 cam = {
      .position = {0.0F, 3.2F, 6.2F},
      .target = {0.0F, 0.0F, 0.5F},
      .up = {0.0F, 1.0F, 0.0F},
      .fov_radians = 1.0471975F,
      .aspect = 1.0F,
      .near_plane = 0.1F,
      .far_plane = 30.0F,
  };
  const MtMesh3 cube = mt_mesh3_unit_cube();
  const MtDirLight3 light = {
      .direction = {0.3F, 0.8F, 0.5F},
      .color = {1.0F, 1.0F, 1.0F, 1.0F},
      .intensity = 1.0F,
      .ambient = 0.2F,
  };
  const MtColor bg = {0.05F, 0.07F, 0.11F, 1.0F};
  size_t drawn = 0;

  if (mt_render3_clear(&target, bg) == MT_SUCCESS) {
    MtMat4 m_player = mt_mat4_identity();
    m_player.m[12] = player_pos.x;
    m_player.m[13] = player_pos.y;
    m_player.m[14] = player_pos.z;
    MtMat4 m_wall = mt_mat4_identity();
    MtMat4 m_goal = mt_mat4_identity();
    m_goal.m[12] = 2.0F;
    m_goal.m[14] = 1.5F;

    const MtDraw3Params draws[3] = {
        {.model = m_player,
         .material = {{0.2F, 0.7F, 0.95F, 1.0F}, 0.1F, 0.4F},
         .light = light},
        {.model = m_wall,
         .material = {{0.85F, 0.35F, 0.25F, 1.0F}, 0.1F, 0.6F},
         .light = light},
        {.model = m_goal,
         .material = {{0.25F, 0.9F, 0.35F, 1.0F}, 0.2F, 0.3F},
         .light = light},
    };
    int ok = 1;
    for (int i = 0; i < 3; ++i) {
      if (mt_render3_draw_mesh(&target, &cam, &cube, &draws[i]) != MT_SUCCESS)
        ok = 0;
    }
    if (ok) {
      for (size_t i = 0; i < px_count; ++i)
        if (depth[i] < 1.0F)
          ++drawn;
    }
  }

  free(rgba);
  free(depth);
  return drawn;
}

int main(void) {
  RoomOutcome fixed = {0};
  RoomOutcome paced = {0};
  if (!run_room_sim(false, &fixed) || !run_room_sim(true, &paced))
    return 1;

  const int parity =
      fixed.ticks == TOTAL_TICKS && paced.ticks == TOTAL_TICKS &&
      fixed.blocked_steps > 0 && fixed.blocked_steps == paced.blocked_steps &&
      fixed.score == 10 && paced.score == 10 && fixed.restarts == 1 &&
      paced.restarts == 1 && fabsf(fixed.pos.x - paced.pos.x) < 1e-5F &&
      fabsf(fixed.pos.y - paced.pos.y) < 1e-5F &&
      fabsf(fixed.pos.z - paced.pos.z) < 1e-5F &&
      fixed.goal_gains.attenuation > 0.0F &&
      fixed.goal_gains.right > fixed.goal_gains.left &&
      fabsf(fixed.goal_gains.right - paced.goal_gains.right) < 1e-5F;
  if (!parity)
    return 1;

  const size_t rendered_px = render_room_frame(fixed.pos);
  if (rendered_px == 0)
    return 1;

  printf("room3d_ok ticks=%d blocked=%d score=%d restarts=%d parity=1 "
         "audio_r=%.2f rendered_px=%zu\n",
         fixed.ticks, fixed.blocked_steps, fixed.score, fixed.restarts,
         (double)fixed.goal_gains.right, rendered_px);
  return 0;
}
