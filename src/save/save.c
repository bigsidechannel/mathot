#include <mathot/save.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

enum { MT_SAVE_MAX_BYTES = 16 * 1024 * 1024, MT_SAVE_MAX_VERSION = 1000000U };

typedef struct {
  char *key;
  MtSaveType type;
  int64_t integer;
  double number;
  bool boolean;
  char *string;
} SaveEntry;

struct MtSave {
  SaveEntry *entries;
  size_t count;
  size_t capacity;
  uint32_t version;
};

static char *dup_str(const char *src) {
  const size_t len = strlen(src);
  char *copy = calloc(len + 1, 1);
  if (copy == NULL)
    return NULL;
  for (size_t i = 0; i < len; ++i)
    copy[i] = src[i];
  return copy;
}

static bool key_valid(const char *key) {
  if (key == NULL || key[0] == '\0')
    return false;
  size_t len = 0;
  for (const char *p = key; *p != '\0'; ++p) {
    const unsigned char c = (unsigned char)*p;
    const bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                    (c >= '0' && c <= '9') || c == '_' || c == '.' || c == '-';
    if (!ok || ++len > 255)
      return false;
  }
  return true;
}

static SaveEntry *find_entry(MtSave *save, const char *key) {
  for (size_t i = 0; i < save->count; ++i) {
    if (strcmp(save->entries[i].key, key) == 0)
      return &save->entries[i];
  }
  return NULL;
}

static const SaveEntry *find_entry_const(const MtSave *save, const char *key) {
  for (size_t i = 0; i < save->count; ++i) {
    if (strcmp(save->entries[i].key, key) == 0)
      return &save->entries[i];
  }
  return NULL;
}

