#include <mathot/editor_assets.h>

enum : uint64_t {
  AM_FNV_OFFSET = 14695981039346656037ULL,
  AM_FNV_PRIME = 1099511628211ULL
};

typedef struct {
  const char *data;
  size_t len;
} AmSlice;

typedef struct {
  const char *lhs;
  const char *rhs;
} AmStrPair;

typedef struct {
  char *buf;
  size_t cap;
  size_t len;
} AmOutBuf;

static void am_set_status(MtAssetMetaStatus *out, MtAssetMetaStatus st) {
  if (out)
    *out = st;
}

static size_t am_cstr_len(const char *s, size_t limit) {
  if (!s)
    return limit;
  size_t n = 0U;
  while (n < limit && s[n] != '\0')
    ++n;
  return n;
}

static bool am_cstr_eq(AmStrPair pair) {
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

static bool am_slice_eq_cstr(AmSlice slice, const char *lit) {
  if (!slice.data || !lit)
    return false;
  size_t i = 0U;
  while (i < slice.len && lit[i] != '\0') {
    if (slice.data[i] != lit[i])
      return false;
    ++i;
  }
  return i == slice.len && lit[i] == '\0';
}

static bool am_parse_u64_strict(AmSlice slice, uint64_t *out) {
  if (!slice.data || slice.len == 0U || slice.len > 20U || !out)
    return false;
  if (slice.len > 1U && slice.data[0] == '0')
    return false;
  uint64_t val = 0U;
  for (size_t i = 0U; i < slice.len; ++i) {
    const char ch = slice.data[i];
    if (ch < '0' || ch > '9')
      return false;
    const uint64_t d = (uint64_t)(unsigned char)(ch - '0');
    if (val > (UINT64_MAX - d) / 10ULL)
      return false;
    val = val * 10ULL + d;
  }
  *out = val;
  return true;
}

static bool am_out_char(AmOutBuf *out, char ch) {
  if (!out || !out->buf || out->len + 1U >= out->cap)
    return false;
  out->buf[out->len++] = ch;
  out->buf[out->len] = '\0';
  return true;
}

static bool am_out_str(AmOutBuf *out, const char *s) {
  if (!out || !s)
    return false;
  for (size_t i = 0U; s[i] != '\0'; ++i) {
    if (!am_out_char(out, s[i]))
      return false;
  }
  return true;
}

static bool am_out_u64(AmOutBuf *out, uint64_t val) {
  char digits[24];
  size_t n = 0U;
  do {
    digits[n++] = (char)('0' + (val % 10ULL));
    val /= 10ULL;
  } while (val > 0ULL && n < sizeof digits);
  while (n > 0U) {
    if (!am_out_char(out, digits[--n]))
      return false;
  }
  return true;
}

static void am_fnv_byte(uint64_t *h, uint8_t b) {
  *h ^= (uint64_t)b;
  *h *= AM_FNV_PRIME;
}

static void am_fnv_u32(uint64_t *h, uint32_t v) {
  for (unsigned i = 0U; i < 4U; ++i)
    am_fnv_byte(h, (uint8_t)((v >> (i * 8U)) & 0xFFU));
}

MtAssetImportMeta mt_asset_import_meta_legacy(void) {
  return (MtAssetImportMeta){
      .profile = MT_ASSET_PROFILE_LEGACY,
      .color_space = MT_ASSET_COLOR_SRGB,
      .alpha_mode = MT_ASSET_ALPHA_STRAIGHT,
      .mip_mode = MT_ASSET_MIPS_OFF,
      .has_explicit = false,
  };
}

MtAssetImportMeta mt_asset_import_meta_for_profile(MtAssetProfile profile) {
  switch (profile) {
  case MT_ASSET_PROFILE_SMOOTH_2D:
    return (MtAssetImportMeta){
        .profile = MT_ASSET_PROFILE_SMOOTH_2D,
        .color_space = MT_ASSET_COLOR_SRGB,
        .alpha_mode = MT_ASSET_ALPHA_STRAIGHT,
        .mip_mode = MT_ASSET_MIPS_ON,
        .has_explicit = true,
    };
  case MT_ASSET_PROFILE_PIXEL_ART:
    return (MtAssetImportMeta){
        .profile = MT_ASSET_PROFILE_PIXEL_ART,
        .color_space = MT_ASSET_COLOR_SRGB,
        .alpha_mode = MT_ASSET_ALPHA_STRAIGHT,
        .mip_mode = MT_ASSET_MIPS_OFF,
        .has_explicit = true,
    };
  case MT_ASSET_PROFILE_LEGACY:
    return (MtAssetImportMeta){
        .profile = MT_ASSET_PROFILE_LEGACY,
        .color_space = MT_ASSET_COLOR_SRGB,
        .alpha_mode = MT_ASSET_ALPHA_STRAIGHT,
        .mip_mode = MT_ASSET_MIPS_OFF,
        .has_explicit = true,
    };
  default:
    return mt_asset_import_meta_legacy();
  }
}

MtAssetImportMeta mt_asset_import_meta_default_import(void) {
  return mt_asset_import_meta_for_profile(MT_ASSET_PROFILE_SMOOTH_2D);
}

MtResult mt_asset_import_meta_validate(const MtAssetImportMeta *meta,
                                       MtAssetMetaStatus *out_status) {
  if (!meta) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_ARG);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!mt_asset_profile_name(meta->profile)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_PROFILE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!mt_asset_color_space_name(meta->color_space)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_COLOR_SPACE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!mt_asset_alpha_mode_name(meta->alpha_mode)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_ALPHA_MODE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!mt_asset_mip_mode_name(meta->mip_mode)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_MIP_MODE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  am_set_status(out_status, MT_ASSET_META_OK);
  return MT_SUCCESS;
}

