#include <mathot/editor_hud.h>

#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static_assert(sizeof(float) == sizeof(uint32_t),
              "MtHudBindBank requires 32-bit IEEE-754 float");

enum : uint64_t { HUD_FNV_PRIME = 1099511628211ULL };

typedef struct {
  const char *lhs;
  const char *rhs;
} HudStrPair;

typedef struct {
  const char *cursor;
  bool ok;
} HudCursor;

typedef struct {
  const char *fmt;
  const char *val_str;
} HudTemplateIn;

typedef struct {
  MtVarType expected;
  MtVarType actual;
} HudTypePair;

typedef struct {
  char *buf;
  size_t cap;
  size_t len;
  bool overflow;
} HudBuf;

static void hud_zero_bytes(void *dst, size_t len) {
  unsigned char *p = (unsigned char *)dst;
  for (size_t i = 0U; i < len; ++i)
    p[i] = 0U;
}

static void hud_copy_bytes(void *dst, size_t len, const void *src) {
  unsigned char *d = (unsigned char *)dst;
  const unsigned char *s = (const unsigned char *)src;
  for (size_t i = 0U; i < len; ++i)
    d[i] = s[i];
}

static size_t hud_bounded_len(const char *str, size_t limit) {
  if (!str)
    return limit;
  size_t n = 0U;
  while (n < limit && str[n] != '\0')
    ++n;
  return n;
}

static bool hud_str_eq(HudStrPair pair) {
  if (!pair.lhs || !pair.rhs)
    return false;
  return strcmp(pair.lhs, pair.rhs) == 0;
}

static void hud_copy_cstr(char *dst, size_t cap, const char *src) {
  hud_zero_bytes(dst, cap);
  if (!src || cap == 0U)
    return;
  size_t i = 0U;
  while (src[i] != '\0' && i + 1U < cap) {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static void hud_buf_init(HudBuf *b, char *dst, size_t cap) {
  b->buf = dst;
  b->cap = cap;
  b->len = 0U;
  b->overflow = false;
  if (dst && cap > 0U)
    dst[0] = '\0';
}

static void hud_buf_char(HudBuf *b, char ch) {
  if (!b)
    return;
  if (!b->buf || b->len + 1U >= b->cap) {
    b->overflow = true;
    return;
  }
  b->buf[b->len++] = ch;
  b->buf[b->len] = '\0';
}

static void hud_buf_nstr(HudBuf *b, const char *src, size_t count) {
  if (!b || !src)
    return;
  for (size_t i = 0U; i < count; ++i)
    hud_buf_char(b, src[i]);
}

static void hud_buf_cstr(HudBuf *b, const char *src) {
  if (!b || !src)
    return;
  for (size_t i = 0U; src[i] != '\0'; ++i)
    hud_buf_char(b, src[i]);
}

static void hud_buf_u64(HudBuf *b, uint64_t val) {
  char digits[24];
  size_t n = 0U;
  if (val == 0U) {
    digits[n++] = '0';
  } else {
    while (val > 0U && n < sizeof(digits)) {
      digits[n++] = (char)('0' + (val % 10U));
      val /= 10U;
    }
  }
  while (n > 0U)
    hud_buf_char(b, digits[--n]);
}

static void hud_buf_i64(HudBuf *b, int64_t val) {
  uint64_t mag = 0U;
  if (val < 0) {
    hud_buf_char(b, '-');
    mag = (uint64_t)(-(val + 1)) + 1U;
  } else {
    mag = (uint64_t)val;
  }
  hud_buf_u64(b, mag);
}

static void hud_buf_f32_fixed2(HudBuf *b, float raw) {
  double v = (isfinite(raw) && raw != 0.0f) ? (double)raw : 0.0;
  if (v < 0.0) {
    hud_buf_char(b, '-');
    v = -v;
  }
  double scaled = floor(v * 100.0 + 0.5);
  if (!isfinite(scaled) || scaled > 9.0e15)
    scaled = 9.0e15;
  const uint64_t total = (uint64_t)scaled;
  hud_buf_u64(b, total / 100U);
  hud_buf_char(b, '.');
  const uint64_t frac = total % 100U;
  hud_buf_char(b, (char)('0' + (frac / 10U)));
  hud_buf_char(b, (char)('0' + (frac % 10U)));
}

static void hud_buf_f32_compact(HudBuf *b, float raw) {
  double v = (isfinite(raw) && raw != 0.0f) ? (double)raw : 0.0;
  if (v < 0.0) {
    hud_buf_char(b, '-');
    v = -v;
  }
  double scaled = floor(v * 1000000.0 + 0.5);
  if (!isfinite(scaled) || scaled > 9.0e15)
    scaled = 9.0e15;
  const uint64_t total = (uint64_t)scaled;
  hud_buf_u64(b, total / 1000000U);
  uint64_t frac = total % 1000000U;
  if (frac == 0U)
    return;
  char fbuf[6];
  for (int i = 5; i >= 0; --i) {
    fbuf[i] = (char)('0' + (frac % 10U));
    frac /= 10U;
  }
  size_t flen = 6U;
  while (flen > 0U && fbuf[flen - 1U] == '0')
    --flen;
  hud_buf_char(b, '.');
  hud_buf_nstr(b, fbuf, flen);
}

static bool hud_text_safe(const char *str, size_t max_bytes) {
  if (!str)
    return false;
  const size_t len = hud_bounded_len(str, max_bytes);
  if (len >= max_bytes)
    return false;
  for (size_t i = 0U; i < len; ++i) {
    const unsigned char c = (unsigned char)str[i];
    if (c == (unsigned char)'|' || c == (unsigned char)'\r' ||
        c == (unsigned char)'\n' || c < 0x20U || c == 0x7FU) {
      return false;
    }
  }
  return true;
}

static bool hud_kind_valid(MtHudBindKind kind) {
  return kind == MT_HUD_BIND_TEXT || kind == MT_HUD_BIND_BAR ||
         kind == MT_HUD_BIND_VISIBLE;
}

static bool hud_var_type_valid(MtVarType type) {
  return type == MT_VAR_BOOL || type == MT_VAR_INT64 || type == MT_VAR_FLOAT ||
         type == MT_VAR_STRING;
}

static bool hud_cmp_op_valid(MtRuleCompareOp op) {
  return op == MT_RULE_CMP_EQ || op == MT_RULE_CMP_NE || op == MT_RULE_CMP_LT ||
         op == MT_RULE_CMP_LE || op == MT_RULE_CMP_GT || op == MT_RULE_CMP_GE;
}

static const char *hud_var_type_name(MtVarType type) {
  switch (type) {
  case MT_VAR_BOOL:
    return "bool";
  case MT_VAR_INT64:
    return "int64";
  case MT_VAR_FLOAT:
    return "float";
  case MT_VAR_STRING:
    return "string";
  }
  return "unknown";
}

static const char *hud_cmp_op_text(MtRuleCompareOp op) {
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
  return "==";
}

static bool hud_parse_var_type(const char *tok, MtVarType *out) {
  if (!tok || !out)
    return false;
  if (hud_str_eq((HudStrPair){tok, "bool"})) {
    *out = MT_VAR_BOOL;
    return true;
  }
  if (hud_str_eq((HudStrPair){tok, "int64"})) {
    *out = MT_VAR_INT64;
    return true;
  }
  if (hud_str_eq((HudStrPair){tok, "float"})) {
    *out = MT_VAR_FLOAT;
    return true;
  }
  if (hud_str_eq((HudStrPair){tok, "string"})) {
    *out = MT_VAR_STRING;
    return true;
  }
  return false;
}

static bool hud_parse_cmp_op(const char *tok, MtRuleCompareOp *out) {
  if (!tok || !out)
    return false;
  if (hud_str_eq((HudStrPair){tok, "=="})) {
    *out = MT_RULE_CMP_EQ;
    return true;
  }
  if (hud_str_eq((HudStrPair){tok, "!="})) {
    *out = MT_RULE_CMP_NE;
    return true;
  }
  if (hud_str_eq((HudStrPair){tok, "<"})) {
    *out = MT_RULE_CMP_LT;
    return true;
  }
  if (hud_str_eq((HudStrPair){tok, "<="})) {
    *out = MT_RULE_CMP_LE;
    return true;
  }
  if (hud_str_eq((HudStrPair){tok, ">"})) {
    *out = MT_RULE_CMP_GT;
    return true;
  }
  if (hud_str_eq((HudStrPair){tok, ">="})) {
    *out = MT_RULE_CMP_GE;
    return true;
  }
  return false;
}

static void hud_fnv_bytes(uint64_t *h, const void *data, size_t len) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0U; i < len; ++i) {
    *h ^= (uint64_t)p[i];
    *h *= HUD_FNV_PRIME;
  }
}

