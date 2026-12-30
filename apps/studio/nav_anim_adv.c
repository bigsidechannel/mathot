#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* ---- 2D A* Pathfinding ---- */

int studio_nav2d_find_path(const uint8_t *blocked, int w, int h,
                           StudioGridCell start, StudioGridCell goal,
                           StudioGridCell *out_path, int max_steps) {
  if (!blocked || !out_path || w <= 0 || h <= 0 || max_steps <= 0)
    return 0;
  if (start.x < 0 || start.y < 0 || start.x >= w || start.y >= h ||
      goal.x < 0 || goal.y < 0 || goal.x >= w || goal.y >= h)
    return 0;
  const int n = w * h;
  if (blocked[start.y * w + start.x] || blocked[goal.y * w + goal.x])
    return 0;
  if (start.x == goal.x && start.y == goal.y) {
    out_path[0] = start;
    return 1;
  }

  int *g_cost = SDL_malloc((size_t)n * sizeof(int));
  int *f_cost = SDL_malloc((size_t)n * sizeof(int));
  int *parent = SDL_malloc((size_t)n * sizeof(int));
  uint8_t *state = SDL_calloc((size_t)n, 1); /* 0=unseen, 1=open, 2=closed */
  if (!g_cost || !f_cost || !parent || !state) {
    SDL_free(g_cost);
    SDL_free(f_cost);
    SDL_free(parent);
    SDL_free(state);
    return 0;
  }
  for (int i = 0; i < n; ++i) {
    g_cost[i] = 100000000;
    f_cost[i] = 100000000;
    parent[i] = -1;
  }

  const int s_idx = start.y * w + start.x;
  const int g_idx = goal.y * w + goal.x;
  g_cost[s_idx] = 0;
  f_cost[s_idx] = abs(goal.x - start.x) + abs(goal.y - start.y);
  state[s_idx] = 1;

  static const int kDx[4] = {1, -1, 0, 0};
  static const int kDy[4] = {0, 0, 1, -1};
  bool found = false;

  for (;;) {
    int cur = -1;
    int best_f = 100000000;
    for (int i = 0; i < n; ++i) {
      if (state[i] == 1 && f_cost[i] < best_f) {
        best_f = f_cost[i];
        cur = i;
      }
    }
    if (cur < 0)
      break;
    if (cur == g_idx) {
      found = true;
      break;
    }
    state[cur] = 2;
    const int cx = cur % w;
    const int cy = cur / w;
    for (int d = 0; d < 4; ++d) {
      const int nx = cx + kDx[d];
      const int ny = cy + kDy[d];
      if (nx < 0 || ny < 0 || nx >= w || ny >= h)
        continue;
      const int ni = ny * w + nx;
      if (blocked[ni] || state[ni] == 2)
        continue;
      const int ng = g_cost[cur] + 1;
      if (ng < g_cost[ni]) {
        parent[ni] = cur;
        g_cost[ni] = ng;
        f_cost[ni] = ng + abs(goal.x - nx) + abs(goal.y - ny);
        state[ni] = 1;
      }
    }
  }

  int len = 0;
  if (found) {
    int rev_len = 0;
    for (int p = g_idx; p >= 0; p = parent[p])
      rev_len++;
    if (rev_len <= max_steps) {
      int pos = rev_len - 1;
      for (int p = g_idx; p >= 0; p = parent[p]) {
        out_path[pos--] = (StudioGridCell){p % w, p / w};
      }
      len = rev_len;
    }
  }

  SDL_free(g_cost);
  SDL_free(f_cost);
  SDL_free(parent);
  SDL_free(state);
  return len;
}

/* ---- Animation Event Markers ---- */

bool studio_anim_events_add(StudioAnimEventTrack *tr, uint32_t time_ms,
                            const char *event_name, const char *payload) {
  if (!tr || !event_name || !event_name[0] || tr->count >= 32)
    return false;
  StudioAnimEvent *ev = &tr->items[tr->count++];
  ev->time_ms = time_ms;
  SDL_strlcpy(ev->event_name, event_name, sizeof ev->event_name);
  SDL_strlcpy(ev->payload, payload ? payload : "", sizeof ev->payload);
  return true;
}

int studio_anim_events_collect(const StudioAnimEventTrack *tr, uint32_t prev_ms,
                               uint32_t curr_ms, bool looped,
                               uint32_t duration_ms, int *out_indices,
                               int max_out) {
  if (!tr || !out_indices || max_out <= 0)
    return 0;
  int n = 0;
  for (int i = 0; i < tr->count && n < max_out; ++i) {
    const uint32_t t = tr->items[i].time_ms;
    bool hit = false;
    if (!looped) {
      hit = (t > prev_ms && t <= curr_ms);
    } else {
      hit = (t > prev_ms && t <= duration_ms) || (t <= curr_ms);
    }
    if (hit)
      out_indices[n++] = i;
  }
  return n;
}

typedef struct {
  int index;
  uint32_t offset_ms;
} StudioAnimEvtHit;

