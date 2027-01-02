#include <mathot/editor_vars.h>
#include <math.h>

static_assert(sizeof(float) == sizeof(uint32_t),
              "MtVarStore requires 32-bit IEEE-754 float");

enum : uint64_t {
  VAR_FNV_OFFSET_BASIS = 14695981039346656037ULL,
  VAR_FNV_PRIME = 1099511628211ULL
};

typedef struct {
  const char *lhs;
  const char *rhs;
} VarStrPair;

static void var_zero_bytes(void *dst, size_t len) {
  unsigned char *p = (unsigned char *)dst;
  for (size_t i = 0U; i < len; ++i)
    p[i] = 0U;
}

static bool var_is_alpha(unsigned char c) {
  return (c >= (unsigned char)'A' && c <= (unsigned char)'Z') ||
         (c >= (unsigned char)'a' && c <= (unsigned char)'z');
}

static bool var_is_digit(unsigned char c) {
  return c >= (unsigned char)'0' && c <= (unsigned char)'9';
}

static size_t var_bounded_len(const char *str, size_t limit) {
  if (!str)
    return limit;
  size_t len = 0U;
  while (len < limit && str[len] != '\0')
    ++len;
  return len;
}

static bool var_str_eq(VarStrPair pair) {
  if (!pair.lhs || !pair.rhs)
    return false;
  size_t i = 0U;
  while (pair.lhs[i] != '\0' && pair.rhs[i] != '\0') {
    if (pair.lhs[i] != pair.rhs[i])
      return false;
    ++i;
  }
  return pair.lhs[i] == pair.rhs[i];
}

