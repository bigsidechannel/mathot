#ifndef MATHOT_PROCGEN2D_H
#define MATHOT_PROCGEN2D_H

#include <mathot/rng.h>
#include <mathot/tilemap.h>

/** @file procgen2d.h
 * @brief Allocation-free procedural generation on integer grids.
 * Each call restarts PCG32 from the supplied seed and stream. The caller
 * owns all buffers. Provide disjoint storage for inputs, outputs and scratch.
 * Only scratch may change on failure. Capacities count elements.
 */

/** @brief Limits on grid sides, WFC rule sets and room graphs. */
enum {
  MT_PROC_MAX_SIDE = 8192,
  MT_PROC_MAX_RULES = 32,
  MT_PROC_MAX_ROOMS = 128
};

/** @brief Seed and dimensions. Each dimension must be in [1, 8192]. */
typedef struct {
  MtRngSeed seed;   /**< PCG32 initial state and stream. */
  uint32_t columns; /**< Grid width. */
  uint32_t rows;    /**< Grid height. */
} MtProcGen2D;

/** @brief Row-major storage starting at the lower left, as in MtTilemap2. */
typedef struct {
  uint32_t *cells; /**< Writable cells. */
  size_t capacity; /**< Available cell count. */
} MtProcGrid;

/** @brief Each directional mask allows rule i when bit i is set. */
typedef struct {
  uint32_t tile;   /**< Output tile ID. Zero denotes an empty tile. */
  uint32_t weight; /**< Relative selection weight in [1, 65535]. */
  uint32_t east;   /**< Allowed neighbors to the right. */
  uint32_t north;  /**< Allowed neighbors above. */
  uint32_t west;   /**< Allowed neighbors to the left. */
  uint32_t south;  /**< Allowed neighbors below. */
} MtWfcRule;

/** @brief Scratch record per WFC cell. No initialization required. */
typedef struct {
  uint32_t mask;   /**< Remaining choices. */
  uint32_t queued; /**< Link in the propagation queue. */
  uint32_t next;   /**< Next cell with the same number of choices. */
  uint32_t prev;   /**< Previous cell with the same number of choices. */
} MtWfcCell;

/** @brief Rules and optional initial constraints for wave function collapse. */
typedef struct {
  const MtWfcRule *rules;  /**< Array of rules. */
  size_t count;            /**< Rule count in [1, 32]. */
  const uint32_t *allowed; /**< Nonzero mask per cell, or NULL for all rules. */
  size_t allowed_count;    /**< Mask count. Use zero for NULL. */
  MtWfcCell *scratch;      /**< One scratch record per cell. */
  size_t capacity;         /**< Scratch record count. */
  uint32_t retries; /**< Additional attempts after a conflict, up to 64. */
} MtWfcSpec;

/** @brief Collapse a cell with the fewest choices, then propagate constraints.
 * @param gen Grid dimensions and seed.
 * @param spec Weighted rules, masks and workspace. Neighbors must agree in
 * both directions. A single bit in a cell mask pins the corresponding rule.
 * @param out Complete grid on success.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT for invalid inputs,
 * MT_ERROR_OUT_OF_MEMORY for short buffers or MT_ERROR_UNSUPPORTED if every
 * attempt ends in a conflict.
 */
MtResult mt_procgen2d_wfc(MtProcGen2D gen, MtWfcSpec spec, MtProcGrid out);

/** @brief Cellular automaton parameters for a cave with solid borders. */
typedef struct {
  MtProcGrid scratch;    /**< One temporary value per cell. */
  uint32_t wall_percent; /**< Initial interior wall probability in [0, 100]. */
  uint32_t iterations;   /**< Synchronous smoothing steps in [0, 128]. */
} MtCaveSpec;

/** @brief Generate a cave. Five or more adjacent walls create a wall,
 * four preserve the cell and fewer clear it. All eight neighbors count.
 * @param gen Grid of at least 3 by 3 and seed.
 * @param spec Initial wall density, iteration limit and workspace.
 * @param out Grid with walls set to one and open cells set to zero.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_procgen2d_cave(MtProcGen2D gen, MtCaveSpec spec, MtProcGrid out);

/** @brief Room indices on a directed spanning tree edge. */
typedef struct {
  uint32_t from;        /**< Room already in the tree. */
  uint32_t to;          /**< Room added by this edge. */
  uint32_t distance_sq; /**< Squared Euclidean distance. */
} MtRoomEdge;

/** @brief Minimum spanning tree of a weak Delaunay graph. */
typedef struct {
  MtRoomEdge edges[MT_PROC_MAX_ROOMS - 1]; /**< Edges in insertion order. */
  uint32_t count;                          /**< Number of edges in the tree. */
  uint32_t candidates; /**< Empty-circle edges, including cocircular ties. */
} MtRoomTree;

/** @brief Connect distinct room centers using Prim's algorithm.
 * @param points Grid coordinates in [-8191, 8191] on each axis.
 * @param count Number of points in [1, 128].
 * @param out Tree with count minus one edges. Input order resolves ties.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT.
 */
MtResult mt_procgen2d_connect(const MtTileCoord *points, size_t count,
                              MtRoomTree *out);

/** @brief Binary space partitioning limits. */
typedef struct {
  uint32_t min_room;  /**< Minimum room side in cells, at least two. */
  uint32_t max_rooms; /**< Upper bound on the room count in [1, 128]. */
} MtDungeonSpec;

/** @brief Resulting rooms and passage plan. */
typedef struct {
  MtTileBounds rooms[MT_PROC_MAX_ROOMS]; /**< Half-open room bounds. */
  MtRoomTree tree;                       /**< Passages connecting the rooms. */
  uint32_t count;                        /**< Actual number of rooms. */
} MtDungeon;

/** @brief Place rooms in BSP leaves and dig passages along a spanning tree.
 * @param gen Grid and seed. Allow a one-cell border around the smallest room.
 * @param spec Room limits.
 * @param out Walls are one. Rooms and passages are zero.
 * @param layout Rooms and connections on success.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_procgen2d_dungeon(MtProcGen2D gen, MtDungeonSpec spec,
                              MtProcGrid out, MtDungeon *layout);

/** @brief Workspace and limits for discrete Poisson disk sampling. */
typedef struct {
  MtProcGrid lookup; /**< One index per grid cell suffices for all radii. */
  MtProcGrid active; /**< One index per requested sample. */
  uint32_t radius;   /**< Minimum separation in cells, in [1, 8192]. */
  uint32_t attempts; /**< Candidate trials per active sample in [1, 128]. */
} MtPoissonSpec;

/** @brief Caller-owned point buffer. */
typedef struct {
  MtTileCoord *points; /**< Sample coordinates. */
  size_t capacity;     /**< Requested maximum count, at least one. */
  size_t count;        /**< Number of samples produced on success. */
} MtProcSamples;

/** @brief Select integer points at least radius apart using Bridson sampling.
 * @param gen Sampling domain and seed.
 * @param spec Minimum distance, trial limit and workspace.
 * @param out Stops at capacity or when the active list is empty.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT or MT_ERROR_OUT_OF_MEMORY.
 */
MtResult mt_procgen2d_poisson(MtProcGen2D gen, MtPoissonSpec spec,
                              MtProcSamples *out);

#endif
