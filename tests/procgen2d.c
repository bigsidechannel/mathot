#include <mathot/mathot.h>
#include "check.h"
#include <limits.h>
#include <stdio.h>

enum { W = 48, H = 32, N = W * H };
static const MtProcGen2D domain = {.seed = {42, 54}, .columns = W, .rows = H};
static uint32_t cells[N], work[N], repeat[N];
static const MtProcGrid grid = {cells, N};
static const MtProcGrid short_grid = {repeat, N - 1};

static uint32_t digest(const uint32_t *values, size_t count) {
  uint32_t h = 2166136261U;
  for (size_t i = 0; i < count; ++i)
    h = (h ^ values[i]) * 16777619U;
  return h;
}

static void check_wfc(void) {
  MtWfcCell scratch[N];
  MtWfcRule rules[32] = {
      {.tile = 11, .weight = 1, .east = 2, .north = 2, .west = 2, .south = 2},
      {.tile = 22, .weight = 7, .east = 1, .north = 1, .west = 1, .south = 1}};
  for (int i = 0; i < N; ++i)
    work[i] = 3;
  work[0] = 1;
  MtWfcSpec spec = {.rules = rules,
                    .count = 2,
                    .allowed = work,
                    .allowed_count = N,
                    .scratch = scratch,
                    .capacity = N,
                    .retries = 2};
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_SUCCESS);
  for (int i = 0; i < N; ++i)
    CHECK(cells[i] == (((i / W + i % W) & 1) ? 22U : 11U));
  const uint32_t before = digest(cells, N);
  work[1] = 1;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_UNSUPPORTED);
  work[1] = 0;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_INVALID_ARGUMENT);
  work[1] = 3;
  rules[1].west = 0;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_UNSUPPORTED);
  rules[1].west = 4;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_INVALID_ARGUMENT);
  rules[1].west = 1;
  spec.allowed_count = N - 1;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_OUT_OF_MEMORY);
  spec.allowed_count = 0;
  spec.allowed = NULL;
  CHECK(mt_procgen2d_wfc(domain, spec, short_grid) == MT_ERROR_OUT_OF_MEMORY);
  spec.capacity--;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_OUT_OF_MEMORY);
  spec.capacity++;
  spec.count = 33;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(digest(cells, N) == before);
  spec.count = 32;
  for (uint32_t i = 0; i < 32; ++i)
    rules[i] =
        (MtWfcRule){i, 1, UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX};
  rules[31].weight = 0;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_INVALID_ARGUMENT);
  rules[31].weight = 64;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_SUCCESS);
  CHECK(mt_procgen2d_wfc(domain, spec, (MtProcGrid){repeat, N}) == MT_SUCCESS);
  int high = 0;
  for (int i = 0; i < N; ++i) {
    CHECK(cells[i] == repeat[i] && cells[i] < 32);
    high += cells[i] == 31;
  }
  CHECK(high > N / 2 && high < N);
  CHECK(digest(cells, N) == UINT32_C(0x209545f9));
  printf("wfc=%08x ", digest(cells, N));
  spec.count = 1;
  rules[0] = (MtWfcRule){0};
  rules[0].weight = 1;
  CHECK(mt_procgen2d_wfc((MtProcGen2D){.columns = 1, .rows = 1}, spec, grid) ==
        MT_SUCCESS);
  CHECK(cells[0] == 0);
  CHECK(mt_procgen2d_wfc((MtProcGen2D){.columns = UINT32_MAX, .rows = 2}, spec,
                         grid) == MT_ERROR_INVALID_ARGUMENT);
}

static void check_cave(void) {
  MtCaveSpec spec = {.scratch = {work, N}, .wall_percent = 45, .iterations = 0};
  CHECK(mt_procgen2d_cave(domain, spec, grid) == MT_SUCCESS);
  for (unsigned i = 1; i <= 6; ++i) {
    spec.iterations = i;
    CHECK(mt_procgen2d_cave(domain, spec, (MtProcGrid){repeat, N}) ==
          MT_SUCCESS);
    for (int y = 0; y < H; ++y) {
      for (int x = 0; x < W; ++x) {
        const int idx = y * W + x;
        if (!y || !x || y == H - 1 || x == W - 1) {
          CHECK(repeat[idx] == 1);
          continue;
        }
        unsigned neighbors = 0;
        for (int r = y - 1; r <= y + 1; ++r)
          for (int c = x - 1; c <= x + 1; ++c)
            neighbors += cells[r * W + c];
        CHECK(repeat[idx] == (neighbors >= 5));
      }
    }
    for (int j = 0; j < N; ++j)
      cells[j] = repeat[j];
  }
  CHECK(digest(cells, N) == UINT32_C(0xe36801e4));
  printf("cave=%08x ", digest(cells, N));
  spec.wall_percent = 101;
  CHECK(mt_procgen2d_cave(domain, spec, grid) == MT_ERROR_INVALID_ARGUMENT);
  spec.wall_percent = 0;
  CHECK(mt_procgen2d_cave(domain, spec, short_grid) == MT_ERROR_OUT_OF_MEMORY);
  spec.scratch = grid;
  CHECK(mt_procgen2d_cave(domain, spec, grid) == MT_ERROR_INVALID_ARGUMENT);
  spec.scratch = short_grid;
  CHECK(mt_procgen2d_cave(domain, spec, grid) == MT_ERROR_OUT_OF_MEMORY);
}

