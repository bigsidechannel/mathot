#include <math.h>
#include <mathot/editor_vars.h>

static_assert(sizeof(float) == sizeof(uint32_t),
              "MtVarStore codec requires 32-bit IEEE-754 float");

enum : uint64_t {
  VC_FNV_OFFSET = 14695981039346656037ULL,
  VC_FNV_PRIME = 1099511628211ULL
};

typedef struct {
  char *data;
  size_t cap;
  size_t len;
} VarOutBuf;

typedef struct {
  const char *data;
  size_t len;
} VarSlice;

typedef struct {
  const char *lhs;
  const char *rhs;
} VarNamePair;

static void vc_zero(void *dst, size_t len) {
  unsigned char *p = (unsigned char *)dst;
  for (size_t i = 0U; i < len; ++i)
    p[i] = 0U;
}

static void vc_set_status(MtVarPersistStatus *out, MtVarPersistStatus st) {
  if (out)
    *out = st;
}

static size_t vc_bounded_len(const char *str, size_t limit) {
  if (!str)
    return limit;
  size_t n = 0U;
  while (n < limit && str[n] != '\0')
    ++n;
  return n;
}

static bool vc_cstr_eq(VarNamePair pair) {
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

static void vc_copy_cstr(char *dst, size_t cap, const char *src) {
  vc_zero(dst, cap);
  if (!src || cap == 0U)
    return;
  size_t i = 0U;
  while (src[i] != '\0' && i + 1U < cap) {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static bool vc_type_valid(MtVarType type) {
  return type == MT_VAR_BOOL || type == MT_VAR_INT64 || type == MT_VAR_FLOAT ||
         type == MT_VAR_STRING;
}

static bool vc_store_valid(const MtVarStore *store) {
  return store != nullptr && store->count <= (size_t)MT_VAR_STORE_MAX &&
         store->next_id != 0U;
}

static bool vc_value_valid(const MtVarValue *val) {
  if (!val || !vc_type_valid(val->type))
    return false;
  if (val->type == MT_VAR_FLOAT)
    return isfinite(val->as_float) != 0;
  if (val->type == MT_VAR_STRING)
    return vc_bounded_len(val->as_string, (size_t)MT_VAR_STRING_MAX) <
           (size_t)MT_VAR_STRING_MAX;
  return true;
}

static uint32_t vc_float_to_bits(float v) {
  union {
    float f;
    uint32_t u;
  } u;
  u.f = v == 0.0f ? 0.0f : v;
  return u.u;
}

static float vc_bits_to_float(uint32_t bits) {
  union {
    float f;
    uint32_t u;
  } u;
  u.u = bits;
  return u.f;
}

static MtVarValue vc_canonicalize_value(const MtVarValue *src) {
  MtVarValue out;
  vc_zero(&out, sizeof(out));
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
    vc_copy_cstr(out.as_string, sizeof(out.as_string), src->as_string);
    break;
  }
  return out;
}

static uint64_t vc_fnv_bytes(uint64_t h, const unsigned char *data,
                             size_t len) {
  for (size_t i = 0U; i < len; ++i) {
    h ^= (uint64_t)data[i];
    h *= (uint64_t)VC_FNV_PRIME;
  }
  return h;
}

static uint64_t vc_fnv_u32(uint64_t h, uint32_t v) {
  unsigned char b[4];
  for (unsigned i = 0U; i < 4U; ++i)
    b[i] = (unsigned char)((v >> (i * 8U)) & 0xFFU);
  return vc_fnv_bytes(h, b, sizeof(b));
}

static uint64_t vc_fnv_u64(uint64_t h, uint64_t v) {
  unsigned char b[8];
  for (unsigned i = 0U; i < 8U; ++i)
    b[i] = (unsigned char)((v >> (i * 8U)) & 0xFFULL);
  return vc_fnv_bytes(h, b, sizeof(b));
}

static uint64_t vc_fnv_value(uint64_t h, const MtVarValue *val) {
  h = vc_fnv_u32(h, (uint32_t)val->type);
  switch (val->type) {
  case MT_VAR_BOOL: {
    const unsigned char b = val->as_bool ? 1U : 0U;
    return vc_fnv_bytes(h, &b, 1U);
  }
  case MT_VAR_INT64:
    return vc_fnv_u64(h, (uint64_t)val->as_int64);
  case MT_VAR_FLOAT:
    return vc_fnv_u32(h, vc_float_to_bits(val->as_float));
  case MT_VAR_STRING: {
    const size_t n = vc_bounded_len(val->as_string, (size_t)MT_VAR_STRING_MAX);
    h = vc_fnv_u32(h, (uint32_t)n);
    return vc_fnv_bytes(h, (const unsigned char *)val->as_string, n);
  }
  }
  return h;
}

static bool vc_buf_putc(VarOutBuf *out, char c) {
  if (!out || !out->data || out->len + 1U >= out->cap)
    return false;
  out->data[out->len++] = c;
  out->data[out->len] = '\0';
  return true;
}

static bool vc_buf_puts(VarOutBuf *out, const char *s) {
  if (!s)
    return false;
  for (size_t i = 0U; s[i] != '\0'; ++i) {
    if (!vc_buf_putc(out, s[i]))
      return false;
  }
  return true;
}

static bool vc_buf_put_u64(VarOutBuf *out, uint64_t v) {
  char digits[24];
  size_t n = 0U;
  do {
    digits[n++] = (char)('0' + (int)(v % 10ULL));
    v /= 10ULL;
  } while (v != 0ULL && n < sizeof(digits));
  while (n > 0U) {
    if (!vc_buf_putc(out, digits[--n]))
      return false;
  }
  return true;
}

static bool vc_buf_put_i64(VarOutBuf *out, int64_t v) {
  if (v < 0) {
    if (!vc_buf_putc(out, '-'))
      return false;
    const uint64_t mag = (uint64_t)(-(v + 1)) + 1ULL;
    return vc_buf_put_u64(out, mag);
  }
  return vc_buf_put_u64(out, (uint64_t)v);
}

static char vc_hex_nibble(unsigned v) {
  static const char kHex[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                                '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
  return kHex[v & 0xFU];
}

static bool vc_buf_put_hex32(VarOutBuf *out, uint32_t v) {
  for (unsigned shift = 28U; shift <= 28U; shift -= 4U) {
    if (!vc_buf_putc(out, vc_hex_nibble((unsigned)((v >> shift) & 0xFU))))
      return false;
    if (shift == 0U)
      break;
  }
  return true;
}

static bool vc_buf_put_hex64(VarOutBuf *out, uint64_t v) {
  for (unsigned shift = 60U; shift <= 60U; shift -= 4U) {
    if (!vc_buf_putc(out, vc_hex_nibble((unsigned)((v >> shift) & 0xFULL))))
      return false;
    if (shift == 0U)
      break;
  }
  return true;
}

static bool vc_buf_put_value(VarOutBuf *out, const MtVarValue *val) {
  if (!vc_value_valid(val))
    return false;
  switch (val->type) {
  case MT_VAR_BOOL:
    return vc_buf_putc(out, val->as_bool ? '1' : '0');
  case MT_VAR_INT64:
    return vc_buf_put_i64(out, val->as_int64);
  case MT_VAR_FLOAT:
    return vc_buf_put_hex32(out, vc_float_to_bits(val->as_float));
  case MT_VAR_STRING: {
    const size_t n = vc_bounded_len(val->as_string, (size_t)MT_VAR_STRING_MAX);
    for (size_t i = 0U; i < n; ++i) {
      const unsigned char b = (unsigned char)val->as_string[i];
      if (!vc_buf_putc(out, vc_hex_nibble((unsigned)(b >> 4U))) ||
          !vc_buf_putc(out, vc_hex_nibble((unsigned)(b & 0xFU))))
        return false;
    }
    return true;
  }
  }
  return false;
}

static int vc_hex_digit(char c) {
  if (c >= '0' && c <= '9')
    return (int)(c - '0');
  if (c >= 'a' && c <= 'f')
    return (int)(c - 'a') + 10;
  if (c >= 'A' && c <= 'F')
    return (int)(c - 'A') + 10;
  return -1;
}

static bool vc_parse_u64(VarSlice s, uint64_t *out) {
  if (!s.data || s.len == 0U || !out)
    return false;
  uint64_t acc = 0ULL;
  for (size_t i = 0U; i < s.len; ++i) {
    const char c = s.data[i];
    if (c < '0' || c > '9')
      return false;
    const uint64_t d = (uint64_t)(c - '0');
    if (acc > (UINT64_MAX - d) / 10ULL)
      return false;
    acc = acc * 10ULL + d;
  }
  *out = acc;
  return true;
}

static bool vc_parse_i64(VarSlice s, int64_t *out) {
  if (!s.data || s.len == 0U || !out)
    return false;
  bool neg = false;
  size_t pos = 0U;
  if (s.data[0] == '-') {
    neg = true;
    pos = 1U;
    if (pos >= s.len)
      return false;
  }
  const uint64_t max_mag =
      neg ? (uint64_t)INT64_MAX + 1ULL : (uint64_t)INT64_MAX;
  uint64_t acc = 0ULL;
  for (size_t i = pos; i < s.len; ++i) {
    const char c = s.data[i];
    if (c < '0' || c > '9')
      return false;
    const uint64_t d = (uint64_t)(c - '0');
    if (acc > (max_mag - d) / 10ULL)
      return false;
    acc = acc * 10ULL + d;
  }
  if (neg) {
    if (acc == (uint64_t)INT64_MAX + 1ULL)
      *out = INT64_MIN;
    else
      *out = -(int64_t)acc;
  } else {
    *out = (int64_t)acc;
  }
  return true;
}

static bool vc_parse_hex32(VarSlice s, uint32_t *out) {
  if (!s.data || s.len != 8U || !out)
    return false;
  uint32_t acc = 0U;
  for (size_t i = 0U; i < 8U; ++i) {
    const int d = vc_hex_digit(s.data[i]);
    if (d < 0)
      return false;
    acc = (acc << 4U) | (uint32_t)d;
  }
  *out = acc;
  return true;
}

static bool vc_parse_hex64(VarSlice s, uint64_t *out) {
  if (!s.data || s.len != 16U || !out)
    return false;
  uint64_t acc = 0ULL;
  for (size_t i = 0U; i < 16U; ++i) {
    const int d = vc_hex_digit(s.data[i]);
    if (d < 0)
      return false;
    acc = (acc << 4U) | (uint64_t)d;
  }
  *out = acc;
  return true;
}

static bool vc_parse_value(MtVarType type, VarSlice s, MtVarValue *out) {
  if (!out || (!s.data && s.len > 0U))
    return false;
  MtVarValue parsed;
  vc_zero(&parsed, sizeof(parsed));
  parsed.type = type;
  switch (type) {
  case MT_VAR_BOOL:
    if (s.len != 1U || (s.data[0] != '0' && s.data[0] != '1'))
      return false;
    parsed.as_bool = s.data[0] == '1';
    *out = parsed;
    return true;
  case MT_VAR_INT64: {
    int64_t v = 0;
    if (!vc_parse_i64(s, &v))
      return false;
    parsed.as_int64 = v;
    *out = parsed;
    return true;
  }
  case MT_VAR_FLOAT: {
    uint32_t bits = 0U;
    if (!vc_parse_hex32(s, &bits))
      return false;
    const float fv = vc_bits_to_float(bits);
    if (!isfinite(fv))
      return false;
    parsed.as_float = fv == 0.0f ? 0.0f : fv;
    *out = parsed;
    return true;
  }
  case MT_VAR_STRING: {
    if ((s.len & 1U) != 0U)
      return false;
    const size_t nbytes = s.len / 2U;
    if (nbytes >= (size_t)MT_VAR_STRING_MAX)
      return false;
    for (size_t i = 0U; i < nbytes; ++i) {
      const int hi = vc_hex_digit(s.data[i * 2U]);
      const int lo = vc_hex_digit(s.data[i * 2U + 1U]);
      if (hi < 0 || lo < 0)
        return false;
      const unsigned char byte = (unsigned char)((hi << 4) | lo);
      if (byte == 0U)
        return false;
      parsed.as_string[i] = (char)byte;
    }
    parsed.as_string[nbytes] = '\0';
    *out = parsed;
    return true;
  }
  }
  return false;
}

static bool vc_slice_eq_lit(VarSlice s, const char *lit) {
  size_t i = 0U;
  while (lit[i] != '\0') {
    if (i >= s.len || s.data[i] != lit[i])
      return false;
    ++i;
  }
  return i == s.len;
}

static bool vc_slice_starts_with(VarSlice s, const char *prefix,
                                 size_t *out_plen) {
  size_t i = 0U;
  while (prefix[i] != '\0') {
    if (i >= s.len || s.data[i] != prefix[i])
      return false;
    ++i;
  }
  if (out_plen)
    *out_plen = i;
  return true;
}

static bool vc_split_next_pipe(VarSlice *rest, VarSlice *out_field) {
  if (!rest || !out_field)
    return false;
  for (size_t i = 0U; i < rest->len; ++i) {
    if (rest->data[i] == '|') {
      out_field->data = rest->data;
      out_field->len = i;
      rest->data += i + 1U;
      rest->len -= i + 1U;
      return true;
    }
  }
  return false;
}

static bool vc_has_embedded_nul(const char *text, size_t len) {
  for (size_t i = 0U; i < len; ++i) {
    if (text[i] == '\0')
      return true;
  }
  return false;
}

static bool vc_next_line(VarSlice *src, VarSlice *out_line) {
  if (!src || !out_line || src->len == 0U)
    return false;
  size_t nl = 0U;
  while (nl < src->len && src->data[nl] != '\n')
    ++nl;
  size_t trimmed = nl;
  if (trimmed > 0U && src->data[trimmed - 1U] == '\r')
    --trimmed;
  out_line->data = src->data;
  out_line->len = trimmed;
  const size_t adv = nl < src->len ? nl + 1U : nl;
  src->data += adv;
  src->len -= adv;
  return true;
}

static void vc_sort_records_by_id(MtVarPersistRecord *items, size_t count) {
  for (size_t i = 1U; i < count; ++i) {
    const MtVarPersistRecord key = items[i];
    size_t j = i;
    while (j > 0U && items[j - 1U].id > key.id) {
      items[j] = items[j - 1U];
      --j;
    }
    items[j] = key;
  }
}

static bool vc_record_valid(const MtVarPersistRecord *rec,
                            MtVarPersistStatus *out_status) {
  if (!rec || rec->id == 0U) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return false;
  }
  if (!mt_var_scope_key_valid((MtVarScopeKey){
          .scope = rec->scope, .owner_node_id = rec->owner_node_id})) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SCOPE_MISMATCH);
    return false;
  }
  if (!vc_type_valid(rec->type) || rec->value.type != rec->type) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_TYPE_MISMATCH);
    return false;
  }
  if (!vc_value_valid(&rec->value)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_INVALID_VALUE);
    return false;
  }
  if (!mt_var_name_valid(rec->name)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return false;
  }
  return true;
}