const char *mt_asset_profile_name(MtAssetProfile profile) {
  switch (profile) {
  case MT_ASSET_PROFILE_LEGACY:
    return "legacy";
  case MT_ASSET_PROFILE_SMOOTH_2D:
    return "smooth_2d";
  case MT_ASSET_PROFILE_PIXEL_ART:
    return "pixel_art";
  default:
    return nullptr;
  }
}

const char *mt_asset_color_space_name(MtAssetColorSpace color_space) {
  switch (color_space) {
  case MT_ASSET_COLOR_SRGB:
    return "srgb";
  case MT_ASSET_COLOR_LINEAR:
    return "linear";
  default:
    return nullptr;
  }
}

const char *mt_asset_alpha_mode_name(MtAssetAlphaMode alpha_mode) {
  switch (alpha_mode) {
  case MT_ASSET_ALPHA_STRAIGHT:
    return "straight";
  case MT_ASSET_ALPHA_PREMULTIPLIED:
    return "premultiplied";
  default:
    return nullptr;
  }
}

const char *mt_asset_mip_mode_name(MtAssetMipMode mip_mode) {
  switch (mip_mode) {
  case MT_ASSET_MIPS_OFF:
    return "off";
  case MT_ASSET_MIPS_ON:
    return "on";
  default:
    return nullptr;
  }
}

bool mt_asset_profile_parse(const char *text, MtAssetProfile *out) {
  if (!text || !out)
    return false;
  if (am_cstr_eq((AmStrPair){text, "legacy"})) {
    *out = MT_ASSET_PROFILE_LEGACY;
    return true;
  }
  if (am_cstr_eq((AmStrPair){text, "smooth_2d"})) {
    *out = MT_ASSET_PROFILE_SMOOTH_2D;
    return true;
  }
  if (am_cstr_eq((AmStrPair){text, "pixel_art"})) {
    *out = MT_ASSET_PROFILE_PIXEL_ART;
    return true;
  }
  return false;
}