int studio_anim_events_collect_cycle(const StudioAnimEventTrack *tr,
                                     StudioAnimEventQuery query,
                                     uint32_t *fired_mask, int *out_indices,
                                     int max_out) {
  if (!tr || !out_indices || max_out <= 0)
    return 0;
  if (!query.looped && !query.first_step && query.curr_ms <= query.prev_ms)
    return 0;

  const uint32_t prev_mask = fired_mask ? *fired_mask : 0U;
  uint32_t next_mask = prev_mask;
  StudioAnimEvtHit hits[32];
  int hit_count = 0;
  const int count = tr->count <= 32 ? tr->count : 32;

  for (int i = 0; i < count; ++i) {
    const uint32_t t = tr->items[i].time_ms;
    const uint32_t bit = 1U << (unsigned)i;
    bool hit = false;
    uint32_t offset = 0U;
    if (!query.looped) {
      if ((prev_mask & bit) != 0U)
        continue;
      if (query.first_step && t == 0U) {
        hit = true;
        offset = 0U;
      } else if (t > query.prev_ms && t <= query.curr_ms) {
        hit = true;
        offset = t - query.prev_ms;
      }
      if (hit)
        next_mask |= bit;
    } else {
      const bool in_tail = (query.first_step && t == 0U) ||
                           (t > query.prev_ms && t <= query.duration_ms);
      const bool in_head = (t <= query.curr_ms);
      if (in_tail && (prev_mask & bit) == 0U) {
        hit = true;
        offset = (query.first_step && t == 0U) ? 0U : (t - query.prev_ms);
      } else if (in_head) {
        hit = true;
        offset = (query.duration_ms >= query.prev_ms
                      ? (query.duration_ms - query.prev_ms)
                      : 0U) +
                 t;
      }
    }
    if (hit && hit_count < 32) {
      hits[hit_count++] = (StudioAnimEvtHit){.index = i, .offset_ms = offset};
    }
  }

  for (int i = 1; i < hit_count; ++i) {
    const StudioAnimEvtHit key = hits[i];
    int j = i;
    while (j > 0 && hits[j - 1].offset_ms > key.offset_ms) {
      hits[j] = hits[j - 1];
      --j;
    }
    hits[j] = key;
  }

  if (query.looped && fired_mask) {
    next_mask = 0U;
    for (int i = 0; i < count; ++i) {
      if (tr->items[i].time_ms <= query.curr_ms)
        next_mask |= (1U << (unsigned)i);
    }
  }

  int n = 0;
  for (int i = 0; i < hit_count && n < max_out; ++i) {
    const int idx = hits[i].index;
    const char *ename = tr->items[idx].event_name;
    bool dup = false;
    for (int k = 0; k < n; ++k) {
      if (SDL_strcmp(tr->items[out_indices[k]].event_name, ename) == 0) {
        dup = true;
        break;
      }
    }
    if (!dup)
      out_indices[n++] = idx;
  }

  if (fired_mask)
    *fired_mask = next_mask;
  return n;
}

/* ---- 2D Skeleton Forward Kinematics ---- */

void studio_skeleton2d_init(StudioSkeleton2D *sk) {
  if (sk)
    memset(sk, 0, sizeof *sk);
}

int studio_skeleton2d_add_bone(StudioSkeleton2D *sk, const char *name,
                               int parent_idx, MtVec2 local_pos,
                               float local_rot_rad, float length) {
  if (!sk || !name || !name[0] || sk->count >= 32)
    return -1;
  if (parent_idx < -1 || parent_idx >= sk->count)
    return -1;
  StudioBone2D *b = &sk->bones[sk->count];
  memset(b, 0, sizeof *b);
  SDL_strlcpy(b->name, name, sizeof b->name);
  b->parent_index = parent_idx;
  b->local_pos = local_pos;
  b->local_rot_rad = local_rot_rad;
  b->length = length > 0.0f ? length : 0.0f;
  return sk->count++;
}

void studio_skeleton2d_solve_fk(StudioSkeleton2D *sk, MtVec2 root_pos,
                                float root_rot_rad) {
  if (!sk)
    return;
  for (int i = 0; i < sk->count; ++i) {
    StudioBone2D *b = &sk->bones[i];
    MtVec2 p_pos = root_pos;
    float p_rot = root_rot_rad;
    if (b->parent_index >= 0 && b->parent_index < i) {
      p_pos = sk->bones[b->parent_index].world_pos;
      p_rot = sk->bones[b->parent_index].world_rot_rad;
    }
    const float cp = cosf(p_rot);
    const float sp = sinf(p_rot);
    b->world_pos.x = p_pos.x + b->local_pos.x * cp - b->local_pos.y * sp;
    b->world_pos.y = p_pos.y + b->local_pos.x * sp + b->local_pos.y * cp;
    b->world_rot_rad = p_rot + b->local_rot_rad;
    b->world_tip.x = b->world_pos.x + cosf(b->world_rot_rad) * b->length;
    b->world_tip.y = b->world_pos.y + sinf(b->world_rot_rad) * b->length;
  }
}