static void var_copy_cstr(char *dst, size_t cap, const char *src) {
  var_zero_bytes(dst, cap);
  if (!src || cap == 0U)
    return;
  size_t i = 0U;
  while (src[i] != '\0' && i + 1U < cap) {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static bool var_type_valid(MtVarType type) {
  return type == MT_VAR_BOOL || type == MT_VAR_INT64 || type == MT_VAR_FLOAT ||
         type == MT_VAR_STRING;
}

static bool var_reset_mode_valid(MtVarResetMode mode) {
  return mode == MT_VAR_RESET_NON_PERSISTENT || mode == MT_VAR_RESET_ALL;
}

static bool var_store_valid(const MtVarStore *store) {
  return store != nullptr && store->count <= (size_t)MT_VAR_STORE_MAX &&
         store->next_id != 0U;
}

static bool var_value_valid(const MtVarValue *value) {
  if (!value || !var_type_valid(value->type))
    return false;
  if (value->type == MT_VAR_FLOAT)
    return isfinite(value->as_float) != 0;
  if (value->type == MT_VAR_STRING)
    return var_bounded_len(value->as_string, (size_t)MT_VAR_STRING_MAX) <
           (size_t)MT_VAR_STRING_MAX;
  return true;
}

static MtVarValue var_value_canonicalize(const MtVarValue *src) {
  MtVarValue out;
  var_zero_bytes(&out, sizeof(out));
  out.type = src->type;
  switch (src->type) {
  case MT_VAR_BOOL:
    out.as_bool = src->as_bool ? true : false;
    break;
  case MT_VAR_INT64:
    out.as_int64 = src->as_int64;
    break;
  case MT_VAR_FLOAT:
    out.as_float = src->as_float == 0.0f ? 0.0f : src->as_float;
    break;
  case MT_VAR_STRING:
    var_copy_cstr(out.as_string, sizeof(out.as_string), src->as_string);
    break;
  }
  return out;
}

static uint32_t var_float_bits(float value) {
  union {
    float f;
    uint32_t u;
  } bits;
  bits.f = value == 0.0f ? 0.0f : value;
  return bits.u;
}

static bool var_find_index_by_id(const MtVarStore *store, uint64_t id,
                                 size_t *out_index) {
  if (!var_store_valid(store) || id == 0U || !out_index)
    return false;
  for (size_t i = 0U; i < store->count; ++i) {
    if (store->entries[i].id == id) {
      *out_index = i;
      return true;
    }
  }
  return false;
}

static bool var_name_exists_in_scope(const MtVarStore *store,
                                     MtVarScopeKey scope_key, const char *name,
                                     uint64_t ignore_id) {
  for (size_t i = 0U; i < store->count; ++i) {
    const MtVarEntry *e = &store->entries[i];
    if (ignore_id != 0U && e->id == ignore_id)
      continue;
    if (e->scope == scope_key.scope &&
        e->owner_node_id == scope_key.owner_node_id &&
        var_str_eq((VarStrPair){.lhs = e->name, .rhs = name})) {
      return true;
    }
  }
  return false;
}

static void var_fnv_byte(uint64_t *hash, unsigned char byte) {
  *hash ^= (uint64_t)byte;
  *hash *= (uint64_t)VAR_FNV_PRIME;
}

static void var_fnv_bytes(uint64_t *hash, const unsigned char *data,
                          size_t len) {
  for (size_t i = 0U; i < len; ++i)
    var_fnv_byte(hash, data[i]);
}

static void var_fnv_u32(uint64_t *hash, uint32_t val) {
  for (unsigned shift = 0U; shift < 32U; shift += 8U)
    var_fnv_byte(hash, (unsigned char)((val >> shift) & 0xFFU));
}

static void var_fnv_u64(uint64_t *hash, uint64_t val) {
  for (unsigned shift = 0U; shift < 64U; shift += 8U)
    var_fnv_byte(hash, (unsigned char)((val >> shift) & 0xFFULL));
}

static void var_fnv_value(uint64_t *hash, const MtVarValue *val) {
  var_fnv_u32(hash, (uint32_t)val->type);
  switch (val->type) {
  case MT_VAR_BOOL:
    var_fnv_byte(hash, val->as_bool ? 1U : 0U);
    break;
  case MT_VAR_INT64:
    var_fnv_u64(hash, (uint64_t)val->as_int64);
    break;
  case MT_VAR_FLOAT:
    var_fnv_u32(hash, var_float_bits(val->as_float));
    break;
  case MT_VAR_STRING: {
    const size_t len =
        var_bounded_len(val->as_string, (size_t)MT_VAR_STRING_MAX);
    var_fnv_u32(hash, (uint32_t)len);
    var_fnv_bytes(hash, (const unsigned char *)val->as_string, len);
    break;
  }
  }
}

void mt_var_store_init(MtVarStore *store) {
  if (!store)
    return;
  var_zero_bytes(store, sizeof(*store));
  store->next_id = 1U;
}

bool mt_var_name_valid(const char *name) {
  if (!name || name[0] == '\0')
    return false;
  const unsigned char first = (unsigned char)name[0];
  if (!var_is_alpha(first) && first != (unsigned char)'_')
    return false;
  size_t len = 1U;
  while (name[len] != '\0') {
    if (len + 1U >= (size_t)MT_VAR_NAME_MAX)
      return false;
    const unsigned char c = (unsigned char)name[len];
    if (!var_is_alpha(c) && !var_is_digit(c) && c != (unsigned char)'_')
      return false;
    ++len;
  }
  return true;
}

bool mt_var_scope_key_valid(MtVarScopeKey key) {
  switch (key.scope) {
  case MT_VAR_SCOPE_PROJECT:
  case MT_VAR_SCOPE_SCENE:
    return key.owner_node_id == 0U;
  case MT_VAR_SCOPE_NODE:
    return key.owner_node_id != 0U;
  }
  return false;
}

MtVarValue mt_var_value_bool(bool value) {
  MtVarValue out;
  var_zero_bytes(&out, sizeof(out));
  out.type = MT_VAR_BOOL;
  out.as_bool = value ? true : false;
  return out;
}

MtVarValue mt_var_value_int64(int64_t value) {
  MtVarValue out;
  var_zero_bytes(&out, sizeof(out));
  out.type = MT_VAR_INT64;
  out.as_int64 = value;
  return out;
}

MtVarValue mt_var_value_float(float value) {
  MtVarValue out;
  var_zero_bytes(&out, sizeof(out));
  out.type = MT_VAR_FLOAT;
  out.as_float = value;
  return out;
}

MtResult mt_var_value_string(const char *text, MtVarValue *out) {
  if (!text || !out)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t len = var_bounded_len(text, (size_t)MT_VAR_STRING_MAX);
  if (len >= (size_t)MT_VAR_STRING_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  var_zero_bytes(out, sizeof(*out));
  out->type = MT_VAR_STRING;
  for (size_t i = 0U; i < len; ++i)
    out->as_string[i] = text[i];
  out->as_string[len] = '\0';
  return MT_SUCCESS;
}

bool mt_var_value_equal(MtVarValuePair pair) {
  if (!pair.lhs || !pair.rhs)
    return false;
  if (!var_value_valid(pair.lhs) || !var_value_valid(pair.rhs))
    return false;
  if (pair.lhs->type != pair.rhs->type)
    return false;
  switch (pair.lhs->type) {
  case MT_VAR_BOOL:
    return (pair.lhs->as_bool ? true : false) ==
           (pair.rhs->as_bool ? true : false);
  case MT_VAR_INT64:
    return pair.lhs->as_int64 == pair.rhs->as_int64;
  case MT_VAR_FLOAT:
    return pair.lhs->as_float == pair.rhs->as_float;
  case MT_VAR_STRING:
    return var_str_eq(
        (VarStrPair){.lhs = pair.lhs->as_string, .rhs = pair.rhs->as_string});
  }
  return false;
}

MtResult mt_var_define(MtVarStore *store, const MtVarSpec *spec,
                       uint64_t *out_id) {
  if (!var_store_valid(store) || !spec)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtVarScopeKey scope_key = {.scope = spec->scope,
                                   .owner_node_id = spec->owner_node_id};
  if (!mt_var_scope_key_valid(scope_key))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!mt_var_name_valid(spec->name))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!var_type_valid(spec->type) || spec->initial_value.type != spec->type)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!var_value_valid(&spec->initial_value))
    return MT_ERROR_INVALID_ARGUMENT;
  if (var_name_exists_in_scope(store, scope_key, spec->name, 0U))
    return MT_ERROR_INVALID_ARGUMENT;
  if (store->count >= (size_t)MT_VAR_STORE_MAX || store->next_id == UINT64_MAX)
    return MT_ERROR_OUT_OF_MEMORY;

  MtVarEntry *slot = &store->entries[store->count];
  var_zero_bytes(slot, sizeof(*slot));
  const uint64_t assigned_id = store->next_id;
  store->next_id = assigned_id + 1U;
  slot->id = assigned_id;
  slot->scope = spec->scope;
  slot->owner_node_id = spec->owner_node_id;
  var_copy_cstr(slot->name, sizeof(slot->name), spec->name);
  slot->type = spec->type;
  slot->initial_value = var_value_canonicalize(&spec->initial_value);
  slot->current_value = slot->initial_value;
  slot->persistent = spec->persistent ? true : false;
  slot->change_counter = 0U;
  ++store->count;
  if (out_id)
    *out_id = assigned_id;
  return MT_SUCCESS;
}