void mt_var_persist_init(MtVarPersistSnapshot *snap) {
  if (!snap)
    return;
  vc_zero(snap, sizeof(*snap));
}

MtResult mt_var_persist_capture(const MtVarStore *store,
                                MtVarPersistSnapshot *out_snap) {
  if (!vc_store_valid(store) || !out_snap)
    return MT_ERROR_INVALID_ARGUMENT;

  MtVarPersistSnapshot tmp;
  mt_var_persist_init(&tmp);
  for (size_t i = 0U; i < store->count; ++i) {
    const MtVarEntry *e = &store->entries[i];
    if (!e->persistent)
      continue;
    if (e->id == 0U ||
        !mt_var_scope_key_valid((MtVarScopeKey){
            .scope = e->scope, .owner_node_id = e->owner_node_id}) ||
        !vc_type_valid(e->type) || e->current_value.type != e->type ||
        !vc_value_valid(&e->current_value) || !mt_var_name_valid(e->name)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (tmp.count >= (size_t)MT_VAR_PERSIST_MAX)
      return MT_ERROR_OUT_OF_MEMORY;
    MtVarPersistRecord *dst = &tmp.items[tmp.count++];
    vc_zero(dst, sizeof(*dst));
    dst->id = e->id;
    dst->owner_node_id = e->owner_node_id;
    dst->scope = e->scope;
    dst->type = e->type;
    vc_copy_cstr(dst->name, sizeof(dst->name), e->name);
    dst->value = vc_canonicalize_value(&e->current_value);
  }
  vc_sort_records_by_id(tmp.items, tmp.count);
  for (size_t i = 1U; i < tmp.count; ++i) {
    if (tmp.items[i - 1U].id == tmp.items[i].id)
      return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_snap = tmp;
  return MT_SUCCESS;
}

MtResult mt_var_persist_apply(MtVarStore *store,
                              const MtVarPersistSnapshot *snap,
                              MtVarPersistStatus *out_status) {
  vc_set_status(out_status, MT_VAR_PERSIST_OK);
  if (!vc_store_valid(store) || !snap) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (snap->count > (size_t)MT_VAR_PERSIST_MAX) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_CAPACITY);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  /* Pass 1: strict validation of every record with zero mutation to store. */
  bool matched_entry[MT_VAR_STORE_MAX];
  for (size_t i = 0U; i < (size_t)MT_VAR_STORE_MAX; ++i)
    matched_entry[i] = false;

  for (size_t i = 0U; i < snap->count; ++i) {
    const MtVarPersistRecord *rec = &snap->items[i];
    MtVarPersistStatus st = MT_VAR_PERSIST_OK;
    if (!vc_record_valid(rec, &st)) {
      vc_set_status(out_status, st);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    for (size_t prev = 0U; prev < i; ++prev) {
      if (snap->items[prev].id == rec->id) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_DUPLICATE_ID);
        return MT_ERROR_INVALID_ARGUMENT;
      }
    }
    size_t target_idx = (size_t)MT_VAR_STORE_MAX;
    for (size_t k = 0U; k < store->count; ++k) {
      if (store->entries[k].id == rec->id) {
        target_idx = k;
        break;
      }
    }
    if (target_idx >= store->count) {
      vc_set_status(out_status, MT_VAR_PERSIST_ERR_MISSING_ID);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const MtVarEntry *e = &store->entries[target_idx];
    if (!e->persistent) {
      vc_set_status(out_status, MT_VAR_PERSIST_ERR_NOT_PERSISTENT);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (e->type != rec->type) {
      vc_set_status(out_status, MT_VAR_PERSIST_ERR_TYPE_MISMATCH);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (e->scope != rec->scope || e->owner_node_id != rec->owner_node_id) {
      vc_set_status(out_status, MT_VAR_PERSIST_ERR_SCOPE_MISMATCH);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    matched_entry[target_idx] = true;
  }

  /* Pass 2: reset every non-persistent entry (and any persistent entry absent
   * from snap) back to initial_value, then apply all validated records. */
  for (size_t k = 0U; k < store->count; ++k) {
    if (!matched_entry[k]) {
      (void)mt_var_reset_one(store, store->entries[k].id, nullptr);
    }
  }
  for (size_t i = 0U; i < snap->count; ++i) {
    const MtVarPersistRecord *rec = &snap->items[i];
    if (mt_var_set(store, rec->id, rec->value) != MT_SUCCESS) {
      vc_set_status(out_status, MT_VAR_PERSIST_ERR_INVALID_VALUE);
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  return MT_SUCCESS;
}

uint64_t mt_var_persist_hash(const MtVarPersistSnapshot *snap) {
  uint64_t h = (uint64_t)VC_FNV_OFFSET;
  if (!snap)
    return h;
  static const unsigned char kTag[7] = {'M', 'T', 'V', 'P', 'S', 'T', '1'};
  h = vc_fnv_bytes(h, kTag, sizeof(kTag));
  const size_t limit = snap->count <= (size_t)MT_VAR_PERSIST_MAX
                           ? snap->count
                           : (size_t)MT_VAR_PERSIST_MAX;
  MtVarPersistRecord ordered[MT_VAR_PERSIST_MAX];
  for (size_t i = 0U; i < limit; ++i)
    ordered[i] = snap->items[i];
  vc_sort_records_by_id(ordered, limit);
  h = vc_fnv_u64(h, (uint64_t)limit);
  for (size_t i = 0U; i < limit; ++i) {
    const MtVarPersistRecord *r = &ordered[i];
    const MtVarValue canon =
        vc_value_valid(&r->value) ? vc_canonicalize_value(&r->value) : r->value;
    h = vc_fnv_u64(h, r->id);
    h = vc_fnv_u32(h, (uint32_t)r->scope);
    h = vc_fnv_u64(h, r->owner_node_id);
    h = vc_fnv_u32(h, (uint32_t)r->type);
    h = vc_fnv_value(h, &canon);
  }
  return h;
}

uint64_t mt_var_store_persistent_hash(const MtVarStore *store) {
  if (!store)
    return (uint64_t)VC_FNV_OFFSET;
  MtVarPersistSnapshot snap;
  mt_var_persist_init(&snap);
  if (mt_var_persist_capture(store, &snap) != MT_SUCCESS)
    return (uint64_t)VC_FNV_OFFSET;
  return mt_var_persist_hash(&snap);
}

MtResult mt_var_persist_format_record(const MtVarPersistRecord *rec, char *buf,
                                      size_t cap, size_t *out_len) {
  if (!rec || !buf || cap == 0U || !vc_record_valid(rec, nullptr))
    return MT_ERROR_INVALID_ARGUMENT;
  VarOutBuf out = {.data = buf, .cap = cap, .len = 0U};
  buf[0] = '\0';
  const MtVarValue canon = vc_canonicalize_value(&rec->value);
  if (!vc_buf_put_u64(&out, rec->id) || !vc_buf_putc(&out, '|') ||
      !vc_buf_put_u64(&out, (uint64_t)rec->scope) || !vc_buf_putc(&out, '|') ||
      !vc_buf_put_u64(&out, rec->owner_node_id) || !vc_buf_putc(&out, '|') ||
      !vc_buf_put_u64(&out, (uint64_t)rec->type) || !vc_buf_putc(&out, '|') ||
      !vc_buf_puts(&out, rec->name) || !vc_buf_putc(&out, '|') ||
      !vc_buf_put_value(&out, &canon)) {
    buf[0] = '\0';
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (out_len)
    *out_len = out.len;
  return MT_SUCCESS;
}

MtResult mt_var_persist_parse_record(const char *text, size_t len,
                                     MtVarPersistRecord *out_rec,
                                     MtVarPersistStatus *out_status) {
  vc_set_status(out_status, MT_VAR_PERSIST_OK);
  if (!text || len == 0U || !out_rec || vc_has_embedded_nul(text, len)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  VarSlice rest = {.data = text, .len = len};
  VarSlice f_id = {0};
  VarSlice f_scope = {0};
  VarSlice f_owner = {0};
  VarSlice f_type = {0};
  VarSlice f_name = {0};
  if (!vc_split_next_pipe(&rest, &f_id) ||
      !vc_split_next_pipe(&rest, &f_scope) ||
      !vc_split_next_pipe(&rest, &f_owner) ||
      !vc_split_next_pipe(&rest, &f_type) ||
      !vc_split_next_pipe(&rest, &f_name)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const VarSlice f_val = rest;
  uint64_t id = 0ULL;
  uint64_t scope_u = 0ULL;
  uint64_t owner = 0ULL;
  uint64_t type_u = 0ULL;
  if (!vc_parse_u64(f_id, &id) || id == 0ULL ||
      !vc_parse_u64(f_scope, &scope_u) || !vc_parse_u64(f_owner, &owner) ||
      !vc_parse_u64(f_type, &type_u)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (scope_u > (uint64_t)MT_VAR_SCOPE_NODE ||
      !mt_var_scope_key_valid((MtVarScopeKey){.scope = (MtVarScope)scope_u,
                                              .owner_node_id = owner})) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SCOPE_MISMATCH);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (type_u > (uint64_t)MT_VAR_STRING) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_TYPE_MISMATCH);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (f_name.len == 0U || f_name.len >= (size_t)MT_VAR_NAME_MAX) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVarPersistRecord parsed;
  vc_zero(&parsed, sizeof(parsed));
  parsed.id = id;
  parsed.scope = (MtVarScope)scope_u;
  parsed.owner_node_id = owner;
  parsed.type = (MtVarType)type_u;
  for (size_t i = 0U; i < f_name.len; ++i)
    parsed.name[i] = f_name.data[i];
  parsed.name[f_name.len] = '\0';
  if (!mt_var_name_valid(parsed.name)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!vc_parse_value(parsed.type, f_val, &parsed.value)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_INVALID_VALUE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_rec = parsed;
  return MT_SUCCESS;
}

MtResult mt_var_persist_format_text(const MtVarPersistSnapshot *snap, char *buf,
                                    size_t cap, size_t *out_len) {
  if (!snap || !buf || cap == 0U || snap->count > (size_t)MT_VAR_PERSIST_MAX)
    return MT_ERROR_INVALID_ARGUMENT;

  MtVarPersistRecord ordered[MT_VAR_PERSIST_MAX];
  for (size_t i = 0U; i < snap->count; ++i) {
    if (!vc_record_valid(&snap->items[i], nullptr))
      return MT_ERROR_INVALID_ARGUMENT;
    ordered[i] = snap->items[i];
  }
  vc_sort_records_by_id(ordered, snap->count);
  for (size_t i = 1U; i < snap->count; ++i) {
    if (ordered[i - 1U].id == ordered[i].id)
      return MT_ERROR_INVALID_ARGUMENT;
  }

  /* Reserve fixed-width header:
   * "mathot-vars-save-v1\nchecksum=0000000000000000\n" */
  static const char kHeaderStub[] =
      "mathot-vars-save-v1\nchecksum=0000000000000000\n";
  const size_t header_len = sizeof(kHeaderStub) - 1U;
  if (cap <= header_len) {
    buf[0] = '\0';
    return MT_ERROR_INVALID_ARGUMENT;
  }
  VarOutBuf out = {.data = buf, .cap = cap, .len = 0U};
  buf[0] = '\0';
  if (!vc_buf_puts(&out, kHeaderStub) || !vc_buf_puts(&out, "count=") ||
      !vc_buf_put_u64(&out, (uint64_t)snap->count) ||
      !vc_buf_putc(&out, '\n')) {
    buf[0] = '\0';
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0U; i < snap->count; ++i) {
    char rec_buf[512];
    size_t rec_len = 0U;
    if (mt_var_persist_format_record(&ordered[i], rec_buf, sizeof(rec_buf),
                                     &rec_len) != MT_SUCCESS ||
        !vc_buf_puts(&out, "pvar=") || !vc_buf_puts(&out, rec_buf) ||
        !vc_buf_putc(&out, '\n')) {
      buf[0] = '\0';
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  const uint64_t sum = vc_fnv_bytes((uint64_t)VC_FNV_OFFSET,
                                    (const unsigned char *)(buf + header_len),
                                    out.len - header_len);
  VarOutBuf chk = {.data = buf + 29U, .cap = 17U, .len = 0U};
  (void)vc_buf_put_hex64(&chk, sum);
  buf[45U] = '\n';
  if (out_len)
    *out_len = out.len;
  return MT_SUCCESS;
}

MtResult mt_var_persist_parse_text(const char *text, size_t len,
                                   MtVarPersistSnapshot *out_snap,
                                   MtVarPersistStatus *out_status) {
  vc_set_status(out_status, MT_VAR_PERSIST_OK);
  if (!text || len == 0U || !out_snap || vc_has_embedded_nul(text, len)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  VarSlice src = {.data = text, .len = len};
  VarSlice line = {0};
  if (!vc_next_line(&src, &line)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  size_t plen = 0U;
  if (!vc_slice_starts_with(line, "mathot-vars-save-v", &plen)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint64_t ver = 0ULL;
  if (line.len <= plen || line.data[plen] < '1' || line.data[plen] > '9' ||
      !vc_parse_u64(
          (VarSlice){.data = line.data + plen, .len = line.len - plen}, &ver) ||
      ver == 0ULL) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (ver != 1ULL) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_VERSION);
    return MT_ERROR_UNSUPPORTED;
  }
  if (!vc_next_line(&src, &line) ||
      !vc_slice_starts_with(line, "checksum=", &plen)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_CHECKSUM);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint64_t expected_sum = 0ULL;
  if (!vc_parse_hex64(
          (VarSlice){.data = line.data + plen, .len = line.len - plen},
          &expected_sum)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_CHECKSUM);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const uint64_t actual_sum = vc_fnv_bytes(
      (uint64_t)VC_FNV_OFFSET, (const unsigned char *)src.data, src.len);
  if (actual_sum != expected_sum) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_CHECKSUM);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtVarPersistSnapshot parsed;
  mt_var_persist_init(&parsed);
  bool saw_count = false;
  uint64_t declared_count = 0ULL;
  while (vc_next_line(&src, &line)) {
    if (line.len == 0U)
      continue;
    if (vc_slice_starts_with(line, "count=", &plen)) {
      if (saw_count) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      if (!vc_parse_u64(
              (VarSlice){.data = line.data + plen, .len = line.len - plen},
              &declared_count)) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      if (declared_count > (uint64_t)MT_VAR_PERSIST_MAX) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_CAPACITY);
        return MT_ERROR_OUT_OF_MEMORY;
      }
      saw_count = true;
    } else if (vc_slice_starts_with(line, "pvar=", &plen)) {
      if (parsed.count >= (size_t)MT_VAR_PERSIST_MAX) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_CAPACITY);
        return MT_ERROR_OUT_OF_MEMORY;
      }
      MtVarPersistRecord rec;
      MtVarPersistStatus st = MT_VAR_PERSIST_OK;
      if (mt_var_persist_parse_record(line.data + plen, line.len - plen, &rec,
                                      &st) != MT_SUCCESS) {
        vc_set_status(out_status, st);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      for (size_t i = 0U; i < parsed.count; ++i) {
        if (parsed.items[i].id == rec.id) {
          vc_set_status(out_status, MT_VAR_PERSIST_ERR_DUPLICATE_ID);
          return MT_ERROR_INVALID_ARGUMENT;
        }
      }
      parsed.items[parsed.count++] = rec;
    } else {
      vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  if (!saw_count || parsed.count != (size_t)declared_count) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  vc_sort_records_by_id(parsed.items, parsed.count);
  *out_snap = parsed;
  return MT_SUCCESS;
}

MtResult mt_var_store_format_text(const MtVarStore *store, char *buf,
                                  size_t cap, size_t *out_len) {
  if (!vc_store_valid(store) || !buf || cap == 0U)
    return MT_ERROR_INVALID_ARGUMENT;
  static const char kHeaderStub[] =
      "mathot-vars-v1\nchecksum=0000000000000000\n";
  const size_t header_len = sizeof(kHeaderStub) - 1U;
  if (cap <= header_len) {
    buf[0] = '\0';
    return MT_ERROR_INVALID_ARGUMENT;
  }
  VarOutBuf out = {.data = buf, .cap = cap, .len = 0U};
  buf[0] = '\0';
  if (!vc_buf_puts(&out, kHeaderStub) || !vc_buf_puts(&out, "next_id=") ||
      !vc_buf_put_u64(&out, store->next_id) || !vc_buf_putc(&out, '\n') ||
      !vc_buf_puts(&out, "count=") ||
      !vc_buf_put_u64(&out, (uint64_t)store->count) ||
      !vc_buf_putc(&out, '\n')) {
    buf[0] = '\0';
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0U; i < store->count; ++i) {
    const MtVarEntry *e = &store->entries[i];
    if (e->id == 0U || e->id >= store->next_id ||
        !mt_var_scope_key_valid((MtVarScopeKey){
            .scope = e->scope, .owner_node_id = e->owner_node_id}) ||
        !vc_type_valid(e->type) || e->initial_value.type != e->type ||
        !vc_value_valid(&e->initial_value) || !mt_var_name_valid(e->name)) {
      buf[0] = '\0';
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const MtVarValue canon_init = vc_canonicalize_value(&e->initial_value);
    if (!vc_buf_puts(&out, "var=") || !vc_buf_put_u64(&out, e->id) ||
        !vc_buf_putc(&out, '|') || !vc_buf_put_u64(&out, (uint64_t)e->scope) ||
        !vc_buf_putc(&out, '|') || !vc_buf_put_u64(&out, e->owner_node_id) ||
        !vc_buf_putc(&out, '|') || !vc_buf_put_u64(&out, (uint64_t)e->type) ||
        !vc_buf_putc(&out, '|') ||
        !vc_buf_putc(&out, e->persistent ? '1' : '0') ||
        !vc_buf_putc(&out, '|') || !vc_buf_puts(&out, e->name) ||
        !vc_buf_putc(&out, '|') || !vc_buf_put_value(&out, &canon_init) ||
        !vc_buf_putc(&out, '\n')) {
      buf[0] = '\0';
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  const uint64_t sum = vc_fnv_bytes((uint64_t)VC_FNV_OFFSET,
                                    (const unsigned char *)(buf + header_len),
                                    out.len - header_len);
  VarOutBuf chk = {.data = buf + 24U, .cap = 17U, .len = 0U};
  (void)vc_buf_put_hex64(&chk, sum);
  buf[40U] = '\n';
  if (out_len)
    *out_len = out.len;
  return MT_SUCCESS;
}

MtResult mt_var_store_parse_text(const char *text, size_t len,
                                 MtVarStore *out_store,
                                 MtVarPersistStatus *out_status) {
  vc_set_status(out_status, MT_VAR_PERSIST_OK);
  if (!text || len == 0U || !out_store || vc_has_embedded_nul(text, len)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  VarSlice src = {.data = text, .len = len};
  VarSlice line = {0};
  if (!vc_next_line(&src, &line)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  size_t plen = 0U;
  if (!vc_slice_starts_with(line, "mathot-vars-v", &plen)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint64_t ver = 0ULL;
  if (line.len <= plen || line.data[plen] < '1' || line.data[plen] > '9' ||
      !vc_parse_u64(
          (VarSlice){.data = line.data + plen, .len = line.len - plen}, &ver) ||
      ver == 0ULL) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (ver != 1ULL) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_VERSION);
    return MT_ERROR_UNSUPPORTED;
  }
  if (!vc_next_line(&src, &line) ||
      !vc_slice_starts_with(line, "checksum=", &plen)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_CHECKSUM);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint64_t expected_sum = 0ULL;
  if (!vc_parse_hex64(
          (VarSlice){.data = line.data + plen, .len = line.len - plen},
          &expected_sum)) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_CHECKSUM);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const uint64_t actual_sum = vc_fnv_bytes(
      (uint64_t)VC_FNV_OFFSET, (const unsigned char *)src.data, src.len);
  if (actual_sum != expected_sum) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_CHECKSUM);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtVarStore parsed;
  mt_var_store_init(&parsed);
  bool saw_next_id = false;
  bool saw_count = false;
  uint64_t declared_next_id = 1ULL;
  uint64_t declared_count = 0ULL;
  uint64_t max_seen_id = 0ULL;

  while (vc_next_line(&src, &line)) {
    if (line.len == 0U)
      continue;
    if (vc_slice_starts_with(line, "next_id=", &plen)) {
      if (saw_next_id ||
          !vc_parse_u64(
              (VarSlice){.data = line.data + plen, .len = line.len - plen},
              &declared_next_id) ||
          declared_next_id == 0ULL) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      saw_next_id = true;
    } else if (vc_slice_starts_with(line, "count=", &plen)) {
      if (saw_count || !vc_parse_u64((VarSlice){.data = line.data + plen,
                                                .len = line.len - plen},
                                     &declared_count)) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      if (declared_count > (uint64_t)MT_VAR_STORE_MAX) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_CAPACITY);
        return MT_ERROR_OUT_OF_MEMORY;
      }
      saw_count = true;
    } else if (vc_slice_starts_with(line, "var=", &plen)) {
      if (parsed.count >= (size_t)MT_VAR_STORE_MAX) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_CAPACITY);
        return MT_ERROR_OUT_OF_MEMORY;
      }
      VarSlice rest = {.data = line.data + plen, .len = line.len - plen};
      VarSlice f_id = {0};
      VarSlice f_scope = {0};
      VarSlice f_owner = {0};
      VarSlice f_type = {0};
      VarSlice f_pers = {0};
      VarSlice f_name = {0};
      if (!vc_split_next_pipe(&rest, &f_id) ||
          !vc_split_next_pipe(&rest, &f_scope) ||
          !vc_split_next_pipe(&rest, &f_owner) ||
          !vc_split_next_pipe(&rest, &f_type) ||
          !vc_split_next_pipe(&rest, &f_pers) ||
          !vc_split_next_pipe(&rest, &f_name)) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      uint64_t id = 0ULL;
      uint64_t scope_u = 0ULL;
      uint64_t owner = 0ULL;
      uint64_t type_u = 0ULL;
      if (!vc_parse_u64(f_id, &id) || id == 0ULL ||
          !vc_parse_u64(f_scope, &scope_u) || !vc_parse_u64(f_owner, &owner) ||
          !vc_parse_u64(f_type, &type_u) ||
          !(vc_slice_eq_lit(f_pers, "0") || vc_slice_eq_lit(f_pers, "1"))) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      if (scope_u > (uint64_t)MT_VAR_SCOPE_NODE ||
          !mt_var_scope_key_valid((MtVarScopeKey){.scope = (MtVarScope)scope_u,
                                                  .owner_node_id = owner})) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SCOPE_MISMATCH);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      if (type_u > (uint64_t)MT_VAR_STRING) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_TYPE_MISMATCH);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      if (f_name.len == 0U || f_name.len >= (size_t)MT_VAR_NAME_MAX) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      MtVarEntry *slot = &parsed.entries[parsed.count];
      vc_zero(slot, sizeof(*slot));
      slot->id = id;
      slot->scope = (MtVarScope)scope_u;
      slot->owner_node_id = owner;
      slot->type = (MtVarType)type_u;
      slot->persistent = f_pers.data[0] == '1';
      for (size_t i = 0U; i < f_name.len; ++i)
        slot->name[i] = f_name.data[i];
      slot->name[f_name.len] = '\0';
      if (!mt_var_name_valid(slot->name)) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      if (!vc_parse_value(slot->type, rest, &slot->initial_value)) {
        vc_set_status(out_status, MT_VAR_PERSIST_ERR_INVALID_VALUE);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      slot->current_value = slot->initial_value;
      slot->change_counter = 0U;
      for (size_t prev = 0U; prev < parsed.count; ++prev) {
        const MtVarEntry *pe = &parsed.entries[prev];
        if (pe->id == slot->id) {
          vc_set_status(out_status, MT_VAR_PERSIST_ERR_DUPLICATE_ID);
          return MT_ERROR_INVALID_ARGUMENT;
        }
        if (pe->scope == slot->scope &&
            pe->owner_node_id == slot->owner_node_id &&
            vc_cstr_eq((VarNamePair){.lhs = pe->name, .rhs = slot->name})) {
          vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
          return MT_ERROR_INVALID_ARGUMENT;
        }
      }
      if (slot->id > max_seen_id)
        max_seen_id = slot->id;
      ++parsed.count;
    } else {
      vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  if (!saw_next_id || !saw_count || parsed.count != (size_t)declared_count ||
      declared_next_id <= max_seen_id) {
    vc_set_status(out_status, MT_VAR_PERSIST_ERR_SYNTAX);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  parsed.next_id = declared_next_id;
  *out_store = parsed;
  return MT_SUCCESS;
}