bool mt_asset_color_space_parse(const char *text, MtAssetColorSpace *out) {
  if (!text || !out)
    return false;
  if (am_cstr_eq((AmStrPair){text, "srgb"})) {
    *out = MT_ASSET_COLOR_SRGB;
    return true;
  }
  if (am_cstr_eq((AmStrPair){text, "linear"})) {
    *out = MT_ASSET_COLOR_LINEAR;
    return true;
  }
  return false;
}

bool mt_asset_alpha_mode_parse(const char *text, MtAssetAlphaMode *out) {
  if (!text || !out)
    return false;
  if (am_cstr_eq((AmStrPair){text, "straight"})) {
    *out = MT_ASSET_ALPHA_STRAIGHT;
    return true;
  }
  if (am_cstr_eq((AmStrPair){text, "premultiplied"})) {
    *out = MT_ASSET_ALPHA_PREMULTIPLIED;
    return true;
  }
  return false;
}

bool mt_asset_mip_mode_parse(const char *text, MtAssetMipMode *out) {
  if (!text || !out)
    return false;
  if (am_cstr_eq((AmStrPair){text, "off"})) {
    *out = MT_ASSET_MIPS_OFF;
    return true;
  }
  if (am_cstr_eq((AmStrPair){text, "on"})) {
    *out = MT_ASSET_MIPS_ON;
    return true;
  }
  return false;
}

MtResult mt_asset_import_format_line(uint64_t asset_id,
                                     const MtAssetImportMeta *meta,
                                     MtAssetTextOut out,
                                     MtAssetMetaStatus *out_status) {
  if (asset_id == 0ULL || !out.buf || out.cap == 0U) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_ARG);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtResult valid = mt_asset_import_meta_validate(meta, out_status);
  if (valid != MT_SUCCESS)
    return valid;
  char tmp[MT_ASSET_META_LINE_MAX];
  tmp[0] = '\0';
  AmOutBuf ob = {.buf = tmp, .cap = sizeof tmp, .len = 0U};
  const char *p_name = mt_asset_profile_name(meta->profile);
  const char *c_name = mt_asset_color_space_name(meta->color_space);
  const char *a_name = mt_asset_alpha_mode_name(meta->alpha_mode);
  const char *m_name = mt_asset_mip_mode_name(meta->mip_mode);
  if (!am_out_str(&ob, "import=") || !am_out_u64(&ob, asset_id) ||
      !am_out_char(&ob, '|') || !am_out_str(&ob, p_name) ||
      !am_out_char(&ob, '|') || !am_out_str(&ob, c_name) ||
      !am_out_char(&ob, '|') || !am_out_str(&ob, a_name) ||
      !am_out_char(&ob, '|') || !am_out_str(&ob, m_name)) {
    am_set_status(out_status, MT_ASSET_META_ERR_BUFFER_TOO_SMALL);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (ob.len + 1U > out.cap) {
    am_set_status(out_status, MT_ASSET_META_ERR_BUFFER_TOO_SMALL);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0U; i <= ob.len; ++i)
    out.buf[i] = tmp[i];
  if (out.out_len)
    *out.out_len = ob.len;
  am_set_status(out_status, MT_ASSET_META_OK);
  return MT_SUCCESS;
}

static bool am_split_5_pipes(const char *body, size_t len, AmSlice parts[5]) {
  size_t field = 0U;
  size_t start = 0U;
  for (size_t i = 0U; i <= len; ++i) {
    if (i < len) {
      const unsigned char ch = (unsigned char)body[i];
      if (ch < 32U || ch == 127U)
        return false;
    }
    if (i == len || body[i] == '|') {
      if (field >= 5U)
        return false;
      parts[field++] = (AmSlice){.data = body + start, .len = i - start};
      start = i + 1U;
    }
  }
  return field == 5U;
}

static bool am_parse_profile_slice(AmSlice s, MtAssetProfile *out) {
  if (am_slice_eq_cstr(s, "legacy")) {
    *out = MT_ASSET_PROFILE_LEGACY;
    return true;
  }
  if (am_slice_eq_cstr(s, "smooth_2d")) {
    *out = MT_ASSET_PROFILE_SMOOTH_2D;
    return true;
  }
  if (am_slice_eq_cstr(s, "pixel_art")) {
    *out = MT_ASSET_PROFILE_PIXEL_ART;
    return true;
  }
  return false;
}