MtResult mt_var_remove(MtVarStore *store, uint64_t id) {
  size_t index = 0U;
  if (!var_find_index_by_id(store, id, &index))
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = index; i + 1U < store->count; ++i)
    store->entries[i] = store->entries[i + 1U];
  --store->count;
  var_zero_bytes(&store->entries[store->count], sizeof(store->entries[0]));
  return MT_SUCCESS;
}

MtResult mt_var_remove_node(MtVarStore *store, uint64_t owner_node_id,
                            size_t *out_removed) {
  if (!var_store_valid(store) || owner_node_id == 0U)
    return MT_ERROR_INVALID_ARGUMENT;
  size_t write = 0U;
  size_t removed = 0U;
  for (size_t read = 0U; read < store->count; ++read) {
    const MtVarEntry *e = &store->entries[read];
    if (e->scope == MT_VAR_SCOPE_NODE && e->owner_node_id == owner_node_id) {
      ++removed;
      continue;
    }
    if (write != read)
      store->entries[write] = store->entries[read];
    ++write;
  }
  for (size_t i = write; i < store->count; ++i)
    var_zero_bytes(&store->entries[i], sizeof(store->entries[0]));
  store->count = write;
  if (out_removed)
    *out_removed = removed;
  return MT_SUCCESS;
}