static void hud_fnv_u32(uint64_t *h, uint32_t v) {
  const unsigned char b[4] = {
      (unsigned char)(v & 0xFFU), (unsigned char)((v >> 8U) & 0xFFU),
      (unsigned char)((v >> 16U) & 0xFFU), (unsigned char)((v >> 24U) & 0xFFU)};
  hud_fnv_bytes(h, b, sizeof(b));
}

static void hud_fnv_u64(uint64_t *h, uint64_t v) {
  unsigned char b[8];
  for (size_t i = 0U; i < 8U; ++i)
    b[i] = (unsigned char)((v >> (i * 8U)) & 0xFFU);
  hud_fnv_bytes(h, b, sizeof(b));
}

static void hud_fnv_f32(uint64_t *h, float v) {
  const float norm = (v == 0.0f) ? 0.0f : v;
  uint32_t bits = 0U;
  hud_copy_bytes(&bits, sizeof(bits), &norm);
  hud_fnv_u32(h, bits);
}

static void hud_fnv_cstr(uint64_t *h, const char *s) {
  const size_t n = s ? strlen(s) : 0U;
  hud_fnv_u64(h, (uint64_t)n);
  if (n > 0U)
    hud_fnv_bytes(h, s, n);
}

static void hud_push_diag(MtHudBindBank *bank, const MtHudDiag *diag) {
  if (!bank || !diag)
    return;
  ++bank->diag_total;
  if (bank->diag_count < (size_t)MT_HUD_DIAG_MAX) {
    bank->diags[bank->diag_count++] = *diag;
    return;
  }
  for (size_t i = 1U; i < (size_t)MT_HUD_DIAG_MAX; ++i)
    bank->diags[i - 1U] = bank->diags[i];
  bank->diags[MT_HUD_DIAG_MAX - 1U] = *diag;
}

static bool hud_bank_valid(const MtHudBindBank *bank) {
  return bank != nullptr && bank->count <= (size_t)MT_HUD_BIND_MAX &&
         bank->diag_count <= (size_t)MT_HUD_DIAG_MAX;
}

static const MtVarEntry *hud_lookup_var(const MtVarStore *vars, uint64_t var_id,
                                        const char *var_name,
                                        uint64_t owner_node_id) {
  if (!vars)
    return nullptr;
  if (var_id != 0U)
    return mt_var_get(vars, var_id);
  if (!var_name || var_name[0] == '\0')
    return nullptr;
  if (owner_node_id != 0U) {
    const MtVarEntry *node_entry =
        mt_var_find(vars,
                    (MtVarScopeKey){.scope = MT_VAR_SCOPE_NODE,
                                    .owner_node_id = owner_node_id},
                    var_name);
    if (node_entry)
      return node_entry;
  }
  const MtVarEntry *scene_entry = mt_var_find(
      vars, (MtVarScopeKey){.scope = MT_VAR_SCOPE_SCENE, .owner_node_id = 0U},
      var_name);
  if (scene_entry)
    return scene_entry;
  return mt_var_find(
      vars, (MtVarScopeKey){.scope = MT_VAR_SCOPE_PROJECT, .owner_node_id = 0U},
      var_name);
}

static MtHudBinding hud_canonicalize_binding(const MtHudBinding *src) {
  MtHudBinding out;
  hud_zero_bytes(&out, sizeof(out));
  out.widget_id = src->widget_id;
  out.kind = src->kind;
  out.var_id = src->var_id;
  out.owner_node_id = src->owner_node_id;
  hud_copy_cstr(out.var_name, sizeof(out.var_name), src->var_name);
  if (src->kind == MT_HUD_BIND_TEXT) {
    hud_copy_cstr(out.format, sizeof(out.format), src->format);
  } else if (src->kind == MT_HUD_BIND_BAR) {
    out.bar_range.min_value =
        src->bar_range.min_value == 0.0f ? 0.0f : src->bar_range.min_value;
    out.bar_range.max_value =
        src->bar_range.max_value == 0.0f ? 0.0f : src->bar_range.max_value;
  } else if (src->kind == MT_HUD_BIND_VISIBLE) {
    out.vis_mode = src->vis_mode;
    if (src->vis_mode == MT_HUD_VIS_BOOL) {
      out.invert_bool = src->invert_bool ? true : false;
    } else {
      out.cmp_op = src->cmp_op;
      out.cmp_type = src->cmp_type;
      if (src->cmp_type == MT_VAR_BOOL) {
        out.cmp_int = src->cmp_int != 0 ? 1 : 0;
      } else if (src->cmp_type == MT_VAR_INT64) {
        out.cmp_int = src->cmp_int;
      } else if (src->cmp_type == MT_VAR_FLOAT) {
        out.cmp_float = src->cmp_float == 0.0f ? 0.0f : src->cmp_float;
      } else if (src->cmp_type == MT_VAR_STRING) {
        hud_copy_cstr(out.cmp_string, sizeof(out.cmp_string), src->cmp_string);
      }
    }
  }
  return out;
}

