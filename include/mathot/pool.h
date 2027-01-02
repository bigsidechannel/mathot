#ifndef MATHOT_POOL_H
#define MATHOT_POOL_H

#include <mathot/log.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @file pool.h
 * @brief Generational handle pool (MtHandlePool) and fixed-buffer aligned
 * linear arena allocator (MtArena).
 */

/** @brief Maximum number of slots in the handle pool. */
#define MT_HANDLE_POOL_MAX 512U

/** @brief Generation-protected 32-bit object handle. */
typedef struct {
  uint16_t index;      /**< Slot index. */
  uint16_t generation; /**< Slot generation number (0 is invalid). */
} MtHandle;

/** @brief Fixed-capacity handle pool that detects dangling handles. */
typedef struct {
  uint16_t capacity;    /**< Active slot capacity [1..MT_HANDLE_POOL_MAX]. */
  uint16_t alive_count; /**< Number of currently allocated slots. */
  uint16_t free_top;    /**< Free stack top index. */
  /** Current generation number of each slot. */
  uint16_t generations[MT_HANDLE_POOL_MAX];
  /** Stack of free slot indices. */
  uint16_t free_stack[MT_HANDLE_POOL_MAX];
  /** Slot occupancy flags. */
  bool occupied[MT_HANDLE_POOL_MAX];
} MtHandlePool;

/** @brief Linear arena initialization parameters. */
typedef struct {
  uint8_t *buffer; /**< Raw memory block provided by the caller. */
  size_t capacity; /**< Byte capacity of the block (> 0). */
} MtArenaSpec;

/** @brief Linear memory arena without dynamic allocation. */
typedef struct {
  uint8_t *buffer; /**< Raw memory start. */
  size_t capacity; /**< Total byte capacity. */
  size_t offset;   /**< Number of bytes used. */
} MtArena;

/** @brief Arena allocation request (size and alignment). */
typedef struct {
  size_t size;  /**< Requested byte size (> 0). */
  size_t align; /**< Power-of-two alignment (0 is treated as 1). */
} MtArenaAllocSpec;

/**
 * @brief Initializes the generational handle pool with the given capacity.
 * @param capacity Number of slots [1..MT_HANDLE_POOL_MAX].
 * @param out Pool to initialize.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_handle_pool_init(uint16_t capacity, MtHandlePool *out);

/**
 * @brief Allocates a new generational handle from the pool.
 * @param pool Active pool.
 * @param out_handle Produced valid handle.
 * @return MT_SUCCESS, MT_ERROR_INVALID_ARGUMENT on invalid input, or
 * MT_ERROR_OUT_OF_MEMORY if the pool is full.
 */
MtResult mt_handle_pool_alloc(MtHandlePool *pool, MtHandle *out_handle);

/**
 * @brief Tests whether the handle is still live in the pool and in the same
 * generation.
 * @param pool Active pool.
 * @param handle Handle to check.
 * @return True if valid, false otherwise.
 */
bool mt_handle_pool_valid(const MtHandlePool *pool, MtHandle handle);

/**
 * @brief Frees a valid handle and increments the slot generation.
 * @param pool Active pool.
 * @param handle Handle to free.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on an invalid/stale handle.
 */
MtResult mt_handle_pool_free(MtHandlePool *pool, MtHandle handle);

/**
 * @brief Initializes a linear arena over the caller's buffer.
 * @param spec Buffer pointer and capacity.
 * @param out Arena to initialize.
 * @return MT_SUCCESS or MT_ERROR_INVALID_ARGUMENT on invalid input.
 */
MtResult mt_arena_init(MtArenaSpec spec, MtArena *out);

/**
 * @brief Allocates an aligned memory slice from the arena.
 * @param arena Active arena.
 * @param spec Byte size and power-of-two alignment.
 * @return Aligned pointer or NULL on insufficient space/invalid input.
 */
void *mt_arena_alloc(MtArena *arena, MtArenaAllocSpec spec);

/**
 * @brief Rewinds the arena to the start, freeing all allocations in one step.
 * @param arena Arena to reset. NULL is a no-op.
 */
void mt_arena_reset(MtArena *arena);

#endif