static uint32_t distance2(MtTileCoord a, MtTileCoord b) {
  const int32_t x = a.column - b.column;
  const int32_t y = a.row - b.row;
  return (uint32_t)(x * x + y * y);
}

/* Independent cut check on the complete graph, without a geometry filter. */
static void check_tree(const MtTileCoord *points, size_t count) {
  MtRoomTree tree;
  CHECK(mt_procgen2d_connect(points, count, &tree) == MT_SUCCESS);
  CHECK(tree.count + 1U == count && tree.candidates >= tree.count);
  bool seen[MT_PROC_MAX_ROOMS] = {true};
  for (unsigned i = 0; i < tree.count; ++i) {
    const MtRoomEdge edge = tree.edges[i];
    CHECK(edge.from < count && edge.to < count && seen[edge.from] &&
          !seen[edge.to]);
    CHECK(edge.distance_sq == distance2(points[edge.from], points[edge.to]));
    for (size_t j = 0; j < count; ++j)
      for (size_t k = 0; k < count; ++k)
        if (seen[j] && !seen[k])
          CHECK(edge.distance_sq <= distance2(points[j], points[k]));
    seen[edge.to] = true;
  }
}

static void check_graph(void) {
  MtTileCoord square[] = {
      {8191, 8191}, {-8191, 8191}, {8191, -8191}, {-8191, -8191}};
  MtTileCoord line[] = {{0, -3}, {0, 2}, {0, 0}, {0, 5}};
  MtRoomTree tree;
  CHECK(mt_procgen2d_connect(square, 4, &tree) == MT_SUCCESS);
  CHECK(tree.candidates == 6 && tree.count == 3);
  check_tree(square, 4);
  CHECK(mt_procgen2d_connect(line, 4, &tree) == MT_SUCCESS);
  CHECK(tree.candidates == 3);
  check_tree(line, 4);
  check_tree(line, 1);
  line[3] = line[2];
  CHECK(mt_procgen2d_connect(line, 4, &tree) == MT_ERROR_INVALID_ARGUMENT);
  line[3].column = INT32_MIN;
  CHECK(mt_procgen2d_connect(line, 4, &tree) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_procgen2d_connect(NULL, 1, &tree) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_procgen2d_connect(square, 129, &tree) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(tree.candidates == 3);
  MtRng rng;
  mt_rng_seed(&rng, domain.seed);
  MtTileCoord points[MT_PROC_MAX_ROOMS];
  for (int pass = 0; pass < 24; ++pass) {
    for (int i = 0; i < MT_PROC_MAX_ROOMS; ++i) {
      points[i].column = i * 127 - 8191;
      points[i].row = mt_rng_range_i32(&rng, (MtRangeI32){-8191, 8191});
    }
    check_tree(points, pass == 0 ? MT_PROC_MAX_ROOMS : 32);
  }
}

static void check_dungeon(void) {
  MtDungeonSpec spec = {3, 24};
  MtDungeon layout;
  CHECK(mt_procgen2d_dungeon(domain, spec, grid, &layout) == MT_SUCCESS);
  CHECK(layout.count == 24 && layout.tree.count == 23);
  uint32_t first = digest(cells, N);
  CHECK(first == UINT32_C(0xeaeaf657));
  printf("dungeon=%08x ", first);
  MtProcGen2D gen = domain;
  for (unsigned seed = 0; seed < 32; ++seed) {
    gen.seed.initstate = seed;
    CHECK(mt_procgen2d_dungeon(gen, spec, grid, &layout) == MT_SUCCESS);
    int floors = 0;
    for (int i = 0; i < N; ++i) {
      if (!(i % W) || i % W == W - 1 || i < W || i >= N - W)
        CHECK(cells[i] == 1);
      floors += !cells[i];
    }
    const MtTileBounds room = layout.rooms[0];
    int head = 0, tail = 1;
    work[0] = room.min_row * W + room.min_column;
    cells[work[0]] = 2;
    while (head < tail) {
      const int i = (int)work[head++];
      const int neighbors[] = {i - 1, i + 1, i - W, i + W};
      for (int k = 0; k < 4; ++k) {
        const int j = neighbors[k];
        if (!cells[j]) {
          cells[j] = 2;
          work[tail++] = (uint32_t)j;
        }
      }
    }
    CHECK(floors == tail);
    for (unsigned j = 0; j < layout.count; ++j) {
      const MtTileBounds b = layout.rooms[j];
      CHECK(b.max_column - b.min_column >= 3 && b.max_row - b.min_row >= 3);
      CHECK(cells[b.min_row * W + b.min_column] == 2);
    }
  }
  CHECK(mt_procgen2d_dungeon(domain, spec, grid, &layout) == MT_SUCCESS);
  CHECK(digest(cells, N) == first);
  CHECK(mt_procgen2d_dungeon(domain, spec, short_grid, &layout) ==
        MT_ERROR_OUT_OF_MEMORY);
  spec.min_room = UINT32_MAX;
  CHECK(mt_procgen2d_dungeon(domain, spec, grid, &layout) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(digest(cells, N) == first && layout.count == 24);
}

static void check_poisson(void) {
  MtTileCoord samples[N], copy[N];
  MtProcSamples out = {.points = samples, .capacity = N};
  MtPoissonSpec spec = {
      .lookup = grid, .active = {work, N}, .radius = 4, .attempts = 30};
  CHECK(mt_procgen2d_poisson(domain, spec, &out) == MT_SUCCESS);
  CHECK(out.count == 68);
  printf("poisson=%zu ", out.count);
  for (uint32_t r = 1; r <= 12; ++r) {
    spec.radius = r;
    CHECK(mt_procgen2d_poisson(domain, spec, &out) == MT_SUCCESS);
    MtProcSamples again = {.points = copy, .capacity = N};
    CHECK(mt_procgen2d_poisson(domain, spec, &again) == MT_SUCCESS);
    CHECK(again.count == out.count);
    for (size_t i = 0; i < out.count; ++i) {
      CHECK(distance2(samples[i], copy[i]) == 0);
      CHECK((uint32_t)samples[i].column < W && (uint32_t)samples[i].row < H);
      for (size_t j = 0; j < i; ++j)
        CHECK(distance2(samples[i], samples[j]) >= r * r);
    }
  }
  spec.radius = MT_PROC_MAX_SIDE;
  CHECK(mt_procgen2d_poisson(domain, spec, &out) == MT_SUCCESS &&
        out.count == 1);
  spec.radius = 0;
  CHECK(mt_procgen2d_poisson(domain, spec, &out) == MT_ERROR_INVALID_ARGUMENT);
  spec.radius = 1;
  spec.lookup = short_grid;
  CHECK(mt_procgen2d_poisson(domain, spec, &out) == MT_ERROR_OUT_OF_MEMORY &&
        out.count == 1);
  spec.lookup = grid;
  spec.active.capacity = 1;
  out.capacity = 1;
  CHECK(mt_procgen2d_poisson(domain, spec, &out) == MT_SUCCESS &&
        out.count == 1);
}

/* On a 2x2 square the horizontal (0 1) and vertical (1 2) permutations
 * do not commute. All four states are locally valid but only 3 solves it.
 * This exercises restart after collapse rather than an initial pin conflict. */
static void check_retries(void) {
  const MtWfcRule rules[] = {{0, 1, 2, 1, 2, 1},
                             {1, 1, 1, 4, 1, 4},
                             {2, 1, 4, 2, 4, 2},
                             {3, 1, 8, 8, 8, 8}};
  MtWfcCell scratch[4];
  MtWfcSpec spec = {
      .rules = rules, .count = 4, .scratch = scratch, .capacity = 4};
  unsigned restarts = 0;
  for (unsigned seed = 0; seed < 32; ++seed) {
    const MtProcGen2D gen = {.columns = 2, .rows = 2, .seed = {seed, 54}};
    uint32_t output[4] = {5, 5, 5, 5};
    const MtProcGrid out = {output, 4};
    spec.retries = 0;
    MtResult result = mt_procgen2d_wfc(gen, spec, out);
    if (result == MT_ERROR_UNSUPPORTED) {
      ++restarts;
      for (size_t i = 0; i < 4; ++i)
        CHECK(output[i] == 5);
      spec.retries = 64;
      result = mt_procgen2d_wfc(gen, spec, out);
    }
    CHECK(result == MT_SUCCESS);
    for (size_t i = 0; i < 4; ++i)
      CHECK(output[i] == 3);
  }
  CHECK(restarts > 0 && restarts < 32);
  spec.retries = 65;
  CHECK(mt_procgen2d_wfc(domain, spec, grid) == MT_ERROR_INVALID_ARGUMENT);
}

int main(void) {
  check_wfc();
  check_retries();
  check_cave();
  check_graph();
  check_dungeon();
  check_poisson();
  puts("PROCGEN2D_OK");
  return 0;
}