void mt_hud_bank_init(MtHudBindBank *bank) {
  if (!bank)
    return;
  hud_zero_bytes(bank, sizeof(*bank));
}

void mt_hud_bank_clear(MtHudBindBank *bank) {
  if (!bank)
    return;
  hud_zero_bytes(bank, sizeof(*bank));
}

void mt_hud_bank_clear_diagnostics(MtHudBindBank *bank) {
  if (!bank)
    return;
  hud_zero_bytes(bank->diags, sizeof(bank->diags));
  bank->diag_count = 0U;
}

const char *mt_hud_bind_kind_name(MtHudBindKind kind) {
  switch (kind) {
  case MT_HUD_BIND_TEXT:
    return "text";
  case MT_HUD_BIND_BAR:
    return "bar";
  case MT_HUD_BIND_VISIBLE:
    return "visible";
  }
  return "unknown";
}

const char *mt_hud_diag_name(MtHudDiagKind kind) {
  switch (kind) {
  case MT_HUD_DIAG_NONE:
    return "none";
  case MT_HUD_DIAG_MISSING_VAR:
    return "missing_var";
  case MT_HUD_DIAG_TYPE_MISMATCH:
    return "type_mismatch";
  case MT_HUD_DIAG_INVALID_RANGE:
    return "invalid_range";
  case MT_HUD_DIAG_INVALID_BINDING:
    return "invalid_binding";
  case MT_HUD_DIAG_OVERFLOW:
    return "overflow";
  }
  return "unknown";
}

bool mt_hud_bar_range_valid(MtHudBarRange range) {
  if (!isfinite(range.min_value) || !isfinite(range.max_value))
    return false;
  const double span = (double)range.max_value - (double)range.min_value;
  return isfinite(span) && span > 0.0;
}

bool mt_hud_binding_valid(const MtHudBinding *binding) {
  if (!binding || binding->widget_id == 0U || !hud_kind_valid(binding->kind))
    return false;
  const size_t name_len =
      hud_bounded_len(binding->var_name, (size_t)MT_VAR_NAME_MAX);
  if (name_len >= (size_t)MT_VAR_NAME_MAX)
    return false;
  if (binding->var_id == 0U) {
    if (!mt_var_name_valid(binding->var_name))
      return false;
  } else if (name_len > 0U && !mt_var_name_valid(binding->var_name)) {
    return false;
  }
  if (binding->kind == MT_HUD_BIND_TEXT) {
    return hud_text_safe(binding->format, (size_t)MT_HUD_TEXT_MAX);
  }
  if (binding->kind == MT_HUD_BIND_BAR) {
    return mt_hud_bar_range_valid(binding->bar_range);
  }
  if (binding->kind == MT_HUD_BIND_VISIBLE) {
    if (binding->vis_mode == MT_HUD_VIS_BOOL)
      return true;
    if (binding->vis_mode != MT_HUD_VIS_COMPARE)
      return false;
    if (!hud_var_type_valid(binding->cmp_type) ||
        !hud_cmp_op_valid(binding->cmp_op))
      return false;
    if (binding->cmp_type == MT_VAR_BOOL) {
      return (binding->cmp_op == MT_RULE_CMP_EQ ||
              binding->cmp_op == MT_RULE_CMP_NE) &&
             (binding->cmp_int == 0 || binding->cmp_int == 1);
    }
    if (binding->cmp_type == MT_VAR_FLOAT) {
      return isfinite(binding->cmp_float) != 0;
    }
    if (binding->cmp_type == MT_VAR_STRING) {
      return (binding->cmp_op == MT_RULE_CMP_EQ ||
              binding->cmp_op == MT_RULE_CMP_NE) &&
             hud_text_safe(binding->cmp_string, (size_t)MT_HUD_STRING_ARG_MAX);
    }
    return true;
  }
  return false;
}

MtResult mt_hud_bank_set(MtHudBindBank *bank, const MtHudBinding *binding) {
  if (!hud_bank_valid(bank) || !binding)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!mt_hud_binding_valid(binding)) {
    MtHudDiag d;
    hud_zero_bytes(&d, sizeof(d));
    d.widget_id = binding->widget_id;
    d.var_id = binding->var_id;
    d.kind = binding->kind;
    d.diag_kind = (binding->kind == MT_HUD_BIND_BAR &&
                   !mt_hud_bar_range_valid(binding->bar_range))
                      ? MT_HUD_DIAG_INVALID_RANGE
                      : MT_HUD_DIAG_INVALID_BINDING;
    HudBuf db;
    hud_buf_init(&db, d.detail, sizeof(d.detail));
    hud_buf_cstr(&db, "Widget #");
    hud_buf_u64(&db, binding->widget_id);
    hud_buf_cstr(&db, ": invalid ");
    hud_buf_cstr(&db, mt_hud_bind_kind_name(binding->kind));
    hud_buf_cstr(&db, " binding");
    hud_push_diag(bank, &d);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtHudBinding clean = hud_canonicalize_binding(binding);
  for (size_t i = 0U; i < bank->count; ++i) {
    if (bank->items[i].widget_id == clean.widget_id &&
        bank->items[i].kind == clean.kind) {
      bank->items[i] = clean;
      return MT_SUCCESS;
    }
  }
  if (bank->count >= (size_t)MT_HUD_BIND_MAX) {
    MtHudDiag d;
    hud_zero_bytes(&d, sizeof(d));
    d.widget_id = clean.widget_id;
    d.var_id = clean.var_id;
    d.kind = clean.kind;
    d.diag_kind = MT_HUD_DIAG_OVERFLOW;
    HudBuf db;
    hud_buf_init(&db, d.detail, sizeof(d.detail));
    hud_buf_cstr(&db, "Widget #");
    hud_buf_u64(&db, clean.widget_id);
    hud_buf_cstr(&db, ": HUD binding capacity (");
    hud_buf_u64(&db, MT_HUD_BIND_MAX);
    hud_buf_cstr(&db, ") exceeded");
    hud_push_diag(bank, &d);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  bank->items[bank->count++] = clean;
  return MT_SUCCESS;
}

MtResult mt_hud_bank_remove(MtHudBindBank *bank, uint32_t widget_id,
                            MtHudBindKind kind) {
  if (!hud_bank_valid(bank) || widget_id == 0U || !hud_kind_valid(kind))
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0U; i < bank->count; ++i) {
    if (bank->items[i].widget_id == widget_id && bank->items[i].kind == kind) {
      for (size_t j = i + 1U; j < bank->count; ++j)
        bank->items[j - 1U] = bank->items[j];
      --bank->count;
      hud_zero_bytes(&bank->items[bank->count], sizeof(bank->items[0]));
      return MT_SUCCESS;
    }
  }
  return MT_ERROR_INVALID_ARGUMENT;
}

