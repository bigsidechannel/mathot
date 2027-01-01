#include <limits.h>
#include <math.h>
#include <mathot/editor_rules.h>

/** @brief Growable text cursor over a caller-owned fixed buffer. */
typedef struct {
  char *data; /**< Destination buffer. */
  size_t cap; /**< Total capacity in bytes including the NUL terminator. */
  size_t len; /**< Bytes written so far. */
} RbBuf;

/** @brief Non-owning byte range view. */
typedef struct {
  const char *data; /**< First byte of the range. */
  size_t len;       /**< Number of bytes in the range. */
} RbSlice;

enum : size_t {
  RB_SYM_MAX = 64U,      /**< Maximum interned symbols per category. */
  RB_SYM_NAME_MAX = 32U, /**< Maximum symbol name bytes including NUL. */
  RB_BODY_MAX = 32768U,  /**< Maximum generated rule body bytes. */
  RB_ENUM_MAX = 16U,     /**< Maximum enum members Script 2.0 accepts. */
  RB_LINE_MAX = 768U,    /**< Maximum accepted rule text line bytes. */
  RB_HEX_LEN = 16U,      /**< Checksum hex digit count. */
  RB_HEADER_LEN = 42U    /**< Header bytes before the rule body. */
};

/** @brief One interned symbol name. */
typedef struct {
  char name[RB_SYM_NAME_MAX]; /**< NUL-terminated sanitized symbol name. */
} RbSym;

/** @brief Ordered symbol table with first-seen ordering preserved. */
typedef struct {
  RbSym items[RB_SYM_MAX]; /**< Interned symbols. */
  size_t count;            /**< Number of interned symbols. */
  const char *tag;         /**< Prefix applied to sanitized symbol names. */
} RbSymTab;

/** @brief Emission context bundling the output cursor and symbol tables. */
typedef struct {
  RbBuf *out;             /**< Output cursor. */
  const RbSymTab *vars;   /**< Rule variable symbols. */
  const RbSymTab *audios; /**< Audio payload symbols. */
  const RbSymTab *scenes; /**< Scene payload symbols. */
  const RbSymTab *fsms;   /**< FSM event symbols. */
} RbEmit;

static size_t rb_cstr_len(const char *s) {
  size_t n = 0U;
  if (!s)
    return 0U;
  while (s[n] != '\0')
    ++n;
  return n;
}

static bool rb_cstr_eq(const char *a, const char *b) {
  if (!a || !b)
    return false;
  size_t i = 0U;
  while (a[i] != '\0' && b[i] != '\0') {
    if (a[i] != b[i])
      return false;
    ++i;
  }
  return a[i] == b[i];
}

static void rb_cstr_copy(char *dst, size_t cap, const char *src) {
  if (!dst || cap == 0U)
    return;
  size_t i = 0U;
  if (src) {
    while (src[i] != '\0' && i + 1U < cap) {
      dst[i] = src[i];
      ++i;
    }
  }
  dst[i] = '\0';
}

static void rb_cstr_append(char *dst, size_t cap, const char *src) {
  if (!dst || cap == 0U || !src)
    return;
  const size_t n = rb_cstr_len(dst);
  if (n + 1U >= cap)
    return;
  rb_cstr_copy(dst + n, cap - n, src);
}

static bool rb_reserve(const RbBuf *b, size_t n) {
  if (!b || !b->data || b->cap == 0U || b->len >= b->cap)
    return false;
  return n <= (b->cap - 1U) - b->len;
}

static bool rb_ch(RbBuf *b, char c) {
  if (!rb_reserve(b, 1U))
    return false;
  b->data[b->len++] = c;
  return true;
}

static bool rb_str(RbBuf *b, RbSlice s) {
  if (s.len == 0U)
    return true;
  if (!s.data || !rb_reserve(b, s.len))
    return false;
  for (size_t i = 0U; i < s.len; ++i)
    b->data[b->len++] = s.data[i];
  return true;
}

static bool rb_cstr(RbBuf *b, const char *s) {
  if (!s)
    return false;
  return rb_str(b, (RbSlice){.data = s, .len = rb_cstr_len(s)});
}

static bool rb_u64(RbBuf *b, uint64_t v) {
  char tmp[24];
  size_t n = 0U;
  if (v == 0U)
    return rb_ch(b, '0');
  while (v > 0U && n < sizeof tmp) {
    tmp[n++] = (char)('0' + (int)(v % 10U));
    v /= 10U;
  }
  while (n > 0U) {
    if (!rb_ch(b, tmp[--n]))
      return false;
  }
  return true;
}

static bool rb_i64(RbBuf *b, int64_t v) {
  if (v < 0) {
    if (!rb_ch(b, '-'))
      return false;
    const uint64_t mag = (uint64_t)(-(v + 1)) + 1U;
    return rb_u64(b, mag);
  }
  return rb_u64(b, (uint64_t)v);
}

static bool rb_hex16(RbBuf *b, uint64_t v) {
  static const char kHex[16] = {'0', '1', '2', '3', '4', '5', '6', '7',
                                '8', '9', 'a', 'b', 'c', 'd', 'e', 'f'};
  for (int i = (int)RB_HEX_LEN - 1; i >= 0; --i) {
    const unsigned shift = (unsigned)i * 4U;
    if (!rb_ch(b, kHex[(v >> shift) & 0xFULL]))
      return false;
  }
  return true;
}

static bool rb_finish(RbBuf *b) {
  if (!b || !b->data || b->cap == 0U || b->len >= b->cap)
    return false;
  b->data[b->len] = '\0';
  return true;
}

static bool rb_fixed(RbBuf *b, float v, unsigned digits) {
  if (!isfinite(v) || digits == 0U || digits > 6U)
    return false;
  int64_t scale = 1;
  for (unsigned i = 0U; i < digits; ++i)
    scale *= 10;
  const double limit = 9.0e18 / (double)scale;
  double d = (double)v;
  if (d > limit)
    d = limit;
  if (d < -limit)
    d = -limit;
  double sd = d * (double)scale;
  sd = sd >= 0.0 ? sd + 0.5 : sd - 0.5;
  const int64_t scaled = (int64_t)sd;
  const bool neg = scaled < 0;
  const uint64_t mag =
      neg ? ((uint64_t)(-(scaled + 1)) + 1U) : (uint64_t)scaled;
  const uint64_t div = (uint64_t)scale;
  if (neg && !rb_ch(b, '-'))
    return false;
  if (!rb_u64(b, mag / div) || !rb_ch(b, '.'))
    return false;
  uint64_t frac = mag % div;
  uint64_t fdiv = div / 10U;
  while (fdiv > 0U) {
    if (!rb_ch(b, (char)('0' + (int)(frac / fdiv))))
      return false;
    frac %= fdiv;
    fdiv /= 10U;
  }
  return true;
}

static bool rb_fixed_trim(RbBuf *b, float v) {
  char tmp[48];
  RbBuf t = {.data = tmp, .cap = sizeof tmp, .len = 0U};
  if (!b || !rb_fixed(&t, v, 6U) || !rb_finish(&t))
    return false;
  size_t n = t.len;
  while (n > 2U && tmp[n - 1U] == '0' && tmp[n - 2U] != '.')
    --n;
  return rb_str(b, (RbSlice){.data = tmp, .len = n});
}

static bool rb_float_to_micro(float v, int64_t *out) {
  if (!isfinite(v) || !out)
    return false;
  const double limit = 9.0e18 / (double)MT_VM2_FIXED_SCALE;
  double d = (double)v;
  if (d > limit)
    d = limit;
  if (d < -limit)
    d = -limit;
  double sd = d * (double)MT_VM2_FIXED_SCALE;
  sd = sd >= 0.0 ? sd + 0.5 : sd - 0.5;
  *out = (int64_t)sd;
  return true;
}

static bool rb_fixed_micro(RbBuf *b, int64_t micro) {
  const bool neg = micro < 0;
  const uint64_t mag = neg ? ((uint64_t)(-(micro + 1)) + 1U) : (uint64_t)micro;
  const uint64_t div = (uint64_t)MT_VM2_FIXED_SCALE;
  if (neg && !rb_ch(b, '-'))
    return false;
  if (!rb_u64(b, mag / div) || !rb_ch(b, '.'))
    return false;
  uint64_t frac = mag % div;
  uint64_t fdiv = div / 10U;
  size_t written = 0U;
  while (fdiv > 0U) {
    if (!rb_ch(b, (char)('0' + (int)(frac / fdiv))))
      return false;
    frac %= fdiv;
    fdiv /= 10U;
    ++written;
  }
  while (written > 1U) {
    if (b->len == 0U || b->data[b->len - 1U] != '0')
      break;
    --b->len;
    --written;
  }
  return true;
}

