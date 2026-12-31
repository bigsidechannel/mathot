#include "procgen_internal.h"

typedef struct {
  int64_t num;
  int64_t den;
} Limit;

static bool less_than(Limit a, Limit b) {
  return a.num * b.den < b.num * a.den;
}

/* A circle through a and b has center (a+b+t*perp(b-a))/2. For every
 * other point p its empty-interior condition is a linear bound on t:
 * t * cross(b-a,p-a) <= dot(p-a,p-b). Intersect those bounds exactly.
 * Each factor in the rational comparisons is smaller than 2^29. */
static bool delaunay(const MtTileCoord *points, size_t count, MtRoomEdge edge) {
  const MtTileCoord a = points[edge.from];
  const MtTileCoord b = points[edge.to];
  const int64_t dx = b.column - a.column;
  const int64_t dy = b.row - a.row;
  Limit lo = {0}, hi = {0};
  for (size_t i = 0; i < count; ++i) {
    const int64_t x = points[i].column - a.column;
    const int64_t y = points[i].row - a.row;
    const int64_t cross = dx * y - dy * x;
    const int64_t dot = x * (x - dx) + y * (y - dy);
    if (cross > 0) {
      const Limit upper = {dot, cross};
      if (!hi.den || less_than(upper, hi))
        hi = upper;
    } else if (cross < 0) {
      const Limit lower = {-dot, -cross};
      if (!lo.den || less_than(lo, lower))
        lo = lower;
    } else if (dot < 0) {
      return false;
    }
    if (lo.den && hi.den && less_than(hi, lo))
      return false;
  }
  return true;
}

MtResult mt_procgen2d_connect(const MtTileCoord *points, size_t count,
                              MtRoomTree *out) {
  if (!points || !out || !count || count > MT_PROC_MAX_ROOMS)
    return MT_ERROR_INVALID_ARGUMENT;
  MtRoomEdge best[MT_PROC_MAX_ROOMS];
  for (size_t i = 0; i < count; ++i) {
    const MtTileCoord p = points[i];
    if (p.column <= -MT_PROC_MAX_SIDE || p.column >= MT_PROC_MAX_SIDE ||
        p.row <= -MT_PROC_MAX_SIDE || p.row >= MT_PROC_MAX_SIDE)
      return MT_ERROR_INVALID_ARGUMENT;
    for (size_t j = 0; j < i; ++j)
      if (p.column == points[j].column && p.row == points[j].row)
        return MT_ERROR_INVALID_ARGUMENT;
    best[i] = (MtRoomEdge){.distance_sq = UINT32_MAX};
  }
  MtRoomTree tree = {0};
  uint32_t from = 0;
  for (size_t added = 1; added < count; ++added) {
    best[from].distance_sq = 0;
    MtRoomEdge next = {.distance_sq = UINT32_MAX};
    for (uint32_t to = 0; to < count; ++to) {
      if (!best[to].distance_sq)
        continue;
      MtRoomEdge edge = {from, to, proc_dist2(points[from], points[to])};
      if (delaunay(points, count, edge)) {
        ++tree.candidates;
        if (edge.distance_sq < best[to].distance_sq)
          best[to] = edge;
      }
      if (best[to].distance_sq < next.distance_sq)
        next = best[to];
    }
    if (next.distance_sq == UINT32_MAX)
      return MT_ERROR_INTERNAL;
    tree.edges[tree.count++] = next;
    from = next.to;
  }
  *out = tree;
  return MT_SUCCESS;
}

static uint32_t width(MtTileBounds b) { return b.max_column - b.min_column; }

static uint32_t height(MtTileBounds b) { return b.max_row - b.min_row; }