static MtResult ensure_entry(MtSave *save, const char *key, SaveEntry **out) {
  if (save == NULL || !key_valid(key))
    return MT_ERROR_INVALID_ARGUMENT;
  SaveEntry *existing = find_entry(save, key);
  if (existing != NULL) {
    *out = existing;
    return MT_SUCCESS;
  }
  if (save->count == save->capacity) {
    const size_t next_cap = save->capacity == 0 ? 16 : save->capacity * 2;
    if (next_cap < save->capacity || next_cap > SIZE_MAX / sizeof(SaveEntry))
      return MT_ERROR_OUT_OF_MEMORY;
    SaveEntry *grown = realloc(save->entries, next_cap * sizeof(SaveEntry));
    if (grown == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
    save->entries = grown;
    save->capacity = next_cap;
  }
  char *key_copy = dup_str(key);
  if (key_copy == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  SaveEntry *slot = &save->entries[save->count++];
  *slot = (SaveEntry){.key = key_copy};
  *out = slot;
  return MT_SUCCESS;
}

MtResult mt_save_create(MtSave **out) {
  if (out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  MtSave *save = calloc(1, sizeof(*save));
  if (save == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  save->version = 1U;
  *out = save;
  return MT_SUCCESS;
}

uint32_t mt_save_version(const MtSave *save) {
  return save != NULL ? save->version : 0U;
}

MtResult mt_save_remove(MtSave *save, const char *key) {
  if (save == NULL || !key_valid(key))
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0; i < save->count; ++i) {
    if (strcmp(save->entries[i].key, key) == 0) {
      free(save->entries[i].key);
      free(save->entries[i].string);
      for (size_t k = i; k + 1U < save->count; ++k)
        save->entries[k] = save->entries[k + 1U];
      save->count--;
      return MT_SUCCESS;
    }
  }
  return MT_ERROR_INVALID_ARGUMENT;
}

void mt_save_destroy(MtSave *save) {
  if (save == NULL)
    return;
  for (size_t i = 0; i < save->count; ++i) {
    free(save->entries[i].key);
    free(save->entries[i].string);
  }
  free(save->entries);
  free(save);
}

size_t mt_save_count(const MtSave *save) { return save ? save->count : 0; }

MtResult mt_save_set(MtSave *save, const char *key, MtSaveValue value) {
  if (value.type == MT_SAVE_NUMBER && !isfinite(value.number))
    return MT_ERROR_INVALID_ARGUMENT;
  if (value.type == MT_SAVE_STRING && value.string == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  if (value.type != MT_SAVE_INT && value.type != MT_SAVE_NUMBER &&
      value.type != MT_SAVE_BOOL && value.type != MT_SAVE_STRING)
    return MT_ERROR_INVALID_ARGUMENT;

  char *str_copy = NULL;
  if (value.type == MT_SAVE_STRING) {
    str_copy = dup_str(value.string);
    if (str_copy == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
  }

  SaveEntry *entry = NULL;
  const MtResult res = ensure_entry(save, key, &entry);
  if (res != MT_SUCCESS) {
    free(str_copy);
    return res;
  }
  free(entry->string);
  entry->string = str_copy;
  entry->type = value.type;
  entry->integer = value.integer;
  entry->number = value.number;
  entry->boolean = value.boolean;
  return MT_SUCCESS;
}

MtResult mt_save_get_int(const MtSave *save, const char *key, int64_t *out) {
  if (save == NULL || key == NULL || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  const SaveEntry *entry = find_entry_const(save, key);
  if (entry == NULL || entry->type != MT_SAVE_INT)
    return MT_ERROR_INVALID_ARGUMENT;
  *out = entry->integer;
  return MT_SUCCESS;
}

MtResult mt_save_get_number(const MtSave *save, const char *key, double *out) {
  if (save == NULL || key == NULL || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  const SaveEntry *entry = find_entry_const(save, key);
  if (entry == NULL || entry->type != MT_SAVE_NUMBER)
    return MT_ERROR_INVALID_ARGUMENT;
  *out = entry->number;
  return MT_SUCCESS;
}

MtResult mt_save_get_bool(const MtSave *save, const char *key, bool *out) {
  if (save == NULL || key == NULL || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  const SaveEntry *entry = find_entry_const(save, key);
  if (entry == NULL || entry->type != MT_SAVE_BOOL)
    return MT_ERROR_INVALID_ARGUMENT;
  *out = entry->boolean;
  return MT_SUCCESS;
}

MtResult mt_save_get_string(const MtSave *save, const char *key,
                            const char **out) {
  if (save == NULL || key == NULL || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  const SaveEntry *entry = find_entry_const(save, key);
  if (entry == NULL || entry->type != MT_SAVE_STRING)
    return MT_ERROR_INVALID_ARGUMENT;
  *out = entry->string;
  return MT_SUCCESS;
}

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} StrBuf;

static MtResult buf_append_char(StrBuf *buf, char ch) {
  if (buf->len + 2 > buf->cap) {
    const size_t next_cap = buf->cap == 0 ? 256 : buf->cap * 2;
    if (next_cap < buf->cap)
      return MT_ERROR_OUT_OF_MEMORY;
    char *grown = realloc(buf->data, next_cap);
    if (grown == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
    buf->data = grown;
    buf->cap = next_cap;
  }
  buf->data[buf->len++] = ch;
  buf->data[buf->len] = '\0';
  return MT_SUCCESS;
}

static MtResult buf_append_str(StrBuf *buf, const char *text) {
  for (const char *p = text; *p != '\0'; ++p) {
    const MtResult res = buf_append_char(buf, *p);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static MtResult buf_append_hex64(StrBuf *buf, uint64_t value) {
  static const char digits[] = "0123456789abcdef";
  for (int shift = 60; shift >= 0; shift -= 4) {
    const unsigned nibble = (unsigned)((value >> (unsigned)shift) & 0xfU);
    const MtResult res = buf_append_char(buf, digits[nibble]);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static MtResult buf_append_i64(StrBuf *buf, int64_t value) {
  uint64_t mag = 0;
  if (value < 0) {
    const MtResult res = buf_append_char(buf, '-');
    if (res != MT_SUCCESS)
      return res;
    mag = (uint64_t)(-(value + 1)) + 1ULL;
  } else {
    mag = (uint64_t)value;
  }
  char rev[32];
  size_t n = 0;
  do {
    rev[n++] = (char)('0' + (mag % 10ULL));
    mag /= 10ULL;
  } while (mag > 0);
  while (n > 0) {
    const MtResult res = buf_append_char(buf, rev[--n]);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static uint64_t double_to_bits(double value) {
  const union {
    double d;
    uint64_t u;
  } conv = {.d = value};
  return conv.u;
}

static double bits_to_double(uint64_t bits) {
  const union {
    uint64_t u;
    double d;
  } conv = {.u = bits};
  return conv.d;
}

static uint64_t fnv1a_64(const char *data, size_t len) {
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < len; ++i) {
    hash ^= (uint64_t)(unsigned char)data[i];
    hash *= 1099511628211ULL;
  }
  return hash;
}

static MtResult serialize_body(const MtSave *save, StrBuf *body) {
  for (size_t i = 0; i < save->count; ++i) {
    const SaveEntry *e = &save->entries[i];
    const char *tag = e->type == MT_SAVE_INT      ? "i "
                      : e->type == MT_SAVE_NUMBER ? "f "
                      : e->type == MT_SAVE_BOOL   ? "b "
                                                  : "s ";
    MtResult res = buf_append_str(body, tag);
    if (res == MT_SUCCESS)
      res = buf_append_str(body, e->key);
    if (res == MT_SUCCESS)
      res = buf_append_char(body, '=');
    if (res != MT_SUCCESS)
      return res;

    if (e->type == MT_SAVE_INT) {
      res = buf_append_i64(body, e->integer);
    } else if (e->type == MT_SAVE_NUMBER) {
      res = buf_append_hex64(body, double_to_bits(e->number));
    } else if (e->type == MT_SAVE_BOOL) {
      res = buf_append_str(body, e->boolean ? "true" : "false");
    } else {
      for (const char *p = e->string; *p != '\0'; ++p) {
        if (*p == '\\')
          res = buf_append_str(body, "\\\\");
        else if (*p == '\n')
          res = buf_append_str(body, "\\n");
        else if (*p == '\r')
          res = buf_append_str(body, "\\r");
        else
          res = buf_append_char(body, *p);
        if (res != MT_SUCCESS)
          return res;
      }
    }
    if (res == MT_SUCCESS)
      res = buf_append_char(body, '\n');
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static MtResult buf_append_u32(StrBuf *buf, uint32_t value) {
  char rev[16];
  size_t n = 0;
  do {
    rev[n++] = (char)('0' + (value % 10U));
    value /= 10U;
  } while (value > 0U);
  while (n > 0U) {
    const MtResult res = buf_append_char(buf, rev[--n]);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static bool write_atomic_file(const char *path, size_t len, const char *data) {
  const size_t plen = strlen(path);
  if (plen > SIZE_MAX - 5U)
    return false;
  char *tmp = malloc(plen + 5U);
  if (tmp == NULL)
    return false;
  for (size_t i = 0U; i < plen; ++i)
    tmp[i] = path[i];
  static const char suffix[5] = ".tmp";
  for (size_t i = 0U; i < 5U; ++i)
    tmp[plen + i] = suffix[i];

  FILE *fp = fopen(tmp, "wb");
  if (fp == NULL) {
    free(tmp);
    return false;
  }
  const bool written =
      (len == 0U || fwrite(data, 1, len, fp) == len) && fflush(fp) == 0;
  const int closed = fclose(fp);
  if (!written || closed != 0) {
    (void)remove(tmp);
    free(tmp);
    return false;
  }
#ifdef _WIN32
  const bool moved = MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING) != 0;
#else
  const bool moved = rename(tmp, path) == 0;
#endif
  if (!moved)
    (void)remove(tmp);
  free(tmp);
  return moved;
}

MtResult mt_save_write_versioned(const MtSave *save, uint32_t version,
                                 const char *path) {
  if (save == NULL || version == 0U || version > MT_SAVE_MAX_VERSION ||
      path == NULL || path[0] == '\0') {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  StrBuf body = {0};
  const MtResult sres = serialize_body(save, &body);
  if (sres != MT_SUCCESS) {
    free(body.data);
    return sres;
  }

  const uint64_t sum = fnv1a_64(body.data ? body.data : "", body.len);
  StrBuf full = {0};
  MtResult hres = buf_append_str(&full, "mathot-save-v");
  if (hres == MT_SUCCESS)
    hres = buf_append_u32(&full, version);
  if (hres == MT_SUCCESS)
    hres = buf_append_str(&full, "\nchecksum=");
  if (hres == MT_SUCCESS)
    hres = buf_append_hex64(&full, sum);
  if (hres == MT_SUCCESS)
    hres = buf_append_char(&full, '\n');
  if (hres == MT_SUCCESS && body.len > 0)
    hres = buf_append_str(&full, body.data);
  free(body.data);
  if (hres != MT_SUCCESS) {
    free(full.data);
    return hres;
  }

  const bool ok = write_atomic_file(path, full.len, full.data);
  free(full.data);
  return ok ? MT_SUCCESS : MT_ERROR_IO;
}

MtResult mt_save_write_file(const MtSave *save, const char *path) {
  return mt_save_write_versioned(save, 1U, path);
}

static MtResult read_all_file(const char *path, char **out_data,
                              size_t *out_len) {
  FILE *fp = fopen(path, "rb");
  if (fp == NULL)
    return MT_ERROR_IO;
  if (fseek(fp, 0, SEEK_END) != 0) {
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  const long raw_size = ftell(fp);
  if (raw_size < 0 || raw_size > MT_SAVE_MAX_BYTES ||
      fseek(fp, 0, SEEK_SET) != 0) {
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  const size_t size = (size_t)raw_size;
  char *buf = calloc(size + 1, 1);
  if (buf == NULL) {
    (void)fclose(fp);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (size > 0 && fread(buf, 1, size, fp) != size) {
    free(buf);
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  (void)fclose(fp);
  *out_data = buf;
  *out_len = size;
  return MT_SUCCESS;
}

static bool parse_hex64(const char *src, size_t len, uint64_t *out) {
  if (len != 16)
    return false;
  uint64_t acc = 0;
  for (size_t i = 0; i < 16; ++i) {
    const unsigned char c = (unsigned char)src[i];
    uint64_t nibble = 0;
    if (c >= '0' && c <= '9')
      nibble = (uint64_t)(c - '0');
    else if (c >= 'a' && c <= 'f')
      nibble = (uint64_t)(c - 'a') + 10ULL;
    else if (c >= 'A' && c <= 'F')
      nibble = (uint64_t)(c - 'A') + 10ULL;
    else
      return false;
    acc = (acc << 4U) | nibble;
  }
  *out = acc;
  return true;
}

static MtResult parse_escaped_string(const char *raw, size_t raw_len,
                                     char **out_str) {
  StrBuf out = {0};
  for (size_t i = 0; i < raw_len; ++i) {
    if (raw[i] == '\\') {
      if (i + 1 >= raw_len) {
        free(out.data);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      ++i;
      char decoded = 0;
      if (raw[i] == '\\')
        decoded = '\\';
      else if (raw[i] == 'n')
        decoded = '\n';
      else if (raw[i] == 'r')
        decoded = '\r';
      else {
        free(out.data);
        return MT_ERROR_INVALID_ARGUMENT;
      }
      const MtResult res = buf_append_char(&out, decoded);
      if (res != MT_SUCCESS) {
        free(out.data);
        return res;
      }
    } else {
      const MtResult res = buf_append_char(&out, raw[i]);
      if (res != MT_SUCCESS) {
        free(out.data);
        return res;
      }
    }
  }
  if (out.data == NULL) {
    out.data = dup_str("");
    if (out.data == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
  }
  *out_str = out.data;
  return MT_SUCCESS;
}

static MtResult parse_entry_line(MtSave *save, const char *line, size_t len) {
  if (len < 4 || line[1] != ' ')
    return MT_ERROR_INVALID_ARGUMENT;
  const char kind = line[0];
  size_t key_len = 0;
  while (2 + key_len < len && line[2 + key_len] != '=')
    ++key_len;
  if (key_len == 0 || key_len > 255 || 2 + key_len >= len)
    return MT_ERROR_INVALID_ARGUMENT;

  char key[256];
  for (size_t i = 0; i < key_len; ++i)
    key[i] = line[2 + i];
  key[key_len] = '\0';
  if (!key_valid(key))
    return MT_ERROR_INVALID_ARGUMENT;

  const char *val = line + 2 + key_len + 1;
  const size_t val_len = len - (2 + key_len + 1);
  if (kind == 's') {
    char *decoded = NULL;
    const MtResult dres = parse_escaped_string(val, val_len, &decoded);
    if (dres != MT_SUCCESS)
      return dres;
    const MtResult sres = mt_save_set(
        save, key, (MtSaveValue){.type = MT_SAVE_STRING, .string = decoded});
    free(decoded);
    return sres;
  }

  if (val_len == 0 || val_len >= 64)
    return MT_ERROR_INVALID_ARGUMENT;
  char tmp[64];
  for (size_t i = 0; i < val_len; ++i)
    tmp[i] = val[i];
  tmp[val_len] = '\0';

  if (kind == 'b') {
    if (strcmp(tmp, "true") == 0)
      return mt_save_set(save, key,
                         (MtSaveValue){.type = MT_SAVE_BOOL, .boolean = true});
    if (strcmp(tmp, "false") == 0)
      return mt_save_set(save, key,
                         (MtSaveValue){.type = MT_SAVE_BOOL, .boolean = false});
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (kind == 'i') {
    errno = 0;
    char *end = NULL;
    const long long parsed = strtoll(tmp, &end, 10);
    if (errno != 0 || end == NULL || *end != '\0')
      return MT_ERROR_INVALID_ARGUMENT;
    return mt_save_set(
        save, key,
        (MtSaveValue){.type = MT_SAVE_INT, .integer = (int64_t)parsed});
  }
  if (kind == 'f') {
    uint64_t bits = 0;
    if (!parse_hex64(val, val_len, &bits))
      return MT_ERROR_INVALID_ARGUMENT;
    const double parsed = bits_to_double(bits);
    if (!isfinite(parsed))
      return MT_ERROR_INVALID_ARGUMENT;
    return mt_save_set(save, key,
                       (MtSaveValue){.type = MT_SAVE_NUMBER, .number = parsed});
  }
  return MT_ERROR_INVALID_ARGUMENT;
}

typedef struct {
  uint32_t version;
  uint64_t checksum;
  size_t body_offset;
} SaveHeader;

static bool parse_save_header(const char *raw, size_t raw_len,
                              SaveHeader *out) {
  static const char prefix[] = "mathot-save-v";
  const size_t prefix_len = sizeof(prefix) - 1U;
  static const char chk_prefix[] = "\nchecksum=";
  const size_t chk_prefix_len = sizeof(chk_prefix) - 1U;

  if (raw_len < prefix_len + 1U + chk_prefix_len + 17U)
    return false;
  if (memcmp(raw, prefix, prefix_len) != 0)
    return false;

  size_t pos = prefix_len;
  if (pos >= raw_len || raw[pos] < '1' || raw[pos] > '9')
    return false;
  uint64_t ver = 0;
  size_t digits = 0;
  while (pos < raw_len && raw[pos] >= '0' && raw[pos] <= '9') {
    if (++digits > 7U)
      return false;
    ver = ver * 10ULL + (uint64_t)(raw[pos] - '0');
    ++pos;
  }
  if (ver == 0ULL || ver > MT_SAVE_MAX_VERSION)
    return false;
  if (raw_len - pos < chk_prefix_len + 17U)
    return false;
  if (memcmp(raw + pos, chk_prefix, chk_prefix_len) != 0)
    return false;
  pos += chk_prefix_len;
  uint64_t expected = 0;
  if (!parse_hex64(raw + pos, 16U, &expected))
    return false;
  pos += 16U;
  if (raw[pos] != '\n')
    return false;
  *out = (SaveHeader){
      .version = (uint32_t)ver,
      .checksum = expected,
      .body_offset = pos + 1U,
  };
  return true;
}

MtResult mt_save_read_migrated(const char *path, MtSaveReadOptions options,
                               MtSave **out, uint32_t *out_source_version) {
  if (path == NULL || path[0] == '\0' || out == NULL ||
      options.min_version == 0U ||
      options.target_version < options.min_version ||
      options.target_version > MT_SAVE_MAX_VERSION) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  char *raw = NULL;
  size_t raw_len = 0;
  const MtResult rres = read_all_file(path, &raw, &raw_len);
  if (rres != MT_SUCCESS)
    return rres;

  if (raw_len > 0U && memchr(raw, '\0', raw_len) != NULL) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  SaveHeader header = {0};
  if (!parse_save_header(raw, raw_len, &header) ||
      header.version < options.min_version ||
      header.version > options.target_version) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const char *body = raw + header.body_offset;
  const size_t body_len = raw_len - header.body_offset;
  if (fnv1a_64(body, body_len) != header.checksum) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtSave *save = NULL;
  const MtResult cres = mt_save_create(&save);
  if (cres != MT_SUCCESS) {
    free(raw);
    return cres;
  }
  save->version = header.version;

  size_t pos = 0;
  while (pos < body_len) {
    size_t line_len = 0;
    while (pos + line_len < body_len && body[pos + line_len] != '\n')
      ++line_len;
    if (pos + line_len >= body_len) {
      mt_save_destroy(save);
      free(raw);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    const MtResult pres = parse_entry_line(save, body + pos, line_len);
    if (pres != MT_SUCCESS) {
      mt_save_destroy(save);
      free(raw);
      return pres;
    }
    pos += line_len + 1;
  }

  if (header.version < options.target_version && options.migrate != NULL) {
    const MtSaveMigrateInfo info = {
        .from_version = header.version,
        .target_version = options.target_version,
        .user_data = options.user_data,
    };
    const MtResult mres = options.migrate(save, info);
    if (mres != MT_SUCCESS) {
      mt_save_destroy(save);
      free(raw);
      return mres;
    }
    save->version = options.target_version;
  }

  free(raw);
  *out = save;
  if (out_source_version != NULL)
    *out_source_version = header.version;
  return MT_SUCCESS;
}

MtResult mt_save_read_file(const char *path, MtSave **out) {
  return mt_save_read_migrated(
      path, (MtSaveReadOptions){.min_version = 1U, .target_version = 1U}, out,
      NULL);
}

bool mt_save_equal(MtSavePair pair) {
  if (pair.first == NULL || pair.second == NULL ||
      pair.first->count != pair.second->count) {
    return false;
  }
  for (size_t i = 0; i < pair.first->count; ++i) {
    const SaveEntry *a = &pair.first->entries[i];
    const SaveEntry *b = find_entry_const(pair.second, a->key);
    if (b == NULL || a->type != b->type)
      return false;
    if (a->type == MT_SAVE_INT) {
      if (a->integer != b->integer)
        return false;
    } else if (a->type == MT_SAVE_NUMBER) {
      if (double_to_bits(a->number) != double_to_bits(b->number))
        return false;
    } else if (a->type == MT_SAVE_BOOL) {
      if (a->boolean != b->boolean)
        return false;
    } else if (a->type == MT_SAVE_STRING) {
      if (a->string == NULL || b->string == NULL ||
          strcmp(a->string, b->string) != 0) {
        return false;
      }
    } else {
      return false;
    }
  }
  return true;
}