MtResult mt_var_rename(MtVarStore *store, uint64_t id, const char *new_name) {
  size_t index = 0U;
  if (!mt_var_name_valid(new_name))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!var_find_index_by_id(store, id, &index))
    return MT_ERROR_INVALID_ARGUMENT;
  MtVarEntry *entry = &store->entries[index];
  const MtVarScopeKey scope_key = {.scope = entry->scope,
                                   .owner_node_id = entry->owner_node_id};
  if (var_name_exists_in_scope(store, scope_key, new_name, entry->id))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!var_str_eq((VarStrPair){.lhs = entry->name, .rhs = new_name}))
    var_copy_cstr(entry->name, sizeof(entry->name), new_name);
  return MT_SUCCESS;
}

MtResult mt_var_set(MtVarStore *store, uint64_t id, MtVarValue value) {
  size_t index = 0U;
  if (!var_value_valid(&value))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!var_find_index_by_id(store, id, &index))
    return MT_ERROR_INVALID_ARGUMENT;
  MtVarEntry *entry = &store->entries[index];
  if (value.type != entry->type)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtVarValue canon = var_value_canonicalize(&value);
  if (!mt_var_value_equal(
          (MtVarValuePair){.lhs = &entry->current_value, .rhs = &canon})) {
    entry->current_value = canon;
    ++entry->change_counter;
    ++store->change_counter;
  }
  return MT_SUCCESS;
}

MtResult mt_var_set_initial(MtVarStore *store, uint64_t id, MtVarValue value) {
  size_t index = 0U;
  if (!var_value_valid(&value))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!var_find_index_by_id(store, id, &index))
    return MT_ERROR_INVALID_ARGUMENT;
  MtVarEntry *entry = &store->entries[index];
  if (value.type != entry->type)
    return MT_ERROR_INVALID_ARGUMENT;
  entry->initial_value = var_value_canonicalize(&value);
  return MT_SUCCESS;
}

MtResult mt_var_set_persistent(MtVarStore *store, uint64_t id,
                               bool persistent) {
  size_t index = 0U;
  if (!var_find_index_by_id(store, id, &index))
    return MT_ERROR_INVALID_ARGUMENT;
  store->entries[index].persistent = persistent ? true : false;
  return MT_SUCCESS;
}

MtResult mt_var_reset_one(MtVarStore *store, uint64_t id, bool *out_changed) {
  size_t index = 0U;
  if (!var_find_index_by_id(store, id, &index))
    return MT_ERROR_INVALID_ARGUMENT;
  MtVarEntry *entry = &store->entries[index];
  bool changed = false;
  if (!mt_var_value_equal((MtVarValuePair){.lhs = &entry->current_value,
                                           .rhs = &entry->initial_value})) {
    entry->current_value = entry->initial_value;
    ++entry->change_counter;
    ++store->change_counter;
    changed = true;
  }
  if (out_changed)
    *out_changed = changed;
  return MT_SUCCESS;
}