static void partition(MtDungeon *layout, MtDungeonSpec spec, MtRng *rng) {
  const uint32_t span = spec.min_room + 2;
  while (layout->count < spec.max_rooms) {
    uint32_t largest = 0, chosen = 0;
    for (uint32_t i = 0; i < layout->count; ++i) {
      const MtTileBounds b = layout->rooms[i];
      const uint32_t area = width(b) * height(b);
      if ((width(b) >= 2 * span || height(b) >= 2 * span) && area > largest) {
        chosen = i;
        largest = area;
      }
    }
    if (!largest)
      break;
    MtTileBounds *a = &layout->rooms[chosen];
    MtTileBounds b = *a;
    if (width(b) > height(b) || (width(b) == height(b) && proc_pick(rng, 2))) {
      b.min_column += span + proc_pick(rng, width(b) - 2 * span + 1);
      a->max_column = b.min_column;
    } else {
      b.min_row += span + proc_pick(rng, height(b) - 2 * span + 1);
      a->max_row = b.min_row;
    }
    layout->rooms[layout->count++] = b;
  }
}

static MtTileBounds room_inside(MtTileBounds box, MtRng *rng,
                                uint32_t min_room) {
  const uint32_t w = min_room + proc_pick(rng, width(box) - min_room - 1);
  const uint32_t h = min_room + proc_pick(rng, height(box) - min_room - 1);
  const uint32_t x = box.min_column + 1 + proc_pick(rng, width(box) - w - 1);
  const uint32_t y = box.min_row + 1 + proc_pick(rng, height(box) - h - 1);
  return (MtTileBounds){x, y, x + w, y + h};
}

static void dig(MtTileCoord p, MtProcGrid out, MtTileCoord end, uint32_t stride,
                bool horizontal) {
  while (p.column != end.column || p.row != end.row) {
    if (p.column != end.column && (horizontal || p.row == end.row))
      p.column += p.column < end.column ? 1 : -1;
    else
      p.row += p.row < end.row ? 1 : -1;
    out.cells[(uint32_t)p.row * stride + (uint32_t)p.column] = 0;
  }
}

MtResult mt_procgen2d_dungeon(MtProcGen2D gen, MtDungeonSpec spec,
                              MtProcGrid out, MtDungeon *layout) {
  const uint32_t n = proc_area(gen);
  if (!n || !out.cells || !layout || spec.min_room < 2 ||
      spec.min_room > MT_PROC_MAX_SIDE || gen.columns < spec.min_room + 2 ||
      gen.rows < spec.min_room + 2 || !spec.max_rooms ||
      spec.max_rooms > MT_PROC_MAX_ROOMS)
    return MT_ERROR_INVALID_ARGUMENT;
  if (out.capacity < n)
    return MT_ERROR_OUT_OF_MEMORY;
  MtRng rng;
  mt_rng_seed(&rng, gen.seed);
  MtDungeon plan = {.count = 1, .rooms = {{0, 0, gen.columns, gen.rows}}};
  partition(&plan, spec, &rng);
  MtTileCoord points[MT_PROC_MAX_ROOMS];
  for (uint32_t i = 0; i < plan.count; ++i) {
    const MtTileBounds b = room_inside(plan.rooms[i], &rng, spec.min_room);
    plan.rooms[i] = b;
    points[i] = (MtTileCoord){(int32_t)(b.min_column + width(b) / 2),
                              (int32_t)(b.min_row + height(b) / 2)};
  }
  const MtResult status = mt_procgen2d_connect(points, plan.count, &plan.tree);
  if (status != MT_SUCCESS)
    return status;
  for (uint32_t i = 0; i < n; ++i)
    out.cells[i] = 1;
  for (uint32_t i = 0; i < plan.count; ++i) {
    const MtTileBounds b = plan.rooms[i];
    for (uint32_t y = b.min_row; y < b.max_row; ++y)
      for (uint32_t x = b.min_column; x < b.max_column; ++x)
        out.cells[y * gen.columns + x] = 0;
  }
  for (uint32_t i = 0; i < plan.tree.count; ++i) {
    const MtRoomEdge edge = plan.tree.edges[i];
    dig(points[edge.from], out, points[edge.to], gen.columns,
        proc_pick(&rng, 2) != 0);
  }
  *layout = plan;
  return MT_SUCCESS;
}