static bool am_parse_color_slice(AmSlice s, MtAssetColorSpace *out) {
  if (am_slice_eq_cstr(s, "srgb")) {
    *out = MT_ASSET_COLOR_SRGB;
    return true;
  }
  if (am_slice_eq_cstr(s, "linear")) {
    *out = MT_ASSET_COLOR_LINEAR;
    return true;
  }
  return false;
}

static bool am_parse_alpha_slice(AmSlice s, MtAssetAlphaMode *out) {
  if (am_slice_eq_cstr(s, "straight")) {
    *out = MT_ASSET_ALPHA_STRAIGHT;
    return true;
  }
  if (am_slice_eq_cstr(s, "premultiplied")) {
    *out = MT_ASSET_ALPHA_PREMULTIPLIED;
    return true;
  }
  return false;
}

static bool am_parse_mip_slice(AmSlice s, MtAssetMipMode *out) {
  if (am_slice_eq_cstr(s, "off")) {
    *out = MT_ASSET_MIPS_OFF;
    return true;
  }
  if (am_slice_eq_cstr(s, "on")) {
    *out = MT_ASSET_MIPS_ON;
    return true;
  }
  return false;
}

MtResult mt_asset_import_parse_line(const char *line, uint64_t *out_asset_id,
                                    MtAssetImportMeta *out_meta,
                                    MtAssetMetaStatus *out_status) {
  if (!line || !out_asset_id || !out_meta) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_ARG);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t len = am_cstr_len(line, MT_ASSET_META_LINE_MAX);
  if (len == MT_ASSET_META_LINE_MAX || len <= 7U ||
      !am_slice_eq_cstr((AmSlice){line, 7U}, "import=")) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_FORMAT);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  AmSlice parts[5];
  if (!am_split_5_pipes(line + 7U, len - 7U, parts)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_FORMAT);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  uint64_t aid = 0ULL;
  if (!am_parse_u64_strict(parts[0], &aid) || aid == 0ULL) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_FORMAT);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtAssetImportMeta parsed = {.has_explicit = true};
  if (!am_parse_profile_slice(parts[1], &parsed.profile)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_PROFILE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!am_parse_color_slice(parts[2], &parsed.color_space)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_COLOR_SPACE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!am_parse_alpha_slice(parts[3], &parsed.alpha_mode)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_ALPHA_MODE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!am_parse_mip_slice(parts[4], &parsed.mip_mode)) {
    am_set_status(out_status, MT_ASSET_META_ERR_INVALID_MIP_MODE);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_asset_id = aid;
  *out_meta = parsed;
  am_set_status(out_status, MT_ASSET_META_OK);
  return MT_SUCCESS;
}

bool mt_asset_import_meta_equal(MtAssetImportMetaPair pair) {
  if (!pair.lhs || !pair.rhs)
    return false;
  return pair.lhs->profile == pair.rhs->profile &&
         pair.lhs->color_space == pair.rhs->color_space &&
         pair.lhs->alpha_mode == pair.rhs->alpha_mode &&
         pair.lhs->mip_mode == pair.rhs->mip_mode &&
         pair.lhs->has_explicit == pair.rhs->has_explicit;
}

uint64_t mt_asset_import_meta_hash(const MtAssetImportMeta *meta,
                                   uint64_t seed) {
  uint64_t h = seed != 0ULL ? seed : AM_FNV_OFFSET;
  if (!meta)
    return h;
  am_fnv_u32(&h, (uint32_t)meta->profile);
  am_fnv_u32(&h, (uint32_t)meta->color_space);
  am_fnv_u32(&h, (uint32_t)meta->alpha_mode);
  am_fnv_u32(&h, (uint32_t)meta->mip_mode);
  am_fnv_byte(&h, meta->has_explicit ? 1U : 0U);
  return h;
}