size_t mt_hud_bank_remove_widget(MtHudBindBank *bank, uint32_t widget_id) {
  if (!hud_bank_valid(bank) || widget_id == 0U)
    return 0U;
  size_t removed = 0U;
  size_t dst = 0U;
  for (size_t i = 0U; i < bank->count; ++i) {
    if (bank->items[i].widget_id == widget_id) {
      ++removed;
    } else {
      if (dst != i)
        bank->items[dst] = bank->items[i];
      ++dst;
    }
  }
  for (size_t i = dst; i < bank->count; ++i)
    hud_zero_bytes(&bank->items[i], sizeof(bank->items[0]));
  bank->count = dst;
  return removed;
}

const MtHudBinding *mt_hud_bank_find(const MtHudBindBank *bank,
                                     uint32_t widget_id, MtHudBindKind kind) {
  if (!hud_bank_valid(bank) || widget_id == 0U || !hud_kind_valid(kind))
    return nullptr;
  for (size_t i = 0U; i < bank->count; ++i) {
    if (bank->items[i].widget_id == widget_id && bank->items[i].kind == kind)
      return &bank->items[i];
  }
  return nullptr;
}

MtResult mt_hud_bank_upgrade_legacy(MtHudBindBank *bank, MtHudLegacySpec spec,
                                    const MtVarStore *vars) {
  if (!hud_bank_valid(bank) || spec.widget_id == 0U)
    return MT_ERROR_INVALID_ARGUMENT;
  if (spec.widget_kind != MT_HUD_LEGACY_LABEL &&
      spec.widget_kind != MT_HUD_LEGACY_BAR)
    return MT_ERROR_INVALID_ARGUMENT;
  if (!spec.action || strncmp(spec.action, "bind:", 5U) != 0)
    return MT_SUCCESS;
  const char *var_name = spec.action + 5U;
  if (!mt_var_name_valid(var_name))
    return MT_ERROR_INVALID_ARGUMENT;
  const MtVarEntry *found = hud_lookup_var(vars, 0U, var_name, 0U);
  const uint64_t pinned_id = found ? found->id : 0U;

  MtHudBinding text_bind;
  hud_zero_bytes(&text_bind, sizeof(text_bind));
  text_bind.widget_id = spec.widget_id;
  text_bind.kind = MT_HUD_BIND_TEXT;
  text_bind.var_id = pinned_id;
  hud_copy_cstr(text_bind.var_name, sizeof(text_bind.var_name), var_name);
  if (hud_str_eq((HudStrPair){var_name, "score"})) {
    hud_copy_cstr(text_bind.format, sizeof(text_bind.format),
                  "@menu.score {value}");
  } else if (spec.fallback_label && spec.fallback_label[0] != '\0' &&
             hud_text_safe(spec.fallback_label,
                           (size_t)MT_HUD_TEXT_MAX - 10U)) {
    HudBuf fb;
    hud_buf_init(&fb, text_bind.format, sizeof(text_bind.format));
    hud_buf_cstr(&fb, spec.fallback_label);
    hud_buf_cstr(&fb, " {value}");
  } else {
    hud_copy_cstr(text_bind.format, sizeof(text_bind.format), "{value}");
  }
  if (!mt_hud_binding_valid(&text_bind))
    return MT_ERROR_INVALID_ARGUMENT;

  const bool is_bar = spec.widget_kind == MT_HUD_LEGACY_BAR;
  MtHudBinding bar_bind;
  hud_zero_bytes(&bar_bind, sizeof(bar_bind));
  if (is_bar) {
    MtHudBarRange range = spec.bar_range;
    if (!mt_hud_bar_range_valid(range))
      range = (MtHudBarRange){.min_value = 0.0f, .max_value = 100.0f};
    bar_bind.widget_id = spec.widget_id;
    bar_bind.kind = MT_HUD_BIND_BAR;
    bar_bind.var_id = pinned_id;
    bar_bind.bar_range = range;
    hud_copy_cstr(bar_bind.var_name, sizeof(bar_bind.var_name), var_name);
    if (!mt_hud_binding_valid(&bar_bind))
      return MT_ERROR_INVALID_ARGUMENT;
  }

  /* Atomic capacity check before any mutation so a bar upgrade cannot leave
   * only half of the migrated bindings in the bank. */
  const size_t need_text =
      mt_hud_bank_find(bank, text_bind.widget_id, MT_HUD_BIND_TEXT) == nullptr
          ? 1U
          : 0U;
  const size_t need_bar =
      (is_bar &&
       mt_hud_bank_find(bank, bar_bind.widget_id, MT_HUD_BIND_BAR) == nullptr)
          ? 1U
          : 0U;
  if (bank->count + need_text + need_bar > (size_t)MT_HUD_BIND_MAX) {
    MtHudDiag d;
    hud_zero_bytes(&d, sizeof(d));
    d.widget_id = spec.widget_id;
    d.var_id = pinned_id;
    d.kind = is_bar ? MT_HUD_BIND_BAR : MT_HUD_BIND_TEXT;
    d.diag_kind = MT_HUD_DIAG_OVERFLOW;
    HudBuf db;
    hud_buf_init(&db, d.detail, sizeof(d.detail));
    hud_buf_cstr(&db, "Widget #");
    hud_buf_u64(&db, spec.widget_id);
    hud_buf_cstr(&db, ": HUD binding capacity (");
    hud_buf_u64(&db, MT_HUD_BIND_MAX);
    hud_buf_cstr(&db, ") exceeded");
    hud_push_diag(bank, &d);
    return MT_ERROR_OUT_OF_MEMORY;
  }

  if (is_bar) {
    const MtResult bar_rc = mt_hud_bank_set(bank, &bar_bind);
    if (bar_rc != MT_SUCCESS)
      return bar_rc;
  }
  return mt_hud_bank_set(bank, &text_bind);
}

