#include <mathot/pool.h>

static bool is_power_of_two(size_t v) {
  return v != 0U && ((v & (v - 1U)) == 0U);
}

MtResult mt_handle_pool_init(uint16_t capacity, MtHandlePool *out) {
  if (!out || capacity == 0U || capacity > MT_HANDLE_POOL_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  out->capacity = capacity;
  out->alive_count = 0U;
  out->free_top = capacity;
  for (uint16_t i = 0U; i < capacity; ++i) {
    out->generations[i] = 1U;
    out->occupied[i] = false;
    out->free_stack[i] = (uint16_t)(capacity - 1U - i);
  }
  return MT_SUCCESS;
}

static bool counts_valid(const MtHandlePool *pool) {
  return pool && pool->capacity > 0U && pool->capacity <= MT_HANDLE_POOL_MAX &&
         pool->free_top <= pool->capacity &&
         pool->alive_count == pool->capacity - pool->free_top;
}

MtResult mt_handle_pool_alloc(MtHandlePool *pool, MtHandle *out_handle) {
  if (!counts_valid(pool) || !out_handle) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (pool->free_top == 0U) {
    return MT_ERROR_OUT_OF_MEMORY;
  }
  const uint16_t idx = pool->free_stack[pool->free_top - 1U];
  if (idx >= pool->capacity || pool->occupied[idx] || !pool->generations[idx]) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  pool->free_top -= 1U;
  pool->occupied[idx] = true;
  pool->alive_count += 1U;
  *out_handle = (MtHandle){
      .index = idx,
      .generation = pool->generations[idx],
  };
  return MT_SUCCESS;
}

bool mt_handle_pool_valid(const MtHandlePool *pool, MtHandle handle) {
  if (!counts_valid(pool) || pool->alive_count == 0U ||
      handle.index >= pool->capacity || handle.generation == 0U) {
    return false;
  }
  return pool->occupied[handle.index] &&
         pool->generations[handle.index] == handle.generation;
}

MtResult mt_handle_pool_free(MtHandlePool *pool, MtHandle handle) {
  if (!mt_handle_pool_valid(pool, handle)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  pool->occupied[handle.index] = false;
  uint16_t next_gen = (uint16_t)(pool->generations[handle.index] + 1U);
  if (next_gen == 0U) {
    next_gen = 1U;
  }
  pool->generations[handle.index] = next_gen;
  pool->free_stack[pool->free_top] = handle.index;
  pool->free_top += 1U;
  pool->alive_count -= 1U;
  return MT_SUCCESS;
}

MtResult mt_arena_init(MtArenaSpec spec, MtArena *out) {
  if (!out || !spec.buffer || spec.capacity == 0U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtArena){
      .buffer = spec.buffer,
      .capacity = spec.capacity,
      .offset = 0U,
  };
  return MT_SUCCESS;
}

void *mt_arena_alloc(MtArena *arena, MtArenaAllocSpec spec) {
  if (!arena || !arena->buffer || arena->offset > arena->capacity ||
      spec.size == 0U) {
    return NULL;
  }
  const size_t align = spec.align == 0U ? 1U : spec.align;
  if (!is_power_of_two(align)) {
    return NULL;
  }
  const uintptr_t base = (uintptr_t)(arena->buffer + arena->offset);
  const uintptr_t mask = (uintptr_t)(align - 1U);
  if (base > UINTPTR_MAX - mask) {
    return NULL;
  }
  const uintptr_t aligned = (base + mask) & ~mask;
  const size_t pad = (size_t)(aligned - base);
  if (pad > (arena->capacity - arena->offset)) {
    return NULL;
  }
  const size_t rem = arena->capacity - arena->offset - pad;
  if (spec.size > rem) {
    return NULL;
  }
  uint8_t *ptr = arena->buffer + arena->offset + pad;
  arena->offset += pad + spec.size;
  return ptr;
}

void mt_arena_reset(MtArena *arena) {
  if (!arena) {
    return;
  }
  arena->offset = 0U;
}