MtResult mt_var_reset_scope(MtVarStore *store, MtVarScopeKey scope_key,
                            MtVarResetMode mode, size_t *out_changed) {
  if (!var_store_valid(store) || !mt_var_scope_key_valid(scope_key) ||
      !var_reset_mode_valid(mode)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  size_t changed = 0U;
  for (size_t i = 0U; i < store->count; ++i) {
    MtVarEntry *entry = &store->entries[i];
    if (entry->scope != scope_key.scope ||
        entry->owner_node_id != scope_key.owner_node_id) {
      continue;
    }
    if (mode == MT_VAR_RESET_NON_PERSISTENT && entry->persistent)
      continue;
    if (!mt_var_value_equal((MtVarValuePair){.lhs = &entry->current_value,
                                             .rhs = &entry->initial_value})) {
      entry->current_value = entry->initial_value;
      ++entry->change_counter;
      ++store->change_counter;
      ++changed;
    }
  }
  if (out_changed)
    *out_changed = changed;
  return MT_SUCCESS;
}

MtResult mt_var_reset_all(MtVarStore *store, MtVarResetMode mode,
                          size_t *out_changed) {
  if (!var_store_valid(store) || !var_reset_mode_valid(mode))
    return MT_ERROR_INVALID_ARGUMENT;
  size_t changed = 0U;
  for (size_t i = 0U; i < store->count; ++i) {
    MtVarEntry *entry = &store->entries[i];
    if (mode == MT_VAR_RESET_NON_PERSISTENT && entry->persistent)
      continue;
    if (!mt_var_value_equal((MtVarValuePair){.lhs = &entry->current_value,
                                             .rhs = &entry->initial_value})) {
      entry->current_value = entry->initial_value;
      ++entry->change_counter;
      ++store->change_counter;
      ++changed;
    }
  }
  if (out_changed)
    *out_changed = changed;
  return MT_SUCCESS;
}

const MtVarEntry *mt_var_get(const MtVarStore *store, uint64_t id) {
  size_t index = 0U;
  if (!var_find_index_by_id(store, id, &index))
    return nullptr;
  return &store->entries[index];
}

const MtVarEntry *mt_var_find(const MtVarStore *store, MtVarScopeKey scope_key,
                              const char *name) {
  if (!var_store_valid(store) || !mt_var_scope_key_valid(scope_key) ||
      !mt_var_name_valid(name)) {
    return nullptr;
  }
  for (size_t i = 0U; i < store->count; ++i) {
    const MtVarEntry *e = &store->entries[i];
    if (e->scope == scope_key.scope &&
        e->owner_node_id == scope_key.owner_node_id &&
        var_str_eq((VarStrPair){.lhs = e->name, .rhs = name})) {
      return e;
    }
  }
  return nullptr;
}

const MtVarEntry *mt_var_at(const MtVarStore *store, size_t index) {
  if (!var_store_valid(store) || index >= store->count)
    return nullptr;
  return &store->entries[index];
}

MtResult mt_var_get_value(const MtVarStore *store, uint64_t id,
                          MtVarValue *out_value) {
  size_t index = 0U;
  if (!out_value || !var_find_index_by_id(store, id, &index))
    return MT_ERROR_INVALID_ARGUMENT;
  *out_value = store->entries[index].current_value;
  return MT_SUCCESS;
}

size_t mt_var_count_persistent(const MtVarStore *store) {
  if (!var_store_valid(store))
    return 0U;
  size_t total = 0U;
  for (size_t i = 0U; i < store->count; ++i) {
    if (store->entries[i].persistent)
      ++total;
  }
  return total;
}

size_t mt_var_count_scope(const MtVarStore *store, MtVarScopeKey scope_key) {
  if (!var_store_valid(store) || !mt_var_scope_key_valid(scope_key))
    return 0U;
  size_t total = 0U;
  for (size_t i = 0U; i < store->count; ++i) {
    const MtVarEntry *e = &store->entries[i];
    if (e->scope == scope_key.scope &&
        e->owner_node_id == scope_key.owner_node_id) {
      ++total;
    }
  }
  return total;
}

uint64_t mt_var_store_hash(const MtVarStore *store) {
  uint64_t hash = (uint64_t)VAR_FNV_OFFSET_BASIS;
  if (!store)
    return hash;
  static const unsigned char kTag[7] = {'M', 'T', 'V', 'A', 'R', 'S', '1'};
  var_fnv_bytes(&hash, kTag, sizeof(kTag));
  var_fnv_u64(&hash, store->next_id);
  var_fnv_u64(&hash, store->change_counter);
  var_fnv_u64(&hash, (uint64_t)store->count);
  const size_t limit = store->count <= (size_t)MT_VAR_STORE_MAX
                           ? store->count
                           : (size_t)MT_VAR_STORE_MAX;
  for (size_t i = 0U; i < limit; ++i) {
    const MtVarEntry *e = &store->entries[i];
    var_fnv_u64(&hash, e->id);
    var_fnv_u32(&hash, (uint32_t)e->scope);
    var_fnv_u64(&hash, e->owner_node_id);
    var_fnv_u32(&hash, (uint32_t)e->type);
    var_fnv_byte(&hash, e->persistent ? 1U : 0U);
    var_fnv_u64(&hash, e->change_counter);
    const size_t name_len = var_bounded_len(e->name, (size_t)MT_VAR_NAME_MAX);
    var_fnv_u32(&hash, (uint32_t)name_len);
    var_fnv_bytes(&hash, (const unsigned char *)e->name, name_len);
    var_fnv_value(&hash, &e->initial_value);
    var_fnv_value(&hash, &e->current_value);
  }
  return hash;
}