size_t mt_hud_bank_resolve_ids(MtHudBindBank *bank, const MtVarStore *vars) {
  if (!hud_bank_valid(bank) || !vars)
    return 0U;
  size_t resolved = 0U;
  for (size_t i = 0U; i < bank->count; ++i) {
    MtHudBinding *b = &bank->items[i];
    if (b->var_id != 0U || b->var_name[0] == '\0')
      continue;
    const MtVarEntry *e =
        hud_lookup_var(vars, 0U, b->var_name, b->owner_node_id);
    if (e) {
      b->var_id = e->id;
      ++resolved;
    }
  }
  return resolved;
}

static void hud_format_var_value(const MtVarValue *val, char *buf, size_t cap) {
  hud_zero_bytes(buf, cap);
  if (!val || cap == 0U)
    return;
  HudBuf b;
  hud_buf_init(&b, buf, cap);
  switch (val->type) {
  case MT_VAR_BOOL:
    hud_buf_cstr(&b, val->as_bool ? "true" : "false");
    break;
  case MT_VAR_INT64:
    hud_buf_i64(&b, val->as_int64);
    break;
  case MT_VAR_FLOAT:
    hud_buf_f32_fixed2(&b, val->as_float);
    break;
  case MT_VAR_STRING:
    hud_buf_cstr(&b, val->as_string);
    break;
  }
}

static void hud_render_template(HudTemplateIn in, const MtHudEvalHooks *hooks,
                                char *out, size_t cap) {
  hud_zero_bytes(out, cap);
  if (!out || cap == 0U)
    return;
  const char *fmt = in.fmt;
  const char *val_str = in.val_str ? in.val_str : "";
  if (!fmt || fmt[0] == '\0') {
    hud_copy_cstr(out, cap, val_str);
    return;
  }
  /* Resolve a leading @i18n.key token if a hook is provided. */
  char resolved_fmt[MT_HUD_TEXT_MAX];
  hud_zero_bytes(resolved_fmt, sizeof(resolved_fmt));
  if (hooks && hooks->resolve_text && fmt[0] == '@') {
    size_t klen = 1U;
    while (fmt[klen] != '\0') {
      const unsigned char c = (unsigned char)fmt[klen];
      const bool key_ch =
          (c >= (unsigned char)'A' && c <= (unsigned char)'Z') ||
          (c >= (unsigned char)'a' && c <= (unsigned char)'z') ||
          (c >= (unsigned char)'0' && c <= (unsigned char)'9') ||
          c == (unsigned char)'_' || c == (unsigned char)'.' ||
          c == (unsigned char)'-';
      if (!key_ch)
        break;
      ++klen;
    }
    if (klen > 1U && klen < sizeof(resolved_fmt)) {
      char key_tok[MT_HUD_TEXT_MAX];
      hud_zero_bytes(key_tok, sizeof(key_tok));
      hud_copy_bytes(key_tok, klen, fmt);
      key_tok[klen] = '\0';
      const char *loc = hooks->resolve_text(hooks->user_data, key_tok);
      HudBuf rb;
      hud_buf_init(&rb, resolved_fmt, sizeof(resolved_fmt));
      hud_buf_cstr(&rb, loc ? loc : key_tok);
      hud_buf_cstr(&rb, fmt + klen);
      fmt = resolved_fmt;
    }
  }

  HudBuf ob;
  hud_buf_init(&ob, out, cap);
  const char *placeholder = strstr(fmt, "{value}");
  const size_t vlen = strlen(val_str);
  if (!placeholder) {
    hud_buf_cstr(&ob, fmt);
    hud_buf_char(&ob, ' ');
    hud_buf_nstr(&ob, val_str, vlen);
    return;
  }
  const char *cur = fmt;
  while (placeholder) {
    hud_buf_nstr(&ob, cur, (size_t)(placeholder - cur));
    hud_buf_nstr(&ob, val_str, vlen);
    cur = placeholder + 7U;
    placeholder = strstr(cur, "{value}");
  }
  hud_buf_cstr(&ob, cur);
}

static bool hud_eval_compare_value(const MtHudBinding *b,
                                   const MtVarValue *val) {
  switch (b->cmp_type) {
  case MT_VAR_BOOL: {
    const int64_t lhs = val->as_bool ? 1 : 0;
    return b->cmp_op == MT_RULE_CMP_EQ ? (lhs == b->cmp_int)
                                       : (lhs != b->cmp_int);
  }
  case MT_VAR_INT64: {
    const int64_t lhs = val->as_int64;
    const int64_t rhs = b->cmp_int;
    switch (b->cmp_op) {
    case MT_RULE_CMP_EQ:
      return lhs == rhs;
    case MT_RULE_CMP_NE:
      return lhs != rhs;
    case MT_RULE_CMP_LT:
      return lhs < rhs;
    case MT_RULE_CMP_LE:
      return lhs <= rhs;
    case MT_RULE_CMP_GT:
      return lhs > rhs;
    case MT_RULE_CMP_GE:
      return lhs >= rhs;
    }
    return false;
  }
  case MT_VAR_FLOAT: {
    const double lhs = (double)val->as_float;
    const double rhs = (double)b->cmp_float;
    switch (b->cmp_op) {
    case MT_RULE_CMP_EQ:
      return lhs == rhs;
    case MT_RULE_CMP_NE:
      return lhs != rhs;
    case MT_RULE_CMP_LT:
      return lhs < rhs;
    case MT_RULE_CMP_LE:
      return lhs <= rhs;
    case MT_RULE_CMP_GT:
      return lhs > rhs;
    case MT_RULE_CMP_GE:
      return lhs >= rhs;
    }
    return false;
  }
  case MT_VAR_STRING: {
    const bool eq = hud_str_eq((HudStrPair){val->as_string, b->cmp_string});
    return b->cmp_op == MT_RULE_CMP_EQ ? eq : !eq;
  }
  }
  return false;
}