uint64_t mt_rules_checksum(const char *data, size_t len) {
  uint64_t h = 14695981039346656037ULL;
  if (!data)
    return h;
  for (size_t i = 0U; i < len; ++i) {
    h ^= (uint64_t)(unsigned char)data[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static uint32_t rb_fnv1a_32(const char *data, size_t len) {
  uint32_t h = 2166136261U;
  if (!data)
    return h;
  for (size_t i = 0U; i < len; ++i) {
    h ^= (uint32_t)(unsigned char)data[i];
    h *= 16777619U;
  }
  return h;
}

static bool rb_has_suffix(RbSlice s, const char *suffix) {
  const size_t n = rb_cstr_len(suffix);
  if (!suffix || n == 0U || s.len < n)
    return false;
  for (size_t i = 0U; i < n; ++i) {
    if (s.data[s.len - n + i] != suffix[i])
      return false;
  }
  return true;
}

static bool rb_safe_rel_path(const char *path, size_t max_bytes) {
  if (!path || path[0] == '\0' || max_bytes == 0U)
    return false;
  size_t len = 0U;
  while (path[len] != '\0') {
    if (len + 1U >= max_bytes)
      return false;
    ++len;
  }
  if (len == 0U || path[0] == '/' || path[0] == '\\')
    return false;
  for (size_t i = 0U; i < len; ++i) {
    const unsigned char c = (unsigned char)path[i];
    if (c < 32U || c == 127U || c == '|' || c == '\\' || c == ':')
      return false;
  }
  size_t seg_start = 0U;
  for (size_t i = 0U; i <= len; ++i) {
    if (i == len || path[i] == '/') {
      const size_t seg_len = i - seg_start;
      if (seg_len == 0U)
        return false;
      if (seg_len == 2U && path[seg_start] == '.' &&
          path[seg_start + 1U] == '.')
        return false;
      seg_start = i + 1U;
    }
  }
  return true;
}

bool mt_rules_validate_script_path(const char *path) {
  if (!rb_safe_rel_path(path, (size_t)MT_RULES_SCRIPT_PATH_MAX))
    return false;
  const size_t len = rb_cstr_len(path);
  size_t last_start = 0U;
  for (size_t i = 0U; i < len; ++i) {
    if (path[i] == '/')
      last_start = i + 1U;
  }
  const RbSlice last = {.data = path + last_start, .len = len - last_start};
  size_t ext = 0U;
  if (rb_has_suffix(last, ".mt2"))
    ext = 4U;
  else if (rb_has_suffix(last, ".mtscript"))
    ext = 9U;
  else
    return false;
  return last.len > ext;
}

static bool rb_ident_ok(RbSlice s) {
  if (s.len == 0U || s.len > 31U || !s.data)
    return false;
  const char c0 = s.data[0];
  if (!((c0 >= 'A' && c0 <= 'Z') || (c0 >= 'a' && c0 <= 'z') || c0 == '_'))
    return false;
  for (size_t i = 1U; i < s.len; ++i) {
    const char c = s.data[i];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
          (c >= '0' && c <= '9') || c == '_'))
      return false;
  }
  return true;
}

static bool rb_slice_eq(RbSlice s, const char *lit) {
  const size_t n = rb_cstr_len(lit);
  if (!lit || n != s.len || !s.data)
    return false;
  for (size_t i = 0U; i < n; ++i) {
    if (s.data[i] != lit[i])
      return false;
  }
  return true;
}

static bool rb_slice_starts_with(RbSlice s, const char *prefix) {
  const size_t n = rb_cstr_len(prefix);
  if (!prefix || s.len < n || !s.data)
    return false;
  for (size_t i = 0U; i < n; ++i) {
    if (s.data[i] != prefix[i])
      return false;
  }
  return true;
}

static bool rb_parse_i64(RbSlice s, int64_t *out) {
  if (!s.data || s.len == 0U || !out)
    return false;
  size_t i = 0U;
  bool neg = false;
  if (s.data[0] == '-' || s.data[0] == '+') {
    neg = s.data[0] == '-';
    i = 1U;
  }
  if (i >= s.len)
    return false;
  const uint64_t limit = neg ? (uint64_t)INT64_MAX + 1U : (uint64_t)INT64_MAX;
  uint64_t mag = 0U;
  for (; i < s.len; ++i) {
    const char c = s.data[i];
    if (c < '0' || c > '9')
      return false;
    const uint64_t d = (uint64_t)(c - '0');
    if (mag > (limit - d) / 10U)
      return false;
    mag = mag * 10U + d;
  }
  if (neg)
    *out = (mag == (uint64_t)INT64_MAX + 1U) ? INT64_MIN : -(int64_t)mag;
  else
    *out = (int64_t)mag;
  return true;
}

static bool rb_parse_fixed(RbSlice s, int64_t *out) {
  if (!s.data || s.len == 0U || !out)
    return false;
  size_t i = 0U;
  bool neg = false;
  if (s.data[0] == '-' || s.data[0] == '+') {
    neg = s.data[0] == '-';
    i = 1U;
  }
  const size_t int_start = i;
  while (i < s.len && s.data[i] >= '0' && s.data[i] <= '9')
    ++i;
  const size_t int_len = i - int_start;
  if (int_len == 0U || i >= s.len || s.data[i] != '.')
    return false;
  ++i;
  const size_t frac_start = i;
  while (i < s.len && s.data[i] >= '0' && s.data[i] <= '9')
    ++i;
  const size_t frac_len = i - frac_start;
  if (frac_len == 0U || frac_len > 6U || i != s.len)
    return false;
  const uint64_t limit = neg ? (uint64_t)INT64_MAX + 1U : (uint64_t)INT64_MAX;
  const uint64_t scale = (uint64_t)MT_VM2_FIXED_SCALE;
  uint64_t mag = 0U;
  for (size_t k = 0U; k < int_len; ++k) {
    const uint64_t d = (uint64_t)(s.data[int_start + k] - '0');
    if (mag > (limit - d) / 10U)
      return false;
    mag = mag * 10U + d;
  }
  if (mag > limit / scale)
    return false;
  mag *= scale;
  uint64_t frac = 0U;
  for (size_t k = 0U; k < frac_len; ++k)
    frac = frac * 10U + (uint64_t)(s.data[frac_start + k] - '0');
  for (size_t k = frac_len; k < 6U; ++k)
    frac *= 10U;
  if (mag > limit - frac)
    return false;
  mag += frac;
  if (neg)
    *out = (mag == (uint64_t)INT64_MAX + 1U) ? INT64_MIN : -(int64_t)mag;
  else
    *out = (int64_t)mag;
  return true;
}

static bool rb_parse_u64(RbSlice s, uint64_t *out) {
  if (!s.data || s.len == 0U || !out)
    return false;
  uint64_t v = 0U;
  for (size_t i = 0U; i < s.len; ++i) {
    const char c = s.data[i];
    if (c < '0' || c > '9')
      return false;
    const uint64_t d = (uint64_t)(c - '0');
    if (v > (UINT64_MAX - d) / 10U)
      return false;
    v = v * 10U + d;
  }
  *out = v;
  return true;
}

static bool rb_parse_u32(RbSlice s, uint32_t *out) {
  uint64_t v = 0U;
  if (!out || !rb_parse_u64(s, &v) || v > (uint64_t)UINT32_MAX)
    return false;
  *out = (uint32_t)v;
  return true;
}

static bool rb_parse_float(RbSlice s, float *out) {
  if (!s.data || s.len == 0U || !out)
    return false;
  size_t i = 0U;
  bool neg = false;
  if (s.data[0] == '-' || s.data[0] == '+') {
    neg = s.data[0] == '-';
    i = 1U;
  }
  const size_t int_start = i;
  while (i < s.len && s.data[i] >= '0' && s.data[i] <= '9')
    ++i;
  if (i == int_start)
    return false;
  double v = 0.0;
  for (size_t k = int_start; k < i; ++k)
    v = v * 10.0 + (double)(s.data[k] - '0');
  if (i < s.len && s.data[i] == '.') {
    ++i;
    const size_t frac_start = i;
    while (i < s.len && s.data[i] >= '0' && s.data[i] <= '9')
      ++i;
    if (i == frac_start)
      return false;
    double w = 0.1;
    for (size_t k = frac_start; k < i; ++k) {
      v += w * (double)(s.data[k] - '0');
      w *= 0.1;
    }
  }
  if (i != s.len)
    return false;
  const float f = (float)(neg ? -v : v);
  if (!isfinite(f))
    return false;
  *out = (f == 0.0f) ? 0.0f : f;
  return true;
}

static const char *rb_cmp_op_str(MtRuleCompareOp op) {
  switch (op) {
  case MT_RULE_CMP_EQ:
    return "==";
  case MT_RULE_CMP_NE:
    return "!=";
  case MT_RULE_CMP_LT:
    return "<";
  case MT_RULE_CMP_LE:
    return "<=";
  case MT_RULE_CMP_GT:
    return ">";
  case MT_RULE_CMP_GE:
    return ">=";
  }
  return nullptr;
}

static const char *rb_var_type_tag(MtVarType type) {
  switch (type) {
  case MT_VAR_BOOL:
    return "bool";
  case MT_VAR_INT64:
    return "int";
  case MT_VAR_FLOAT:
    return "float";
  case MT_VAR_STRING:
    return "str";
  }
  return nullptr;
}

bool mt_rules_condition_valid(const MtRuleCondition *cond) {
  if (!cond)
    return false;
  if (cond->kind == MT_RULE_COND_NONE)
    return true;
  if (cond->kind != MT_RULE_COND_VAR)
    return false;
  size_t nlen = 0U;
  while (nlen < (size_t)MT_VAR_NAME_MAX && cond->var_name[nlen] != '\0')
    ++nlen;
  if (nlen == 0U || nlen >= (size_t)MT_VAR_NAME_MAX)
    return false;
  if (!mt_var_name_valid(cond->var_name))
    return false;
  if (!rb_cmp_op_str(cond->op) || !rb_var_type_tag(cond->value_type))
    return false;
  if (cond->value_type == MT_VAR_BOOL) {
    if (cond->op != MT_RULE_CMP_EQ && cond->op != MT_RULE_CMP_NE)
      return false;
    return cond->int_value == 0 || cond->int_value == 1;
  }
  if (cond->value_type == MT_VAR_INT64)
    return true;
  if (cond->value_type == MT_VAR_FLOAT)
    return isfinite(cond->float_value);
  if (cond->value_type == MT_VAR_STRING) {
    if (cond->op != MT_RULE_CMP_EQ && cond->op != MT_RULE_CMP_NE)
      return false;
    size_t slen = 0U;
    while (slen < (size_t)MT_RULES_COND_STR_MAX &&
           cond->string_value[slen] != '\0') {
      const unsigned char c = (unsigned char)cond->string_value[slen];
      if (c < 32U || c == 127U || c == '|')
        return false;
      ++slen;
    }
    return slen < (size_t)MT_RULES_COND_STR_MAX;
  }
  return false;
}

static bool rb_parse_condition_slice(RbSlice s, MtRuleCondition *out) {
  if (!s.data || s.len == 0U || s.len >= (size_t)MT_RULES_COND_TEXT_MAX || !out)
    return false;
  if (rb_slice_eq(s, "always")) {
    *out = (MtRuleCondition){0};
    return true;
  }
  if (!rb_slice_starts_with(s, "var:"))
    return false;
  size_t sep = s.len;
  for (size_t i = 4U; i < s.len; ++i) {
    if (s.data[i] == ':') {
      sep = i;
      break;
    }
  }
  if (sep <= 4U || sep + 1U >= s.len)
    return false;

  MtRuleCondition tmp = {0};
  tmp.kind = MT_RULE_COND_VAR;
  size_t hash = sep;
  for (size_t i = 4U; i < sep; ++i) {
    if (s.data[i] == '#') {
      hash = i;
      break;
    }
  }
  const size_t name_len = hash - 4U;
  if (name_len == 0U || name_len >= (size_t)MT_VAR_NAME_MAX)
    return false;
  for (size_t i = 0U; i < name_len; ++i)
    tmp.var_name[i] = s.data[4U + i];
  tmp.var_name[name_len] = '\0';
  if (!mt_var_name_valid(tmp.var_name))
    return false;
  if (hash < sep) {
    const RbSlice id_slice = {.data = s.data + hash + 1U,
                              .len = sep - (hash + 1U)};
    if (!rb_parse_u64(id_slice, &tmp.var_id) || tmp.var_id == 0U)
      return false;
  }

  RbSlice rhs = {.data = s.data + sep + 1U, .len = s.len - (sep + 1U)};
  size_t tlen = 0U;
  if (rb_slice_starts_with(rhs, "bool")) {
    tmp.value_type = MT_VAR_BOOL;
    tlen = 4U;
  } else if (rb_slice_starts_with(rhs, "int")) {
    tmp.value_type = MT_VAR_INT64;
    tlen = 3U;
  } else if (rb_slice_starts_with(rhs, "float")) {
    tmp.value_type = MT_VAR_FLOAT;
    tlen = 5U;
  } else if (rb_slice_starts_with(rhs, "str")) {
    tmp.value_type = MT_VAR_STRING;
    tlen = 3U;
  } else {
    return false;
  }
  rhs.data += tlen;
  rhs.len -= tlen;
  size_t olen = 0U;
  if (rb_slice_starts_with(rhs, "==")) {
    tmp.op = MT_RULE_CMP_EQ;
    olen = 2U;
  } else if (rb_slice_starts_with(rhs, "!=")) {
    tmp.op = MT_RULE_CMP_NE;
    olen = 2U;
  } else if (rb_slice_starts_with(rhs, "<=")) {
    tmp.op = MT_RULE_CMP_LE;
    olen = 2U;
  } else if (rb_slice_starts_with(rhs, ">=")) {
    tmp.op = MT_RULE_CMP_GE;
    olen = 2U;
  } else if (rb_slice_starts_with(rhs, "<")) {
    tmp.op = MT_RULE_CMP_LT;
    olen = 1U;
  } else if (rb_slice_starts_with(rhs, ">")) {
    tmp.op = MT_RULE_CMP_GT;
    olen = 1U;
  } else {
    return false;
  }
  const RbSlice lit = {.data = rhs.data + olen, .len = rhs.len - olen};
  if (tmp.value_type == MT_VAR_BOOL) {
    if (tmp.op != MT_RULE_CMP_EQ && tmp.op != MT_RULE_CMP_NE)
      return false;
    if (rb_slice_eq(lit, "true"))
      tmp.int_value = 1;
    else if (rb_slice_eq(lit, "false"))
      tmp.int_value = 0;
    else
      return false;
  } else if (tmp.value_type == MT_VAR_INT64) {
    if (!rb_parse_i64(lit, &tmp.int_value))
      return false;
  } else if (tmp.value_type == MT_VAR_FLOAT) {
    if (!rb_parse_float(lit, &tmp.float_value))
      return false;
  } else {
    if (tmp.op != MT_RULE_CMP_EQ && tmp.op != MT_RULE_CMP_NE)
      return false;
    if (lit.len >= (size_t)MT_RULES_COND_STR_MAX)
      return false;
    for (size_t i = 0U; i < lit.len; ++i) {
      const unsigned char c = (unsigned char)lit.data[i];
      if (c < 32U || c == 127U || c == '|')
        return false;
      tmp.string_value[i] = lit.data[i];
    }
    tmp.string_value[lit.len] = '\0';
  }
  if (!mt_rules_condition_valid(&tmp))
    return false;
  *out = tmp;
  return true;
}

MtResult mt_rules_parse_condition(const char *text, MtRuleCondition *out) {
  if (!text || !out)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t len = rb_cstr_len(text);
  if (!rb_parse_condition_slice((RbSlice){.data = text, .len = len}, out))
    return MT_ERROR_INVALID_ARGUMENT;
  return MT_SUCCESS;
}

MtResult mt_rules_format_condition(const MtRuleCondition *cond,
                                   MtRuleTextOut out) {
  if (out.buf && out.cap > 0U)
    out.buf[0] = '\0';
  if (out.out_len)
    *out.out_len = 0U;
  if (!cond || !out.buf || out.cap == 0U || !mt_rules_condition_valid(cond))
    return MT_ERROR_INVALID_ARGUMENT;
  RbBuf b = {.data = out.buf, .cap = out.cap, .len = 0U};
  bool ok = false;
  if (cond->kind == MT_RULE_COND_NONE) {
    ok = rb_cstr(&b, "always") && rb_finish(&b);
  } else {
    const char *tag = rb_var_type_tag(cond->value_type);
    const char *op = rb_cmp_op_str(cond->op);
    ok = rb_cstr(&b, "var:") && rb_cstr(&b, cond->var_name);
    if (ok && cond->var_id != 0U)
      ok = rb_ch(&b, '#') && rb_u64(&b, cond->var_id);
    ok = ok && rb_ch(&b, ':') && rb_cstr(&b, tag) && rb_cstr(&b, op);
    if (ok) {
      if (cond->value_type == MT_VAR_BOOL)
        ok = rb_cstr(&b, cond->int_value != 0 ? "true" : "false");
      else if (cond->value_type == MT_VAR_INT64)
        ok = rb_i64(&b, cond->int_value);
      else if (cond->value_type == MT_VAR_FLOAT)
        ok = rb_fixed_trim(&b, cond->float_value == 0.0f ? 0.0f
                                                         : cond->float_value);
      else
        ok = rb_cstr(&b, cond->string_value);
    }
    ok = ok && rb_finish(&b);
  }
  if (!ok) {
    out.buf[0] = '\0';
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (out.out_len)
    *out.out_len = b.len;
  return MT_SUCCESS;
}

static bool rb_parse_arg(RbSlice tok, MtRuleScriptArg *out) {
  if (!tok.data || tok.len == 0U || !out)
    return false;
  *out = (MtRuleScriptArg){0};
  if (rb_slice_eq(tok, "true")) {
    out->kind = MT_RULE_ARG_BOOL;
    out->value = 1;
    return true;
  }
  if (rb_slice_eq(tok, "false")) {
    out->kind = MT_RULE_ARG_BOOL;
    out->value = 0;
    return true;
  }
  if (rb_slice_eq(tok, "$source_id")) {
    out->kind = MT_RULE_ARG_SOURCE_ID;
    return true;
  }
  if (rb_slice_eq(tok, "$target_id")) {
    out->kind = MT_RULE_ARG_TARGET_ID;
    return true;
  }
  if (rb_slice_eq(tok, "$score")) {
    out->kind = MT_RULE_ARG_SCORE;
    return true;
  }
  if (rb_slice_eq(tok, "$dx")) {
    out->kind = MT_RULE_ARG_DX;
    return true;
  }
  if (rb_slice_eq(tok, "$dy")) {
    out->kind = MT_RULE_ARG_DY;
    return true;
  }
  static const char kVarPrefix[] = "$var:";
  const size_t prefix_len = sizeof kVarPrefix - 1U;
  if (tok.len > prefix_len) {
    bool match = true;
    for (size_t i = 0U; i < prefix_len; ++i) {
      if (tok.data[i] != kVarPrefix[i]) {
        match = false;
        break;
      }
    }
    if (match) {
      const RbSlice name = {.data = tok.data + prefix_len,
                            .len = tok.len - prefix_len};
      if (!rb_ident_ok(name))
        return false;
      out->kind = MT_RULE_ARG_VAR;
      const size_t n = name.len < sizeof out->var_name
                           ? name.len
                           : sizeof out->var_name - 1U;
      for (size_t i = 0U; i < n; ++i)
        out->var_name[i] = name.data[i];
      out->var_name[n] = '\0';
      return true;
    }
  }
  bool has_dot = false;
  for (size_t i = 0U; i < tok.len; ++i) {
    if (tok.data[i] == '.') {
      has_dot = true;
      break;
    }
  }
  if (has_dot) {
    out->kind = MT_RULE_ARG_FIXED;
    return rb_parse_fixed(tok, &out->value);
  }
  out->kind = MT_RULE_ARG_INT;
  return rb_parse_i64(tok, &out->value);
}

MtResult mt_rules_parse_script_call(const char *payload,
                                    MtRuleScriptCall *out) {
  if (!payload || !out)
    return MT_ERROR_INVALID_ARGUMENT;
  *out = (MtRuleScriptCall){0};
  size_t len = 0U;
  while (payload[len] != '\0') {
    const unsigned char c = (unsigned char)payload[len];
    if (c < 32U || c == 127U || c == '|')
      return MT_ERROR_INVALID_ARGUMENT;
    ++len;
    if (len > 512U)
      return MT_ERROR_INVALID_ARGUMENT;
  }
  if (len == 0U)
    return MT_ERROR_INVALID_ARGUMENT;

  size_t hash = len;
  for (size_t i = 0U; i < len; ++i) {
    if (payload[i] == '#') {
      hash = i;
      break;
    }
  }
  if (hash == 0U || hash >= (size_t)MT_RULES_SCRIPT_PATH_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  char path[MT_RULES_SCRIPT_PATH_MAX];
  for (size_t i = 0U; i < hash; ++i)
    path[i] = payload[i];
  path[hash] = '\0';
  if (!mt_rules_validate_script_path(path))
    return MT_ERROR_INVALID_ARGUMENT;

  size_t lparen = len;
  for (size_t i = hash + 1U; i < len; ++i) {
    if (payload[i] == '(') {
      lparen = i;
      break;
    }
  }
  if (lparen == len || lparen < hash + 2U)
    return MT_ERROR_INVALID_ARGUMENT;
  if (payload[len - 1U] != ')' || lparen + 1U > len - 1U)
    return MT_ERROR_INVALID_ARGUMENT;
  const RbSlice fn = {.data = payload + hash + 1U, .len = lparen - hash - 1U};
  if (!rb_ident_ok(fn))
    return MT_ERROR_INVALID_ARGUMENT;

  MtRuleScriptCall tmp = {0};
  rb_cstr_copy(tmp.script_path, sizeof tmp.script_path, path);
  for (size_t i = 0U; i < fn.len; ++i)
    tmp.func_name[i] = fn.data[i];
  tmp.func_name[fn.len] = '\0';

  const size_t inner_end = len - 1U;
  size_t s = lparen + 1U;
  size_t e = inner_end;
  while (s < e && (payload[s] == ' ' || payload[s] == '\t'))
    ++s;
  while (e > s && (payload[e - 1U] == ' ' || payload[e - 1U] == '\t'))
    --e;
  if (s == e) {
    *out = tmp;
    return MT_SUCCESS;
  }
  size_t seg = s;
  for (;;) {
    size_t comma = e;
    for (size_t k = seg; k < e; ++k) {
      if (payload[k] == ',') {
        comma = k;
        break;
      }
    }
    size_t as = seg;
    size_t ae = comma;
    while (as < ae && (payload[as] == ' ' || payload[as] == '\t'))
      ++as;
    while (ae > as && (payload[ae - 1U] == ' ' || payload[ae - 1U] == '\t'))
      --ae;
    if (as == ae || tmp.arg_count >= (size_t)MT_RULE_SCRIPT_ARGS_MAX)
      return MT_ERROR_INVALID_ARGUMENT;
    if (!rb_parse_arg((RbSlice){.data = payload + as, .len = ae - as},
                      &tmp.args[tmp.arg_count]))
      return MT_ERROR_INVALID_ARGUMENT;
    ++tmp.arg_count;
    if (comma == e)
      break;
    seg = comma + 1U;
  }
  *out = tmp;
  return MT_SUCCESS;
}

static bool rb_emit_arg(RbBuf *b, const MtRuleScriptArg *arg) {
  if (!b || !arg)
    return false;
  switch (arg->kind) {
  case MT_RULE_ARG_INT:
    return rb_i64(b, arg->value);
  case MT_RULE_ARG_BOOL:
    return rb_cstr(b, arg->value != 0 ? "true" : "false");
  case MT_RULE_ARG_FIXED:
    return rb_fixed_micro(b, arg->value);
  case MT_RULE_ARG_SOURCE_ID:
    return rb_cstr(b, "$source_id");
  case MT_RULE_ARG_TARGET_ID:
    return rb_cstr(b, "$target_id");
  case MT_RULE_ARG_SCORE:
    return rb_cstr(b, "$score");
  case MT_RULE_ARG_DX:
    return rb_cstr(b, "$dx");
  case MT_RULE_ARG_DY:
    return rb_cstr(b, "$dy");
  case MT_RULE_ARG_VAR: {
    const size_t n = rb_cstr_len(arg->var_name);
    if (!rb_ident_ok((RbSlice){.data = arg->var_name, .len = n}))
      return false;
    return rb_cstr(b, "$var:") && rb_cstr(b, arg->var_name);
  }
  }
  return false;
}

MtResult mt_rules_format_script_call(const MtRuleScriptCall *call,
                                     MtRuleTextOut out) {
  if (out.buf && out.cap > 0U)
    out.buf[0] = '\0';
  if (out.out_len)
    *out.out_len = 0U;
  if (!call || !out.buf || out.cap == 0U)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!mt_rules_validate_script_path(call->script_path))
    return MT_ERROR_INVALID_ARGUMENT;
  if (call->arg_count > (size_t)MT_RULE_SCRIPT_ARGS_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t fn_len = rb_cstr_len(call->func_name);
  if (!rb_ident_ok((RbSlice){.data = call->func_name, .len = fn_len}))
    return MT_ERROR_INVALID_ARGUMENT;

  RbBuf b = {.data = out.buf, .cap = out.cap, .len = 0U};
  bool ok = rb_cstr(&b, call->script_path) && rb_ch(&b, '#') &&
            rb_cstr(&b, call->func_name) && rb_ch(&b, '(');
  for (size_t i = 0U; ok && i < call->arg_count; ++i) {
    if (i > 0U)
      ok = rb_cstr(&b, ", ");
    ok = ok && rb_emit_arg(&b, &call->args[i]);
  }
  ok = ok && rb_ch(&b, ')') && rb_finish(&b);
  if (!ok) {
    out.buf[0] = '\0';
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (out.out_len)
    *out.out_len = b.len;
  return MT_SUCCESS;
}

/** @brief Parsed `var=rhs`, `var+=rhs`, or `var-=rhs` payload. */
typedef struct {
  char name[32]; /**< NUL-terminated variable identifier. */
  int op;        /**< 0 for '=', 1 for '+=', 2 for '-='. */
  int64_t rhs;   /**< Parsed right-hand side value. */
} RbVarAssign;

/** @brief Parsed `var<op>rhs:scene` payload. */
typedef struct {
  char name[32];                        /**< NUL-terminated variable name. */
  char op[3];                           /**< Comparison operator text. */
  MtRuleCompareOp cmp_op;               /**< Enumerated comparison operator. */
  int64_t rhs;                          /**< Parsed right-hand side value. */
  char scene[MT_RULES_SCRIPT_PATH_MAX]; /**< NUL-terminated scene payload. */
} RbVarScene;

static bool rb_parse_var_assign(const char *payload, RbVarAssign *out) {
  if (!payload || !out)
    return false;
  *out = (RbVarAssign){0};
  size_t eq = 0U;
  bool found = false;
  for (size_t i = 0U; payload[i] != '\0'; ++i) {
    if (payload[i] == '=') {
      eq = i;
      found = true;
      break;
    }
  }
  if (!found)
    return false;
  int op = 0;
  size_t nlen = eq;
  if (eq > 0U && payload[eq - 1U] == '+') {
    op = 1;
    nlen = eq - 1U;
  } else if (eq > 0U && payload[eq - 1U] == '-') {
    op = 2;
    nlen = eq - 1U;
  }
  if (nlen == 0U || nlen >= sizeof out->name)
    return false;
  for (size_t i = 0U; i < nlen; ++i)
    out->name[i] = payload[i];
  out->name[nlen] = '\0';
  if (!rb_ident_ok((RbSlice){.data = out->name, .len = nlen}))
    return false;
  const char *vs = payload + eq + 1U;
  const size_t vlen = rb_cstr_len(vs);
  if (vlen == 0U ||
      !rb_parse_i64((RbSlice){.data = vs, .len = vlen}, &out->rhs))
    return false;
  out->op = op;
  return true;
}

static bool rb_parse_var_scene(const char *payload, RbVarScene *out) {
  if (!payload || !out)
    return false;
  *out = (RbVarScene){0};
  size_t colon = 0U;
  bool found = false;
  for (size_t i = 0U; payload[i] != '\0'; ++i) {
    if (payload[i] == ':') {
      colon = i;
      found = true;
      break;
    }
  }
  if (!found || payload[colon + 1U] == '\0')
    return false;
  size_t op_pos = 0U;
  size_t op_len = 0U;
  MtRuleCompareOp cmp_op = MT_RULE_CMP_EQ;
  for (size_t i = 0U; i < colon; ++i) {
    if (i + 1U < colon && payload[i] == '>' && payload[i + 1U] == '=') {
      op_pos = i;
      op_len = 2U;
      cmp_op = MT_RULE_CMP_GE;
      break;
    }
    if (i + 1U < colon && payload[i] == '<' && payload[i + 1U] == '=') {
      op_pos = i;
      op_len = 2U;
      cmp_op = MT_RULE_CMP_LE;
      break;
    }
    if (i + 1U < colon && payload[i] == '=' && payload[i + 1U] == '=') {
      op_pos = i;
      op_len = 2U;
      cmp_op = MT_RULE_CMP_EQ;
      break;
    }
    if (payload[i] == '>') {
      op_pos = i;
      op_len = 1U;
      cmp_op = MT_RULE_CMP_GT;
      break;
    }
    if (payload[i] == '<') {
      op_pos = i;
      op_len = 1U;
      cmp_op = MT_RULE_CMP_LT;
      break;
    }
  }
  if (op_len == 0U || op_pos == 0U || op_pos >= sizeof out->name)
    return false;
  for (size_t i = 0U; i < op_pos; ++i)
    out->name[i] = payload[i];
  out->name[op_pos] = '\0';
  if (!rb_ident_ok((RbSlice){.data = out->name, .len = op_pos}))
    return false;
  for (size_t i = 0U; i < op_len; ++i)
    out->op[i] = payload[op_pos + i];
  out->op[op_len] = '\0';
  out->cmp_op = cmp_op;
  const char *vs = payload + op_pos + op_len;
  const size_t vlen = colon - op_pos - op_len;
  if (vlen == 0U ||
      !rb_parse_i64((RbSlice){.data = vs, .len = vlen}, &out->rhs))
    return false;
  const char *scene = payload + colon + 1U;
  if (!rb_safe_rel_path(scene, sizeof out->scene))
    return false;
  rb_cstr_copy(out->scene, sizeof out->scene, scene);
  return true;
}

static bool rb_rule_valid_for_version(const MtRuleEntry *r, uint32_t version) {
  if (!r)
    return false;
  const int trig_max =
      version >= 3U ? MT_RULE_TRIG_VAR_CHANGED : MT_RULE_TRIG_TIMER;
  const int eff_max =
      version >= 2U ? MT_RULE_ACT_CALL_SCRIPT : MT_RULE_ACT_FSM_TRIGGER;
  if (r->trigger < MT_RULE_TRIG_INPUT || r->trigger > trig_max)
    return false;
  if (r->effect < MT_RULE_ACT_MOVE || r->effect > eff_max)
    return false;
  if (!isfinite(r->speed))
    return false;
  if (!mt_rules_condition_valid(&r->condition))
    return false;
  if (version < 3U && r->condition.kind != MT_RULE_COND_NONE)
    return false;
  if (r->trigger == MT_RULE_TRIG_VAR_CHANGED &&
      r->condition.kind != MT_RULE_COND_VAR)
    return false;
  if (r->effect == MT_RULE_ACT_IF_VAR_SCENE &&
      r->condition.kind != MT_RULE_COND_NONE)
    return false;
  size_t n = 0U;
  while (n < (size_t)MT_RULES_PAYLOAD_MAX && r->payload[n] != '\0') {
    const unsigned char c = (unsigned char)r->payload[n];
    if (c < 32U || c == 127U || c == '|')
      return false;
    ++n;
  }
  if (n >= (size_t)MT_RULES_PAYLOAD_MAX)
    return false;
  if (r->effect == MT_RULE_ACT_CALL_SCRIPT) {
    MtRuleScriptCall call = {0};
    if (mt_rules_parse_script_call(r->payload, &call) != MT_SUCCESS)
      return false;
  } else if ((r->effect == MT_RULE_ACT_PLAY_AUDIO ||
              r->effect == MT_RULE_ACT_SWITCH_SCENE) &&
             r->payload[0] != '\0') {
    if (!rb_safe_rel_path(r->payload, (size_t)MT_RULES_PAYLOAD_MAX))
      return false;
  } else if (version >= 3U && r->effect == MT_RULE_ACT_SET_VAR) {
    RbVarAssign va = {0};
    if (!rb_parse_var_assign(r->payload, &va))
      return false;
  } else if (version >= 3U && r->effect == MT_RULE_ACT_IF_VAR_SCENE) {
    RbVarScene vs = {0};
    if (!rb_parse_var_scene(r->payload, &vs))
      return false;
  }
  return true;
}

MtResult mt_rules_validate_entry(const MtRuleEntry *rule) {
  return rb_rule_valid_for_version(rule, 3U) ? MT_SUCCESS
                                             : MT_ERROR_INVALID_ARGUMENT;
}

MtResult mt_rules_upgrade_v3(const MtRuleEntry *rules, size_t count,
                             MtRuleParseOut out) {
  if (out.out_count)
    *out.out_count = 0U;
  if (out.out_version)
    *out.out_version = 0U;
  if (count > (size_t)MT_RULES_MAX || count > out.cap)
    return MT_ERROR_INVALID_ARGUMENT;
  if (count > 0U && (!rules || !out.rules))
    return MT_ERROR_INVALID_ARGUMENT;

  MtRuleEntry next[MT_RULES_MAX];
  for (size_t i = 0U; i < count; ++i) {
    if (!rb_rule_valid_for_version(&rules[i], 3U))
      return MT_ERROR_INVALID_ARGUMENT;
    MtRuleEntry e = rules[i];
    if (e.effect == MT_RULE_ACT_IF_VAR_SCENE) {
      RbVarScene vs = {0};
      if (!rb_parse_var_scene(e.payload, &vs))
        return MT_ERROR_INVALID_ARGUMENT;
      e.effect = MT_RULE_ACT_SWITCH_SCENE;
      e.condition = (MtRuleCondition){
          .kind = MT_RULE_COND_VAR,
          .op = vs.cmp_op,
          .value_type = MT_VAR_INT64,
          .int_value = vs.rhs,
      };
      rb_cstr_copy(e.condition.var_name, sizeof e.condition.var_name, vs.name);
      rb_cstr_copy(e.payload, sizeof e.payload, vs.scene);
    }
    if (!rb_rule_valid_for_version(&e, 3U))
      return MT_ERROR_INVALID_ARGUMENT;
    next[i] = e;
  }
  for (size_t i = 0U; i < count; ++i)
    out.rules[i] = next[i];
  if (out.out_count)
    *out.out_count = count;
  if (out.out_version)
    *out.out_version = 3U;
  return MT_SUCCESS;
}

MtResult mt_rules_build_preset(MtRulePreset preset, MtRulePresetSpec spec,
                               MtRuleEntry *out) {
  if (!out)
    return MT_ERROR_INVALID_ARGUMENT;
  if (spec.speed != 0.0f && !isfinite(spec.speed))
    return MT_ERROR_INVALID_ARGUMENT;
  MtRuleEntry e = {0};
  switch (preset) {
  case MT_RULE_PRESET_INPUT_MOVE:
    if (spec.source_id == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_INPUT;
    e.effect = MT_RULE_ACT_MOVE;
    e.source_id = spec.source_id;
    e.speed = spec.speed > 0.0f ? spec.speed : 3.0f;
    break;
  case MT_RULE_PRESET_COLLIDE_AUDIO:
    if (spec.source_id == 0U || spec.target_id == 0U || !spec.payload ||
        spec.payload[0] == '\0')
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_COLLIDE;
    e.effect = MT_RULE_ACT_PLAY_AUDIO;
    e.source_id = spec.source_id;
    e.target_id = spec.target_id;
    rb_cstr_copy(e.payload, sizeof e.payload, spec.payload);
    break;
  case MT_RULE_PRESET_COLLIDE_SCORE:
    if (spec.source_id == 0U || spec.target_id == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_COLLIDE;
    e.effect = MT_RULE_ACT_ADD_SCORE;
    e.source_id = spec.source_id;
    e.target_id = spec.target_id;
    break;
  case MT_RULE_PRESET_COLLIDE_COLLECT:
    if (spec.source_id == 0U || spec.target_id == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_COLLIDE;
    e.effect = MT_RULE_ACT_COLLECT;
    e.source_id = spec.source_id;
    e.target_id = spec.target_id;
    break;
  case MT_RULE_PRESET_TIMER_SCORE:
    e.trigger = MT_RULE_TRIG_TIMER;
    e.effect = MT_RULE_ACT_ADD_SCORE;
    e.source_id = spec.source_id;
    e.interval_ms = spec.interval_ms > 0U ? spec.interval_ms : 250U;
    break;
  case MT_RULE_PRESET_TIMER_SCENE:
    e.trigger = MT_RULE_TRIG_TIMER;
    e.effect = MT_RULE_ACT_SWITCH_SCENE;
    e.source_id = spec.source_id;
    e.interval_ms = spec.interval_ms > 0U ? spec.interval_ms : 200U;
    rb_cstr_copy(e.payload, sizeof e.payload,
                 (spec.payload && spec.payload[0] != '\0') ? spec.payload
                                                           : "restart");
    break;
  case MT_RULE_PRESET_COLLIDE_SET_VAR:
    if (spec.source_id == 0U || spec.target_id == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_COLLIDE;
    e.effect = MT_RULE_ACT_SET_VAR;
    e.source_id = spec.source_id;
    e.target_id = spec.target_id;
    rb_cstr_copy(e.payload, sizeof e.payload,
                 (spec.payload && spec.payload[0] != '\0') ? spec.payload
                                                           : "keys+=1");
    break;
  case MT_RULE_PRESET_COLLIDE_IF_SCENE:
    if (spec.source_id == 0U || spec.target_id == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_COLLIDE;
    e.effect = MT_RULE_ACT_SWITCH_SCENE;
    e.source_id = spec.source_id;
    e.target_id = spec.target_id;
    e.condition = (MtRuleCondition){
        .kind = MT_RULE_COND_VAR,
        .op = MT_RULE_CMP_GE,
        .value_type = MT_VAR_INT64,
        .int_value = 1,
    };
    rb_cstr_copy(e.condition.var_name, sizeof e.condition.var_name, "keys");
    rb_cstr_copy(e.payload, sizeof e.payload,
                 (spec.payload && spec.payload[0] != '\0') ? spec.payload
                                                           : "restart");
    break;
  case MT_RULE_PRESET_COLLIDE_FSM:
    if (spec.source_id == 0U || spec.target_id == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_COLLIDE;
    e.effect = MT_RULE_ACT_FSM_TRIGGER;
    e.source_id = spec.source_id;
    e.target_id = spec.target_id;
    rb_cstr_copy(e.payload, sizeof e.payload,
                 (spec.payload && spec.payload[0] != '\0') ? spec.payload
                                                           : "Move");
    break;
  case MT_RULE_PRESET_COLLIDE_SCRIPT:
    if (spec.source_id == 0U || spec.target_id == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_COLLIDE;
    e.effect = MT_RULE_ACT_CALL_SCRIPT;
    e.source_id = spec.source_id;
    e.target_id = spec.target_id;
    rb_cstr_copy(e.payload, sizeof e.payload,
                 (spec.payload && spec.payload[0] != '\0')
                     ? spec.payload
                     : "scripts/main.mt2#on_rule(10)");
    break;
  default:
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (mt_rules_validate_entry(&e) != MT_SUCCESS)
    return MT_ERROR_INVALID_ARGUMENT;
  *out = e;
  return MT_SUCCESS;
}

MtResult mt_rules_to_behavior(const MtRuleEntry *entry, MtBehaviorRule *out) {
  if (!entry || !out || mt_rules_validate_entry(entry) != MT_SUCCESS)
    return MT_ERROR_INVALID_ARGUMENT;
  if (entry->condition.kind != MT_RULE_COND_NONE)
    return MT_ERROR_INVALID_ARGUMENT;
  MtBehaviorRule beh = {0};
  if (entry->trigger == MT_RULE_TRIG_TIMER &&
      entry->effect == MT_RULE_ACT_ADD_SCORE) {
    if (entry->interval_ms == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    beh.trigger = MT_TRIGGER_TIMER;
    beh.interval_ns = (uint64_t)entry->interval_ms * UINT64_C(1000000);
    beh.effect = MT_EFFECT_ADD_SCORE;
    beh.target_node = entry->source_id;
    beh.score_delta = 10;
  } else if (entry->trigger == MT_RULE_TRIG_COLLIDE &&
             entry->effect == MT_RULE_ACT_ADD_SCORE) {
    beh.trigger = MT_TRIGGER_COLLISION;
    beh.node_a = entry->source_id;
    beh.node_b = entry->target_id;
    beh.effect = MT_EFFECT_ADD_SCORE;
    beh.target_node = entry->source_id;
    beh.score_delta = 10;
  } else if (entry->trigger == MT_RULE_TRIG_INPUT &&
             entry->effect == MT_RULE_ACT_MOVE) {
    beh.trigger = MT_TRIGGER_ACTION;
    beh.action = 0U;
    beh.effect = MT_EFFECT_MOVE;
    beh.target_node = entry->source_id;
    beh.delta =
        (MtVec2){.x = entry->speed > 0.0f ? entry->speed : 3.0f, .y = 0.0f};
  } else {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = beh;
  return MT_SUCCESS;
}

MtResult mt_rules_from_behavior(const MtBehaviorRule *beh, MtRuleEntry *out) {
  if (!beh || !out)
    return MT_ERROR_INVALID_ARGUMENT;
  MtRuleEntry e = {0};
  if (beh->trigger == MT_TRIGGER_ACTION) {
    e.trigger = MT_RULE_TRIG_INPUT;
    e.source_id = beh->target_node;
  } else if (beh->trigger == MT_TRIGGER_COLLISION) {
    e.trigger = MT_RULE_TRIG_COLLIDE;
    e.source_id = beh->node_a;
    e.target_id = beh->node_b;
  } else if (beh->trigger == MT_TRIGGER_TIMER) {
    if (beh->interval_ns == 0U)
      return MT_ERROR_INVALID_ARGUMENT;
    const uint64_t ms = beh->interval_ns / UINT64_C(1000000);
    if (ms > (uint64_t)UINT32_MAX)
      return MT_ERROR_INVALID_ARGUMENT;
    e.trigger = MT_RULE_TRIG_TIMER;
    e.source_id = beh->target_node;
    e.interval_ms = ms > 0U ? (uint32_t)ms : 1U;
  } else {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  if (beh->effect == MT_EFFECT_MOVE) {
    if (!isfinite(beh->delta.x) || !isfinite(beh->delta.y))
      return MT_ERROR_INVALID_ARGUMENT;
    e.effect = MT_RULE_ACT_MOVE;
    e.source_id = beh->target_node;
    e.speed = hypotf(beh->delta.x, beh->delta.y);
  } else if (beh->effect == MT_EFFECT_TOGGLE_VISIBLE) {
    e.effect = MT_RULE_ACT_COLLECT;
    e.target_id = beh->target_node;
  } else if (beh->effect == MT_EFFECT_ADD_SCORE) {
    e.effect = MT_RULE_ACT_ADD_SCORE;
    if (e.source_id == 0U)
      e.source_id = beh->target_node;
  } else {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (mt_rules_validate_entry(&e) != MT_SUCCESS)
    return MT_ERROR_INVALID_ARGUMENT;
  *out = e;
  return MT_SUCCESS;
}

bool mt_rules_trigger_event_source(int trigger, MtEventSource *out_source) {
  MtEventSource src = MT_EVENT_SRC_INPUT;
  switch (trigger) {
  case MT_RULE_TRIG_INPUT:
    src = MT_EVENT_SRC_INPUT;
    break;
  case MT_RULE_TRIG_COLLIDE:
    src = MT_EVENT_SRC_CONTACT;
    break;
  case MT_RULE_TRIG_TIMER:
    src = MT_EVENT_SRC_TIMER;
    break;
  case MT_RULE_TRIG_VAR_CHANGED:
    src = MT_EVENT_SRC_VAR_CHANGED;
    break;
  default:
    return false;
  }
  if (out_source)
    *out_source = src;
  return true;
}

MtResult mt_rules_eval_condition(const MtRuleCondition *cond,
                                 const MtVarStore *vars, uint64_t owner_node_id,
                                 bool *out_matched) {
  if (!cond || !out_matched || !mt_rules_condition_valid(cond))
    return MT_ERROR_INVALID_ARGUMENT;
  if (cond->kind == MT_RULE_COND_NONE) {
    *out_matched = true;
    return MT_SUCCESS;
  }
  if (!vars)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtVarEntry *var = nullptr;
  if (cond->var_id != 0U) {
    var = mt_var_get(vars, cond->var_id);
  } else {
    if (owner_node_id != 0U) {
      var = mt_var_find(vars,
                        (MtVarScopeKey){.scope = MT_VAR_SCOPE_NODE,
                                        .owner_node_id = owner_node_id},
                        cond->var_name);
    }
    if (!var) {
      var = mt_var_find(
          vars,
          (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U},
          cond->var_name);
    }
    if (!var) {
      var = mt_var_find(
          vars,
          (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT, .owner_node_id = 0U},
          cond->var_name);
    }
  }
  if (!var || var->type != cond->value_type)
    return MT_ERROR_INVALID_ARGUMENT;

  bool matched = false;
  if (cond->value_type == MT_VAR_BOOL) {
    const int64_t lhs = var->current_value.as_bool ? 1 : 0;
    const int64_t rhs = cond->int_value != 0 ? 1 : 0;
    matched = (cond->op == MT_RULE_CMP_EQ) ? (lhs == rhs) : (lhs != rhs);
  } else if (cond->value_type == MT_VAR_INT64) {
    const int64_t lhs = var->current_value.as_int64;
    const int64_t rhs = cond->int_value;
    switch (cond->op) {
    case MT_RULE_CMP_EQ:
      matched = lhs == rhs;
      break;
    case MT_RULE_CMP_NE:
      matched = lhs != rhs;
      break;
    case MT_RULE_CMP_LT:
      matched = lhs < rhs;
      break;
    case MT_RULE_CMP_LE:
      matched = lhs <= rhs;
      break;
    case MT_RULE_CMP_GT:
      matched = lhs > rhs;
      break;
    case MT_RULE_CMP_GE:
      matched = lhs >= rhs;
      break;
    }
  } else if (cond->value_type == MT_VAR_FLOAT) {
    const float lhs = var->current_value.as_float;
    const float rhs = cond->float_value;
    if (!isfinite(lhs))
      return MT_ERROR_INVALID_ARGUMENT;
    switch (cond->op) {
    case MT_RULE_CMP_EQ:
      matched = lhs == rhs;
      break;
    case MT_RULE_CMP_NE:
      matched = lhs != rhs;
      break;
    case MT_RULE_CMP_LT:
      matched = lhs < rhs;
      break;
    case MT_RULE_CMP_LE:
      matched = lhs <= rhs;
      break;
    case MT_RULE_CMP_GT:
      matched = lhs > rhs;
      break;
    case MT_RULE_CMP_GE:
      matched = lhs >= rhs;
      break;
    }
  } else {
    const bool eq =
        rb_cstr_eq(var->current_value.as_string, cond->string_value);
    matched = (cond->op == MT_RULE_CMP_EQ) ? eq : !eq;
  }
  *out_matched = matched;
  return MT_SUCCESS;
}

MtResult mt_rules_match_event(const MtRuleEntry *rule,
                              const MtEventRecord *event, bool *out_matched) {
  if (!rule || !event || !out_matched)
    return MT_ERROR_INVALID_ARGUMENT;
  if (mt_rules_validate_entry(rule) != MT_SUCCESS)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!mt_event_source_valid(event->source) || event->event_type == 0U)
    return MT_ERROR_INVALID_ARGUMENT;

  MtEventSource want = MT_EVENT_SRC_INPUT;
  if (!mt_rules_trigger_event_source(rule->trigger, &want))
    return MT_ERROR_INVALID_ARGUMENT;
  if (event->source != want) {
    *out_matched = false;
    return MT_SUCCESS;
  }
  bool ok = false;
  if (rule->trigger == MT_RULE_TRIG_INPUT) {
    ok = rule->source_id == 0U || event->target_id == 0U ||
         event->target_id == rule->source_id;
  } else if (rule->trigger == MT_RULE_TRIG_COLLIDE) {
    ok = rule->source_id != 0U && rule->target_id != 0U &&
         ((event->sender_id == rule->source_id &&
           event->target_id == rule->target_id) ||
          (event->sender_id == rule->target_id &&
           event->target_id == rule->source_id));
  } else if (rule->trigger == MT_RULE_TRIG_TIMER) {
    ok = rule->interval_ms > 0U &&
         (rule->source_id == 0U || event->target_id == 0U ||
          event->target_id == rule->source_id);
  } else if (rule->trigger == MT_RULE_TRIG_VAR_CHANGED) {
    ok = rule->condition.kind == MT_RULE_COND_VAR &&
         event->var_type == rule->condition.value_type &&
         (rule->condition.var_id == 0U ||
          event->target_id == rule->condition.var_id);
  }
  *out_matched = ok;
  return MT_SUCCESS;
}

static bool rb_parse_rule_line(RbSlice line, uint32_t version,
                               MtRuleEntry *out) {
  if (!line.data || !out || line.len == 0U || line.len >= RB_LINE_MAX)
    return false;
  RbSlice f[9];
  size_t nf = 0U;
  size_t start = 0U;
  for (size_t i = 0U; i <= line.len; ++i) {
    if (i == line.len || line.data[i] == '|') {
      if (nf >= 9U)
        return false;
      f[nf++] = (RbSlice){.data = line.data + start, .len = i - start};
      start = i + 1U;
    }
  }
  if (version >= 3U) {
    if (nf != 9U)
      return false;
  } else {
    if (nf != 7U && nf != 8U)
      return false;
  }
  if (!rb_slice_eq(f[0], "rule"))
    return false;
  int64_t trigger = 0;
  int64_t effect = 0;
  const int64_t trigger_max = version >= 3U ? 3 : 2;
  if (!rb_parse_i64(f[1], &trigger) || trigger < 0 || trigger > trigger_max)
    return false;
  const int64_t effect_max = version >= 2U ? 8 : 7;
  if (!rb_parse_i64(f[2], &effect) || effect < 0 || effect > effect_max)
    return false;
  uint64_t source = 0U;
  uint64_t target = 0U;
  float speed = 0.0f;
  uint32_t interval = 0U;
  if (!rb_parse_u64(f[3], &source) || !rb_parse_u64(f[4], &target))
    return false;
  if (!rb_parse_float(f[5], &speed) || !rb_parse_u32(f[6], &interval))
    return false;

  MtRuleEntry e = {0};
  e.trigger = (int)trigger;
  e.effect = (int)effect;
  e.source_id = source;
  e.target_id = target;
  e.speed = speed;
  e.interval_ms = interval;

  RbSlice payload = {.data = "", .len = 0U};
  if (version >= 3U) {
    if (!rb_parse_condition_slice(f[7], &e.condition))
      return false;
    payload = f[8];
  } else {
    payload = nf == 8U ? f[7] : (RbSlice){.data = "", .len = 0U};
  }
  if (payload.len >= (size_t)MT_RULES_PAYLOAD_MAX)
    return false;
  for (size_t i = 0U; i < payload.len; ++i)
    e.payload[i] = payload.data[i];
  e.payload[payload.len] = '\0';
  if (!rb_rule_valid_for_version(&e, version))
    return false;
  *out = e;
  return true;
}

MtResult mt_rules_parse_text(const char *text, size_t len, MtRuleParseOut out) {
  if (out.out_count)
    *out.out_count = 0U;
  if (out.out_version)
    *out.out_version = 0U;
  if (!text || len == 0U || (!out.rules && out.cap > 0U))
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0U; i < len; ++i) {
    if (text[i] == '\0')
      return MT_ERROR_INVALID_ARGUMENT;
  }
  static const char kMagic[] = "mathot-rules-v";
  const size_t magic_len = sizeof kMagic - 1U;
  if (len < RB_HEADER_LEN)
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0U; i < magic_len; ++i) {
    if (text[i] != kMagic[i])
      return MT_ERROR_INVALID_ARGUMENT;
  }
  uint32_t version = 0U;
  if (text[magic_len] == '1')
    version = 1U;
  else if (text[magic_len] == '2')
    version = 2U;
  else if (text[magic_len] == '3')
    version = 3U;
  else
    return MT_ERROR_INVALID_ARGUMENT;
  if (text[magic_len + 1U] != '\n')
    return MT_ERROR_INVALID_ARGUMENT;
  static const char kSum[] = "checksum=";
  const size_t sum_len = sizeof kSum - 1U;
  const size_t sum_at = magic_len + 2U;
  for (size_t i = 0U; i < sum_len; ++i) {
    if (text[sum_at + i] != kSum[i])
      return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t hex_at = sum_at + sum_len;
  uint64_t expected = 0U;
  for (size_t i = 0U; i < (size_t)RB_HEX_LEN; ++i) {
    const char c = text[hex_at + i];
    uint64_t d = 0U;
    if (c >= '0' && c <= '9')
      d = (uint64_t)(c - '0');
    else if (c >= 'a' && c <= 'f')
      d = (uint64_t)(c - 'a') + 10U;
    else if (c >= 'A' && c <= 'F')
      d = (uint64_t)(c - 'A') + 10U;
    else
      return MT_ERROR_INVALID_ARGUMENT;
    expected = (expected << 4U) | d;
  }
  if (text[hex_at + RB_HEX_LEN] != '\n')
    return MT_ERROR_INVALID_ARGUMENT;
  const char *body = text + RB_HEADER_LEN;
  const size_t body_len = len - RB_HEADER_LEN;
  if (mt_rules_checksum(body, body_len) != expected)
    return MT_ERROR_INVALID_ARGUMENT;
  if (body_len > 0U && body[body_len - 1U] != '\n')
    return MT_ERROR_INVALID_ARGUMENT;

  MtRuleEntry next[MT_RULES_MAX];
  size_t count = 0U;
  size_t pos = 0U;
  while (pos < body_len) {
    size_t end = pos;
    while (end < body_len && body[end] != '\n')
      ++end;
    if (end >= body_len)
      return MT_ERROR_INVALID_ARGUMENT;
    if (count >= (size_t)MT_RULES_MAX || count >= out.cap)
      return MT_ERROR_INVALID_ARGUMENT;
    if (!rb_parse_rule_line((RbSlice){.data = body + pos, .len = end - pos},
                            version, &next[count]))
      return MT_ERROR_INVALID_ARGUMENT;
    ++count;
    pos = end + 1U;
  }
  for (size_t i = 0U; i < count; ++i)
    out.rules[i] = next[i];
  if (out.out_count)
    *out.out_count = count;
  if (out.out_version)
    *out.out_version = version;
  return MT_SUCCESS;
}

static bool rb_rules_need_v3(const MtRuleEntry *rules, size_t count) {
  for (size_t i = 0U; i < count; ++i) {
    if (rules[i].condition.kind != MT_RULE_COND_NONE ||
        rules[i].trigger >= MT_RULE_TRIG_VAR_CHANGED)
      return true;
  }
  return false;
}

MtResult mt_rules_format_text(const MtRuleEntry *rules, size_t count,
                              MtRuleFormatOpts opts, MtRuleTextOut out) {
  if (out.buf && out.cap > 0U)
    out.buf[0] = '\0';
  if (out.out_len)
    *out.out_len = 0U;
  if (opts.out_version)
    *opts.out_version = 0U;
  if (!out.buf || out.cap == 0U || count > (size_t)MT_RULES_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  if (count > 0U && !rules)
    return MT_ERROR_INVALID_ARGUMENT;

  uint32_t version = 1U;
  for (size_t i = 0U; i < count; ++i) {
    if (rules[i].effect == MT_RULE_ACT_CALL_SCRIPT && version < 2U)
      version = 2U;
  }
  if (opts.force_v2 && version < 2U)
    version = 2U;
  if (opts.force_v3 || rb_rules_need_v3(rules, count))
    version = 3U;

  for (size_t i = 0U; i < count; ++i) {
    if (!rb_rule_valid_for_version(&rules[i], version))
      return MT_ERROR_INVALID_ARGUMENT;
  }

  char body[RB_BODY_MAX];
  RbBuf b = {.data = body, .cap = sizeof body, .len = 0U};
  for (size_t i = 0U; i < count; ++i) {
    const MtRuleEntry *r = &rules[i];
    bool ok = rb_cstr(&b, "rule|") && rb_i64(&b, (int64_t)r->trigger) &&
              rb_ch(&b, '|') && rb_i64(&b, (int64_t)r->effect) &&
              rb_ch(&b, '|') && rb_u64(&b, r->source_id) && rb_ch(&b, '|') &&
              rb_u64(&b, r->target_id) && rb_ch(&b, '|') &&
              rb_fixed(&b, r->speed, 4U) && rb_ch(&b, '|') &&
              rb_u64(&b, (uint64_t)r->interval_ms) && rb_ch(&b, '|');
    if (ok && version >= 3U) {
      char cond_buf[MT_RULES_COND_TEXT_MAX];
      size_t cond_len = 0U;
      if (mt_rules_format_condition(&r->condition,
                                    (MtRuleTextOut){.buf = cond_buf,
                                                    .cap = sizeof cond_buf,
                                                    .out_len = &cond_len}) !=
          MT_SUCCESS)
        return MT_ERROR_INVALID_ARGUMENT;
      ok = rb_str(&b, (RbSlice){.data = cond_buf, .len = cond_len}) &&
           rb_ch(&b, '|');
    }
    ok = ok && rb_cstr(&b, r->payload) && rb_ch(&b, '\n');
    if (!ok)
      return MT_ERROR_OUT_OF_MEMORY;
  }
  if (!rb_finish(&b))
    return MT_ERROR_OUT_OF_MEMORY;

  const char *hdr = version >= 3U   ? "mathot-rules-v3\n"
                    : version >= 2U ? "mathot-rules-v2\n"
                                    : "mathot-rules-v1\n";
  RbBuf o = {.data = out.buf, .cap = out.cap, .len = 0U};
  const bool ok =
      rb_cstr(&o, hdr) && rb_cstr(&o, "checksum=") &&
      rb_hex16(&o, mt_rules_checksum(body, b.len)) && rb_ch(&o, '\n') &&
      rb_str(&o, (RbSlice){.data = body, .len = b.len}) && rb_finish(&o);
  if (!ok) {
    out.buf[0] = '\0';
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (out.out_len)
    *out.out_len = o.len;
  if (opts.out_version)
    *opts.out_version = version;
  return MT_SUCCESS;
}

size_t mt_rules_bridge_host_specs(MtVm2HostBinding *out_hosts, size_t cap) {
  static const MtVm2Type kInt1[1] = {MT_VM2_TYPE_INT};
  static const MtVm2Type kInt2[2] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_INT};
  static const MtVm2Type kInt3[3] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_INT,
                                     MT_VM2_TYPE_INT};
  static const MtVm2Type kMove[4] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_FIXED,
                                     MT_VM2_TYPE_INT, MT_VM2_TYPE_INT};
  static const MtVm2Type kVisible[2] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_BOOL};
  static const MtVm2Type kPos[3] = {MT_VM2_TYPE_INT, MT_VM2_TYPE_FIXED,
                                    MT_VM2_TYPE_FIXED};
  static const MtVm2HostBinding kSpecs[MT_RULES_BRIDGE_HOST_COUNT] = {
      {"rule_add_score", NULL, 1U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kInt1},
      {"rule_get_score", NULL, 0U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_INT,
       NULL},
      {"rule_move", NULL, 4U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT, kMove},
      {"rule_collect", NULL, 1U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kInt1},
      {"rule_set_visible", NULL, 2U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kVisible},
      {"rule_node_x", NULL, 1U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_FIXED,
       kInt1},
      {"rule_node_y", NULL, 1U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_FIXED,
       kInt1},
      {"rule_set_pos", NULL, 3U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT, kPos},
      {"rule_var_get", NULL, 1U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_INT, kInt1},
      {"rule_var_set", NULL, 2U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kInt2},
      {"rule_play_audio", NULL, 1U, MT_VM2_CAP_AUDIO, MT_VM2_TYPE_INT, kInt1},
      {"rule_switch_scene", NULL, 1U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kInt1},
      {"rule_fsm_trigger", NULL, 2U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kInt2},
      {"rule_collide_enter", NULL, 3U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_BOOL,
       kInt3},
      {"rule_timer_tick", NULL, 3U, MT_VM2_CAP_WORLD_READ, MT_VM2_TYPE_BOOL,
       kInt3},
      {"rule_call_script", NULL, 1U, MT_VM2_CAP_WORLD_WRITE, MT_VM2_TYPE_INT,
       kInt1},
  };
  if (out_hosts) {
    for (size_t i = 0U; i < cap && i < (size_t)MT_RULES_BRIDGE_HOST_COUNT; ++i)
      out_hosts[i] = kSpecs[i];
  }
  return (size_t)MT_RULES_BRIDGE_HOST_COUNT;
}

static void rb_sanitize_upper(const char *src, char out[RB_SYM_NAME_MAX]) {
  size_t n = 0U;
  if (src) {
    for (size_t i = 0U; src[i] != '\0' && n + 1U < RB_SYM_NAME_MAX; ++i) {
      char c = src[i];
      if (c >= 'a' && c <= 'z')
        c = (char)(c - 'a' + 'A');
      else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'))
        c = '_';
      out[n++] = c;
    }
  }
  if (n == 0U) {
    out[0] = 'X';
    out[1] = '\0';
    return;
  }
  if (out[0] >= '0' && out[0] <= '9') {
    if (n + 2U > RB_SYM_NAME_MAX)
      --n;
    for (size_t i = n; i > 0U; --i)
      out[i] = out[i - 1U];
    out[0] = '_';
    ++n;
  }
  out[n] = '\0';
}

static bool rb_sym_taken(const RbSymTab *t, const char *name) {
  for (size_t i = 0U; i < t->count; ++i) {
    if (rb_cstr_eq(t->items[i].name, name))
      return true;
  }
  return false;
}

static size_t rb_sym_intern(RbSymTab *t, const char *raw) {
  if (!t || !raw || raw[0] == '\0')
    return RB_SYM_MAX;
  char tagged[RB_SYM_NAME_MAX];
  rb_cstr_copy(tagged, sizeof tagged, t->tag ? t->tag : "");
  rb_cstr_append(tagged, sizeof tagged, raw);
  char base[RB_SYM_NAME_MAX] = {0};
  rb_sanitize_upper(tagged, base);
  for (size_t i = 0U; i < t->count; ++i) {
    if (rb_cstr_eq(t->items[i].name, base))
      return i;
  }
  if (t->count >= RB_SYM_MAX)
    return RB_SYM_MAX;
  char cand[RB_SYM_NAME_MAX] = {0};
  rb_cstr_copy(cand, RB_SYM_NAME_MAX, base);
  size_t attempt = 2U;
  while (rb_sym_taken(t, cand)) {
    char suffix[16];
    suffix[0] = '_';
    size_t sl = 1U;
    char rev[12];
    size_t rl = 0U;
    size_t v = attempt;
    do {
      rev[rl++] = (char)('0' + (int)(v % 10U));
      v /= 10U;
    } while (v > 0U && rl < sizeof rev);
    while (rl > 0U && sl + 1U < sizeof suffix)
      suffix[sl++] = rev[--rl];
    suffix[sl] = '\0';
    const size_t base_len = rb_cstr_len(base);
    size_t keep = base_len;
    if (keep + sl + 1U > RB_SYM_NAME_MAX)
      keep = RB_SYM_NAME_MAX - sl - 1U;
    for (size_t i = 0U; i < keep; ++i)
      cand[i] = base[i];
    for (size_t i = 0U; i < sl; ++i)
      cand[keep + i] = suffix[i];
    cand[keep + sl] = '\0';
    ++attempt;
    if (attempt > 9999U)
      return RB_SYM_MAX;
  }
  rb_cstr_copy(t->items[t->count].name, RB_SYM_NAME_MAX, cand);
  ++t->count;
  return t->count - 1U;
}

static bool rb_emit_enum(RbBuf *b, const RbSymTab *t, const char *enum_name) {
  if (!b || !t || !enum_name)
    return false;
  if (t->count == 0U || t->count > RB_ENUM_MAX)
    return true;
  if (!rb_cstr(b, "enum ") || !rb_cstr(b, enum_name) || !rb_cstr(b, " { "))
    return false;
  for (size_t i = 0U; i < t->count; ++i) {
    if (i > 0U && !rb_cstr(b, ", "))
      return false;
    if (!rb_cstr(b, t->items[i].name) || !rb_cstr(b, " = ") ||
        !rb_u64(b, (uint64_t)i))
      return false;
  }
  return rb_cstr(b, " };\n");
}

static bool rb_emit_sym_ref(RbBuf *b, const RbSymTab *t, size_t idx,
                            const char *enum_name) {
  if (!b || !t || !enum_name)
    return false;
  if (idx >= t->count)
    return rb_u64(b, 0U);
  if (t->count <= RB_ENUM_MAX) {
    return rb_cstr(b, enum_name) && rb_ch(b, '.') &&
           rb_cstr(b, t->items[idx].name);
  }
  return rb_u64(b, (uint64_t)idx);
}

/** @brief Per-rule resolved symbol indices collected before emission. */
typedef struct {
  size_t cond_var_idx[MT_RULES_MAX]; /**< Condition variable symbol index. */
  size_t var_idx[MT_RULES_MAX];      /**< Action variable symbol index. */
  size_t scene_idx[MT_RULES_MAX];    /**< Scene symbol index. */
  size_t audio_idx[MT_RULES_MAX];    /**< Audio symbol index. */
  size_t fsm_idx[MT_RULES_MAX];      /**< FSM event symbol index. */
  size_t arg_var_idx[MT_RULES_MAX][MT_RULE_SCRIPT_ARGS_MAX]; /**< Arg vars. */
} RbRuleSyms;

static const MtEditorNode *rb_scene_node(const MtEditorScene *scene,
                                         uint64_t id) {
  if (!scene || id == 0U)
    return NULL;
  for (size_t i = 0U; i < scene->count; ++i) {
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  }
  return NULL;
}

static bool rb_emit_i64_rhs(RbBuf *b, int64_t v) {
  if (v < 0)
    return rb_ch(b, '(') && rb_i64(b, v) && rb_ch(b, ')');
  return rb_i64(b, v);
}

static bool rb_emit_cond_expr(RbEmit *e, const MtRuleCondition *cond,
                              size_t var_idx) {
  if (!e || !e->out || !cond || cond->kind != MT_RULE_COND_VAR)
    return false;
  RbBuf *b = e->out;
  const char *op = rb_cmp_op_str(cond->op);
  if (!op)
    return false;
  if (!rb_cstr(b, "rule_var_get(") ||
      !rb_emit_sym_ref(b, e->vars, var_idx, "RuleVar") || !rb_cstr(b, ") ") ||
      !rb_cstr(b, op) || !rb_ch(b, ' '))
    return false;
  if (cond->value_type == MT_VAR_BOOL)
    return rb_u64(b, cond->int_value != 0 ? 1U : 0U);
  if (cond->value_type == MT_VAR_INT64)
    return rb_emit_i64_rhs(b, cond->int_value);
  if (cond->value_type == MT_VAR_FLOAT) {
    int64_t micro = 0;
    if (!rb_float_to_micro(cond->float_value, &micro))
      return false;
    return rb_emit_i64_rhs(b, micro);
  }
  const uint32_t h =
      rb_fnv1a_32(cond->string_value, rb_cstr_len(cond->string_value));
  return rb_u64(b, (uint64_t)h);
}

static bool rb_emit_action(RbEmit *e, const MtRuleEntry *r, size_t idx,
                           const RbRuleSyms *syms, const char *pad) {
  if (!e || !e->out || !r || !syms || !pad)
    return false;
  RbBuf *b = e->out;
  switch (r->effect) {
  case MT_RULE_ACT_MOVE: {
    const float spd = r->speed > 0.0f ? r->speed : 3.0f;
    return rb_cstr(b, pad) && rb_cstr(b, "rule_move(") &&
           rb_u64(b, r->source_id) && rb_cstr(b, ", ") &&
           rb_fixed_trim(b, spd) && rb_cstr(b, ", dx, dy);\n") &&
           rb_cstr(b, pad) && rb_cstr(b, "fired = fired + 1;\n");
  }
  case MT_RULE_ACT_PLAY_AUDIO:
    return rb_cstr(b, pad) && rb_cstr(b, "rule_play_audio(") &&
           rb_emit_sym_ref(b, e->audios, syms->audio_idx[idx], "RuleAudio") &&
           rb_cstr(b, ");\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "fired = fired + 1;\n");
  case MT_RULE_ACT_SWITCH_SCENE:
    return rb_cstr(b, pad) && rb_cstr(b, "rule_switch_scene(") &&
           rb_emit_sym_ref(b, e->scenes, syms->scene_idx[idx], "RuleScene") &&
           rb_cstr(b, ");\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "return fired + 1;\n");
  case MT_RULE_ACT_ADD_SCORE:
    return rb_cstr(b, pad) && rb_cstr(b, "rule_add_score(10);\n") &&
           rb_cstr(b, pad) && rb_cstr(b, "fired = fired + 1;\n");
  case MT_RULE_ACT_COLLECT:
    return rb_cstr(b, pad) && rb_cstr(b, "rule_collect(") &&
           rb_u64(b, r->target_id) && rb_cstr(b, ");\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "fired = fired + 1;\n");
  case MT_RULE_ACT_SET_VAR: {
    RbVarAssign va = {0};
    if (!rb_parse_var_assign(r->payload, &va))
      return rb_cstr(b, pad) && rb_cstr(b, "// invalid SET_VAR payload\n");
    if (!rb_cstr(b, pad) || !rb_cstr(b, "rule_var_set(") ||
        !rb_emit_sym_ref(b, e->vars, syms->var_idx[idx], "RuleVar") ||
        !rb_cstr(b, ", "))
      return false;
    if (va.op == 0) {
      if (!rb_i64(b, va.rhs))
        return false;
    } else {
      if (!rb_cstr(b, "rule_var_get(") ||
          !rb_emit_sym_ref(b, e->vars, syms->var_idx[idx], "RuleVar") ||
          !rb_cstr(b, va.op == 1 ? ") + " : ") - ") ||
          !rb_emit_i64_rhs(b, va.rhs))
        return false;
    }
    return rb_cstr(b, ");\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "fired = fired + 1;\n");
  }
  case MT_RULE_ACT_IF_VAR_SCENE: {
    RbVarScene vs = {0};
    if (!rb_parse_var_scene(r->payload, &vs))
      return rb_cstr(b, pad) && rb_cstr(b, "// invalid IF_VAR_SCENE payload\n");
    if (!rb_cstr(b, pad) || !rb_cstr(b, "if (rule_var_get(") ||
        !rb_emit_sym_ref(b, e->vars, syms->var_idx[idx], "RuleVar") ||
        !rb_cstr(b, ") ") || !rb_cstr(b, vs.op) || !rb_ch(b, ' ') ||
        !rb_emit_i64_rhs(b, vs.rhs))
      return false;
    return rb_cstr(b, ") {\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "  rule_switch_scene(") &&
           rb_emit_sym_ref(b, e->scenes, syms->scene_idx[idx], "RuleScene") &&
           rb_cstr(b, ");\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "  return fired + 1;\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "}\n");
  }
  case MT_RULE_ACT_FSM_TRIGGER:
    return rb_cstr(b, pad) && rb_cstr(b, "rule_fsm_trigger(") &&
           rb_u64(b, r->source_id) && rb_cstr(b, ", ") &&
           rb_emit_sym_ref(b, e->fsms, syms->fsm_idx[idx], "RuleFsm") &&
           rb_cstr(b, ");\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "fired = fired + 1;\n");
  case MT_RULE_ACT_CALL_SCRIPT:
    return rb_cstr(b, pad) && rb_cstr(b, "rule_call_script(") &&
           rb_u64(b, (uint64_t)idx) && rb_cstr(b, ");\n") && rb_cstr(b, pad) &&
           rb_cstr(b, "fired = fired + 1;\n");
  default:
    return true;
  }
}

static bool rb_emit_guarded_action(RbEmit *e, const MtRuleEntry *r, size_t idx,
                                   const RbRuleSyms *syms) {
  RbBuf *b = e->out;
  if (r->condition.kind == MT_RULE_COND_VAR) {
    if (!rb_cstr(b, "    if (") ||
        !rb_emit_cond_expr(e, &r->condition, syms->cond_var_idx[idx]) ||
        !rb_cstr(b, ") {\n"))
      return false;
    if (!rb_emit_action(e, r, idx, syms, "      "))
      return false;
    return rb_cstr(b, "    }\n");
  }
  return rb_emit_action(e, r, idx, syms, "    ");
}

static bool rb_emit_rule(RbEmit *e, const MtRuleEntry *r, size_t idx,
                         const RbRuleSyms *syms) {
  if (!e || !e->out || !r || !syms)
    return false;
  RbBuf *b = e->out;
  if (r->trigger == MT_RULE_TRIG_INPUT) {
    if (r->condition.kind == MT_RULE_COND_NONE) {
      if (r->effect == MT_RULE_ACT_MOVE) {
        const float spd = r->speed > 0.0f ? r->speed : 3.0f;
        return rb_cstr(b, "  if (dx != 0 || dy != 0) { rule_move(") &&
               rb_u64(b, r->source_id) && rb_cstr(b, ", ") &&
               rb_fixed_trim(b, spd) &&
               rb_cstr(b, ", dx, dy); fired = fired + 1; }\n");
      }
      if (r->effect == MT_RULE_ACT_CALL_SCRIPT) {
        return rb_cstr(b, "  // ") && rb_cstr(b, r->payload) &&
               rb_ch(b, '\n') &&
               rb_cstr(b, "  if (dx != 0 || dy != 0) { rule_call_script(") &&
               rb_u64(b, (uint64_t)idx) &&
               rb_cstr(b, "); fired = fired + 1; }\n");
      }
      return rb_cstr(b, "  // input trigger has no effect for this action\n");
    }
    if (r->effect == MT_RULE_ACT_CALL_SCRIPT) {
      if (!rb_cstr(b, "  // ") || !rb_cstr(b, r->payload) || !rb_ch(b, '\n'))
        return false;
    }
    if (!rb_cstr(b, "  if (dx != 0 || dy != 0) {\n"))
      return false;
    if (!rb_emit_guarded_action(e, r, idx, syms))
      return false;
    return rb_cstr(b, "  }\n");
  }
  if (r->trigger == MT_RULE_TRIG_COLLIDE) {
    if (!rb_cstr(b, "  if (rule_collide_enter(") || !rb_u64(b, (uint64_t)idx) ||
        !rb_cstr(b, ", ") || !rb_u64(b, r->source_id) || !rb_cstr(b, ", ") ||
        !rb_u64(b, r->target_id) || !rb_cstr(b, ")) {\n"))
      return false;
    if (!rb_emit_guarded_action(e, r, idx, syms))
      return false;
    return rb_cstr(b, "  }\n");
  }
  if (r->trigger == MT_RULE_TRIG_TIMER) {
    if (r->interval_ms == 0U)
      return rb_cstr(b, "  // skipped (interval_ms == 0)\n");
    if (!rb_cstr(b, "  if (rule_timer_tick(") || !rb_u64(b, (uint64_t)idx) ||
        !rb_cstr(b, ", ") || !rb_u64(b, (uint64_t)r->interval_ms) ||
        !rb_cstr(b, ", dt_ms)) {\n"))
      return false;
    if (!rb_emit_guarded_action(e, r, idx, syms))
      return false;
    return rb_cstr(b, "  }\n");
  }
  if (r->trigger == MT_RULE_TRIG_VAR_CHANGED) {
    if (!rb_cstr(b, "  if (") ||
        !rb_emit_cond_expr(e, &r->condition, syms->cond_var_idx[idx]) ||
        !rb_cstr(b, ") {\n"))
      return false;
    if (!rb_emit_action(e, r, idx, syms, "    "))
      return false;
    return rb_cstr(b, "  }\n");
  }
  return false;
}

MtResult mt_rules_export_script2(const MtRuleEntry *rules, size_t count,
                                 const MtEditorScene *scene,
                                 MtRuleTextOut out) {
  if (out.buf && out.cap > 0U)
    out.buf[0] = '\0';
  if (out.out_len)
    *out.out_len = 0U;
  if (!out.buf || out.cap == 0U || count > (size_t)MT_RULES_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  if (count > 0U && !rules)
    return MT_ERROR_INVALID_ARGUMENT;

  const bool has_v3 = rb_rules_need_v3(rules, count);
  const uint32_t valid_ver = has_v3 ? 3U : 2U;
  for (size_t i = 0U; i < count; ++i) {
    if (!rb_rule_valid_for_version(&rules[i], valid_ver))
      return MT_ERROR_INVALID_ARGUMENT;
  }

  RbSymTab vars = {0};
  RbSymTab audios = {0};
  RbSymTab scenes = {0};
  RbSymTab fsms = {0};
  vars.tag = "VAR_";
  audios.tag = "AUDIO_";
  scenes.tag = "SCENE_";
  fsms.tag = "FSM_";
  RbRuleSyms syms;
  for (size_t i = 0U; i < (size_t)MT_RULES_MAX; ++i) {
    syms.cond_var_idx[i] = RB_SYM_MAX;
    syms.var_idx[i] = RB_SYM_MAX;
    syms.scene_idx[i] = RB_SYM_MAX;
    syms.audio_idx[i] = RB_SYM_MAX;
    syms.fsm_idx[i] = RB_SYM_MAX;
    for (size_t k = 0U; k < (size_t)MT_RULE_SCRIPT_ARGS_MAX; ++k)
      syms.arg_var_idx[i][k] = RB_SYM_MAX;
  }
  for (size_t i = 0U; i < count; ++i) {
    const MtRuleEntry *r = &rules[i];
    if (r->condition.kind == MT_RULE_COND_VAR)
      syms.cond_var_idx[i] = rb_sym_intern(&vars, r->condition.var_name);
    switch (r->effect) {
    case MT_RULE_ACT_PLAY_AUDIO:
      syms.audio_idx[i] = rb_sym_intern(&audios, r->payload);
      break;
    case MT_RULE_ACT_SWITCH_SCENE:
      syms.scene_idx[i] = rb_sym_intern(&scenes, r->payload);
      break;
    case MT_RULE_ACT_SET_VAR: {
      RbVarAssign va = {0};
      if (rb_parse_var_assign(r->payload, &va))
        syms.var_idx[i] = rb_sym_intern(&vars, va.name);
      break;
    }
    case MT_RULE_ACT_IF_VAR_SCENE: {
      RbVarScene vs = {0};
      if (rb_parse_var_scene(r->payload, &vs)) {
        syms.var_idx[i] = rb_sym_intern(&vars, vs.name);
        syms.scene_idx[i] = rb_sym_intern(&scenes, vs.scene);
      }
      break;
    }
    case MT_RULE_ACT_FSM_TRIGGER:
      syms.fsm_idx[i] = rb_sym_intern(&fsms, r->payload);
      break;
    case MT_RULE_ACT_CALL_SCRIPT: {
      MtRuleScriptCall call = {0};
      if (mt_rules_parse_script_call(r->payload, &call) == MT_SUCCESS) {
        for (size_t k = 0U; k < call.arg_count; ++k) {
          if (call.args[k].kind == MT_RULE_ARG_VAR)
            syms.arg_var_idx[i][k] =
                rb_sym_intern(&vars, call.args[k].var_name);
        }
      }
      break;
    }
    default:
      break;
    }
  }

  char body[RB_BODY_MAX];
  RbBuf b = {.data = body, .cap = sizeof body, .len = 0U};
  RbEmit e = {.out = &b,
              .vars = &vars,
              .audios = &audios,
              .scenes = &scenes,
              .fsms = &fsms};
  bool ok =
      rb_cstr(
          &b,
          has_v3
              ? "// Generated from Mathot visual rules (mathot-rules-v3)\n"
              : "// Generated from Mathot visual rules (mathot-rules-v2)\n") &&
      rb_emit_enum(&b, &vars, "RuleVar") &&
      rb_emit_enum(&b, &audios, "RuleAudio") &&
      rb_emit_enum(&b, &scenes, "RuleScene") &&
      rb_emit_enum(&b, &fsms, "RuleFsm") &&
      rb_cstr(&b, "\nfn rules_step(dx: int, dy: int, dt_ms: int) -> int {\n");
  if (ok && count == 0U)
    ok = rb_cstr(&b, "  return 0;\n");
  if (ok && count > 0U) {
    ok = rb_cstr(&b, "  let fired: int = 0;\n");
    for (size_t i = 0U; ok && i < count; ++i) {
      ok = rb_cstr(&b, "  // Rule ") && rb_u64(&b, (uint64_t)(i + 1U));
      if (ok && scene) {
        const MtEditorNode *node = rb_scene_node(scene, rules[i].source_id);
        if (node)
          ok = rb_cstr(&b, " - ") && rb_cstr(&b, node->name);
      }
      ok = ok && rb_ch(&b, '\n') && rb_emit_rule(&e, &rules[i], i, &syms);
    }
    ok = ok && rb_cstr(&b, "  return fired;\n");
  }
  ok = ok && rb_cstr(&b, "}\n") && rb_finish(&b);
  if (!ok) {
    out.buf[0] = '\0';
    return MT_ERROR_OUT_OF_MEMORY;
  }

  RbBuf o = {.data = out.buf, .cap = out.cap, .len = 0U};
  if (!rb_str(&o, (RbSlice){.data = body, .len = b.len}) || !rb_finish(&o)) {
    out.buf[0] = '\0';
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (out.out_len)
    *out.out_len = o.len;
  return MT_SUCCESS;
}