static void hud_fill_diag(MtHudDiag *out_diag, const MtHudBinding *binding,
                          MtHudDiagKind dkind, HudTypePair types) {
  if (!out_diag)
    return;
  hud_zero_bytes(out_diag, sizeof(*out_diag));
  out_diag->widget_id = binding ? binding->widget_id : 0U;
  out_diag->var_id = binding ? binding->var_id : 0U;
  out_diag->kind = binding ? binding->kind : MT_HUD_BIND_TEXT;
  out_diag->diag_kind = dkind;
  out_diag->expected_type = types.expected;
  out_diag->actual_type = types.actual;
  HudBuf db;
  hud_buf_init(&db, out_diag->detail, sizeof(out_diag->detail));
  hud_buf_cstr(&db, "Widget #");
  hud_buf_u64(&db, out_diag->widget_id);
  switch (dkind) {
  case MT_HUD_DIAG_MISSING_VAR:
    if (binding && binding->var_id != 0U) {
      hud_buf_cstr(&db, ": missing variable #");
      hud_buf_u64(&db, binding->var_id);
    } else {
      hud_buf_cstr(&db, ": missing variable '");
      hud_buf_cstr(&db, (binding && binding->var_name[0] != '\0')
                            ? binding->var_name
                            : "?");
      hud_buf_char(&db, '\'');
    }
    break;
  case MT_HUD_DIAG_TYPE_MISMATCH:
    hud_buf_cstr(&db, ": ");
    hud_buf_cstr(&db, binding ? mt_hud_bind_kind_name(binding->kind) : "?");
    hud_buf_cstr(&db, " binding expected ");
    hud_buf_cstr(&db, hud_var_type_name(types.expected));
    hud_buf_cstr(&db, ", got ");
    hud_buf_cstr(&db, hud_var_type_name(types.actual));
    break;
  case MT_HUD_DIAG_INVALID_RANGE:
    hud_buf_cstr(&db, ": invalid bar range");
    break;
  case MT_HUD_DIAG_INVALID_BINDING:
    hud_buf_cstr(&db, ": invalid HUD binding");
    break;
  case MT_HUD_DIAG_OVERFLOW:
    hud_buf_cstr(&db, ": HUD binding overflow");
    break;
  case MT_HUD_DIAG_NONE:
    out_diag->detail[0] = '\0';
    break;
  }
}

MtResult mt_hud_eval_binding(const MtHudBinding *binding,
                             const MtVarStore *vars,
                             const MtHudEvalHooks *hooks, MtHudEvalOut *out,
                             MtHudDiag *out_diag) {
  if (!out)
    return MT_ERROR_INVALID_ARGUMENT;
  hud_zero_bytes(out, sizeof(*out));
  if (out_diag)
    hud_zero_bytes(out_diag, sizeof(*out_diag));
  if (!binding) {
    hud_fill_diag(out_diag, nullptr, MT_HUD_DIAG_INVALID_BINDING,
                  (HudTypePair){MT_VAR_BOOL, MT_VAR_BOOL});
    return MT_ERROR_INVALID_ARGUMENT;
  }
  out->widget_id = binding->widget_id;
  out->kind = binding->kind;
  if (!mt_hud_binding_valid(binding)) {
    const MtHudDiagKind dk = (binding->kind == MT_HUD_BIND_BAR &&
                              !mt_hud_bar_range_valid(binding->bar_range))
                                 ? MT_HUD_DIAG_INVALID_RANGE
                                 : MT_HUD_DIAG_INVALID_BINDING;
    hud_fill_diag(out_diag, binding, dk,
                  (HudTypePair){MT_VAR_FLOAT, MT_VAR_FLOAT});
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtVarEntry *entry = hud_lookup_var(
      vars, binding->var_id, binding->var_name, binding->owner_node_id);
  if (!entry) {
    hud_fill_diag(out_diag, binding, MT_HUD_DIAG_MISSING_VAR,
                  (HudTypePair){MT_VAR_INT64, MT_VAR_INT64});
    return MT_ERROR_INVALID_ARGUMENT;
  }
  out->resolved_var_id = entry->id;
  out->var_change_counter = entry->change_counter;

  if (binding->kind == MT_HUD_BIND_TEXT) {
    char val_buf[MT_VAR_STRING_MAX];
    hud_format_var_value(&entry->current_value, val_buf, sizeof(val_buf));
    hud_render_template(
        (HudTemplateIn){.fmt = binding->format, .val_str = val_buf}, hooks,
        out->text, sizeof(out->text));
    out->ok = true;
    return MT_SUCCESS;
  }

  if (binding->kind == MT_HUD_BIND_BAR) {
    if (entry->type != MT_VAR_INT64 && entry->type != MT_VAR_FLOAT) {
      hud_fill_diag(out_diag, binding, MT_HUD_DIAG_TYPE_MISMATCH,
                    (HudTypePair){MT_VAR_FLOAT, entry->type});
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const double raw = (entry->type == MT_VAR_INT64)
                           ? (double)entry->current_value.as_int64
                           : (double)entry->current_value.as_float;
    const double lo = (double)binding->bar_range.min_value;
    const double hi = (double)binding->bar_range.max_value;
    const double span = hi - lo;
    if (!isfinite(raw) || !isfinite(span) || span <= 0.0) {
      hud_fill_diag(out_diag, binding, MT_HUD_DIAG_INVALID_RANGE,
                    (HudTypePair){MT_VAR_FLOAT, entry->type});
      return MT_ERROR_INVALID_ARGUMENT;
    }
    double clamped = raw;
    if (clamped < lo)
      clamped = lo;
    if (clamped > hi)
      clamped = hi;
    double ratio = (clamped - lo) / span;
    if (!isfinite(ratio) || ratio < 0.0)
      ratio = 0.0;
    if (ratio > 1.0)
      ratio = 1.0;
    out->bar_min = binding->bar_range.min_value;
    out->bar_max = binding->bar_range.max_value;
    out->bar_value = (float)clamped;
    out->bar_ratio = (float)ratio;
    out->ok = true;
    return MT_SUCCESS;
  }

  /* MT_HUD_BIND_VISIBLE */
  if (binding->vis_mode == MT_HUD_VIS_BOOL) {
    if (entry->type != MT_VAR_BOOL) {
      hud_fill_diag(out_diag, binding, MT_HUD_DIAG_TYPE_MISMATCH,
                    (HudTypePair){MT_VAR_BOOL, entry->type});
      return MT_ERROR_INVALID_ARGUMENT;
    }
    out->visible = binding->invert_bool ? !entry->current_value.as_bool
                                        : entry->current_value.as_bool;
    out->ok = true;
    return MT_SUCCESS;
  }
  if (entry->type != binding->cmp_type) {
    hud_fill_diag(out_diag, binding, MT_HUD_DIAG_TYPE_MISMATCH,
                  (HudTypePair){binding->cmp_type, entry->type});
    return MT_ERROR_INVALID_ARGUMENT;
  }
  out->visible = hud_eval_compare_value(binding, &entry->current_value);
  out->ok = true;
  return MT_SUCCESS;
}

size_t mt_hud_bank_eval_all(MtHudBindBank *bank, const MtVarStore *vars,
                            const MtHudEvalHooks *hooks, MtHudApplyFn apply_fn,
                            void *apply_user_data) {
  if (!hud_bank_valid(bank))
    return 0U;
  mt_hud_bank_clear_diagnostics(bank);
  ++bank->eval_generation;
  size_t applied = 0U;
  for (size_t i = 0U; i < bank->count; ++i) {
    MtHudEvalOut eval;
    MtHudDiag diag;
    if (mt_hud_eval_binding(&bank->items[i], vars, hooks, &eval, &diag) ==
        MT_SUCCESS) {
      if (apply_fn)
        apply_fn(&eval, apply_user_data);
      ++applied;
    } else {
      hud_push_diag(bank, &diag);
    }
  }
  return applied;
}

MtResult mt_hud_format_binding(const MtHudBinding *binding, MtHudTextOut out) {
  if (!binding || !mt_hud_binding_valid(binding))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!out.buf && out.cap > 0U)
    return MT_ERROR_INVALID_ARGUMENT;
  char tmp[384];
  HudBuf tb;
  hud_buf_init(&tb, tmp, sizeof(tmp));
  hud_buf_cstr(&tb, "bind=");
  hud_buf_u64(&tb, binding->widget_id);
  hud_buf_char(&tb, '|');
  hud_buf_cstr(&tb, mt_hud_bind_kind_name(binding->kind));
  hud_buf_char(&tb, '|');
  hud_buf_u64(&tb, binding->var_id);
  hud_buf_char(&tb, '|');
  hud_buf_cstr(&tb, binding->var_name);
  hud_buf_char(&tb, '|');
  hud_buf_u64(&tb, binding->owner_node_id);
  hud_buf_char(&tb, '|');
  if (binding->kind == MT_HUD_BIND_TEXT) {
    hud_buf_cstr(&tb, binding->format);
  } else if (binding->kind == MT_HUD_BIND_BAR) {
    hud_buf_f32_compact(&tb, binding->bar_range.min_value);
    hud_buf_char(&tb, '|');
    hud_buf_f32_compact(&tb, binding->bar_range.max_value);
  } else if (binding->vis_mode == MT_HUD_VIS_BOOL) {
    hud_buf_cstr(&tb, "bool|");
    hud_buf_char(&tb, binding->invert_bool ? '1' : '0');
  } else {
    hud_buf_cstr(&tb, "cmp|");
    hud_buf_cstr(&tb, hud_var_type_name(binding->cmp_type));
    hud_buf_char(&tb, '|');
    hud_buf_cstr(&tb, hud_cmp_op_text(binding->cmp_op));
    hud_buf_char(&tb, '|');
    if (binding->cmp_type == MT_VAR_BOOL)
      hud_buf_cstr(&tb, binding->cmp_int != 0 ? "true" : "false");
    else if (binding->cmp_type == MT_VAR_INT64)
      hud_buf_i64(&tb, binding->cmp_int);
    else if (binding->cmp_type == MT_VAR_FLOAT)
      hud_buf_f32_compact(&tb, binding->cmp_float);
    else
      hud_buf_cstr(&tb, binding->cmp_string);
  }
  if (tb.overflow)
    return MT_ERROR_OUT_OF_MEMORY;
  if (out.out_len)
    *out.out_len = tb.len;
  if (out.cap <= tb.len)
    return MT_ERROR_OUT_OF_MEMORY;
  hud_copy_bytes(out.buf, tb.len + 1U, tmp);
  return MT_SUCCESS;
}

static bool hud_next_tok(HudCursor *cur, char *dst, size_t cap, bool last) {
  if (!cur || !cur->ok || !cur->cursor || !dst || cap == 0U)
    return false;
  const char *s = cur->cursor;
  const char *end = last ? strpbrk(s, "\r\n") : strchr(s, '|');
  if (!end) {
    if (!last) {
      cur->ok = false;
      return false;
    }
    end = s + strlen(s);
  }
  const char *pipe = strchr(s, '|');
  if (last && pipe && pipe < end) {
    cur->ok = false;
    return false;
  }
  const size_t n = (size_t)(end - s);
  if (n >= cap) {
    cur->ok = false;
    return false;
  }
  hud_copy_bytes(dst, n, s);
  dst[n] = '\0';
  cur->cursor = last ? end : end + 1U;
  return true;
}

static bool hud_parse_u64(const char *s, uint64_t *out) {
  if (!s || s[0] < '0' || s[0] > '9' || !out)
    return false;
  errno = 0;
  char *end = nullptr;
  const unsigned long long v = strtoull(s, &end, 10);
  if (errno != 0 || !end || *end != '\0')
    return false;
  *out = (uint64_t)v;
  return true;
}

static bool hud_parse_i64(const char *s, int64_t *out) {
  if (!s || !s[0] || !out)
    return false;
  if (s[0] != '-' && (s[0] < '0' || s[0] > '9'))
    return false;
  errno = 0;
  char *end = nullptr;
  const long long v = strtoll(s, &end, 10);
  if (errno != 0 || !end || *end != '\0')
    return false;
  *out = (int64_t)v;
  return true;
}

static bool hud_parse_f32(const char *s, float *out) {
  if (!s || !s[0] || !out)
    return false;
  if (s[0] == ' ' || s[0] == '\t')
    return false;
  errno = 0;
  char *end = nullptr;
  const float v = strtof(s, &end);
  if (errno != 0 || !end || *end != '\0' || !isfinite(v))
    return false;
  *out = v;
  return true;
}

MtResult mt_hud_parse_binding(const char *line, MtHudBinding *out) {
  if (!line || !out || strncmp(line, "bind=", 5U) != 0)
    return MT_ERROR_INVALID_ARGUMENT;
  HudCursor cur = {.cursor = line + 5U, .ok = true};
  char tok[128];
  MtHudBinding tmp;
  hud_zero_bytes(&tmp, sizeof(tmp));

  uint64_t wid = 0U;
  if (!hud_next_tok(&cur, tok, sizeof(tok), false) ||
      !hud_parse_u64(tok, &wid) || wid == 0U || wid > UINT32_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  tmp.widget_id = (uint32_t)wid;

  char kind_tok[32];
  if (!hud_next_tok(&cur, kind_tok, sizeof(kind_tok), false))
    return MT_ERROR_INVALID_ARGUMENT;
  if (hud_str_eq((HudStrPair){kind_tok, "text"}))
    tmp.kind = MT_HUD_BIND_TEXT;
  else if (hud_str_eq((HudStrPair){kind_tok, "bar"}))
    tmp.kind = MT_HUD_BIND_BAR;
  else if (hud_str_eq((HudStrPair){kind_tok, "visible"}))
    tmp.kind = MT_HUD_BIND_VISIBLE;
  else
    return MT_ERROR_INVALID_ARGUMENT;

  if (!hud_next_tok(&cur, tok, sizeof(tok), false) ||
      !hud_parse_u64(tok, &tmp.var_id))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!hud_next_tok(&cur, tmp.var_name, sizeof(tmp.var_name), false))
    return MT_ERROR_INVALID_ARGUMENT;
  if (!hud_next_tok(&cur, tok, sizeof(tok), false) ||
      !hud_parse_u64(tok, &tmp.owner_node_id))
    return MT_ERROR_INVALID_ARGUMENT;

  if (tmp.kind == MT_HUD_BIND_TEXT) {
    if (!hud_next_tok(&cur, tmp.format, sizeof(tmp.format), true))
      return MT_ERROR_INVALID_ARGUMENT;
  } else if (tmp.kind == MT_HUD_BIND_BAR) {
    if (!hud_next_tok(&cur, tok, sizeof(tok), false) ||
        !hud_parse_f32(tok, &tmp.bar_range.min_value))
      return MT_ERROR_INVALID_ARGUMENT;
    if (!hud_next_tok(&cur, tok, sizeof(tok), true) ||
        !hud_parse_f32(tok, &tmp.bar_range.max_value))
      return MT_ERROR_INVALID_ARGUMENT;
  } else {
    char mode_tok[16];
    if (!hud_next_tok(&cur, mode_tok, sizeof(mode_tok), false))
      return MT_ERROR_INVALID_ARGUMENT;
    if (hud_str_eq((HudStrPair){mode_tok, "bool"})) {
      tmp.vis_mode = MT_HUD_VIS_BOOL;
      if (!hud_next_tok(&cur, tok, sizeof(tok), true))
        return MT_ERROR_INVALID_ARGUMENT;
      if (hud_str_eq((HudStrPair){tok, "0"}))
        tmp.invert_bool = false;
      else if (hud_str_eq((HudStrPair){tok, "1"}))
        tmp.invert_bool = true;
      else
        return MT_ERROR_INVALID_ARGUMENT;
    } else if (hud_str_eq((HudStrPair){mode_tok, "cmp"})) {
      tmp.vis_mode = MT_HUD_VIS_COMPARE;
      char type_tok[16];
      char op_tok[16];
      char lit_tok[MT_HUD_STRING_ARG_MAX];
      if (!hud_next_tok(&cur, type_tok, sizeof(type_tok), false) ||
          !hud_parse_var_type(type_tok, &tmp.cmp_type) ||
          !hud_next_tok(&cur, op_tok, sizeof(op_tok), false) ||
          !hud_parse_cmp_op(op_tok, &tmp.cmp_op) ||
          !hud_next_tok(&cur, lit_tok, sizeof(lit_tok), true))
        return MT_ERROR_INVALID_ARGUMENT;
      if (tmp.cmp_type == MT_VAR_BOOL) {
        if (hud_str_eq((HudStrPair){lit_tok, "true"}))
          tmp.cmp_int = 1;
        else if (hud_str_eq((HudStrPair){lit_tok, "false"}))
          tmp.cmp_int = 0;
        else
          return MT_ERROR_INVALID_ARGUMENT;
      } else if (tmp.cmp_type == MT_VAR_INT64) {
        if (!hud_parse_i64(lit_tok, &tmp.cmp_int))
          return MT_ERROR_INVALID_ARGUMENT;
      } else if (tmp.cmp_type == MT_VAR_FLOAT) {
        if (!hud_parse_f32(lit_tok, &tmp.cmp_float))
          return MT_ERROR_INVALID_ARGUMENT;
      } else {
        hud_copy_cstr(tmp.cmp_string, sizeof(tmp.cmp_string), lit_tok);
      }
    } else {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }

  if (!mt_hud_binding_valid(&tmp))
    return MT_ERROR_INVALID_ARGUMENT;
  *out = hud_canonicalize_binding(&tmp);
  return MT_SUCCESS;
}

uint64_t mt_hud_bank_hash(const MtHudBindBank *bank, uint64_t seed) {
  if (!hud_bank_valid(bank))
    return seed;
  uint64_t h = seed;
  hud_fnv_u64(&h, (uint64_t)bank->count);
  for (size_t i = 0U; i < bank->count; ++i) {
    const MtHudBinding *b = &bank->items[i];
    hud_fnv_u32(&h, b->widget_id);
    hud_fnv_u32(&h, (uint32_t)b->kind);
    hud_fnv_u64(&h, b->var_id);
    hud_fnv_u64(&h, b->owner_node_id);
    hud_fnv_cstr(&h, b->var_name);
    if (b->kind == MT_HUD_BIND_TEXT) {
      hud_fnv_cstr(&h, b->format);
    } else if (b->kind == MT_HUD_BIND_BAR) {
      hud_fnv_f32(&h, b->bar_range.min_value);
      hud_fnv_f32(&h, b->bar_range.max_value);
    } else {
      hud_fnv_u32(&h, (uint32_t)b->vis_mode);
      if (b->vis_mode == MT_HUD_VIS_BOOL) {
        hud_fnv_u32(&h, b->invert_bool ? 1U : 0U);
      } else {
        hud_fnv_u32(&h, (uint32_t)b->cmp_type);
        hud_fnv_u32(&h, (uint32_t)b->cmp_op);
        if (b->cmp_type == MT_VAR_FLOAT)
          hud_fnv_f32(&h, b->cmp_float);
        else if (b->cmp_type == MT_VAR_STRING)
          hud_fnv_cstr(&h, b->cmp_string);
        else
          hud_fnv_u64(&h, (uint64_t)b->cmp_int);
      }
    }
  }
  return h;
}
