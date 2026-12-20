#include <mathot/save.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MT_SAVE_MAX_BYTES = 16 * 1024 * 1024 };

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
  *out = save;
  return MT_SUCCESS;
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

MtResult mt_save_write_file(const MtSave *save, const char *path) {
  if (save == NULL || path == NULL || path[0] == '\0')
    return MT_ERROR_INVALID_ARGUMENT;

  StrBuf body = {0};
  const MtResult sres = serialize_body(save, &body);
  if (sres != MT_SUCCESS) {
    free(body.data);
    return sres;
  }

  const uint64_t sum = fnv1a_64(body.data ? body.data : "", body.len);
  StrBuf full = {0};
  MtResult hres = buf_append_str(&full, "mathot-save-v1\nchecksum=");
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

  FILE *fp = fopen(path, "wb");
  if (fp == NULL) {
    free(full.data);
    return MT_ERROR_IO;
  }
  const bool written = fwrite(full.data, 1, full.len, fp) == full.len;
  const int closed = fclose(fp);
  free(full.data);
  return (written && closed == 0) ? MT_SUCCESS : MT_ERROR_IO;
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

MtResult mt_save_read_file(const char *path, MtSave **out) {
  if (path == NULL || path[0] == '\0' || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;

  char *raw = NULL;
  size_t raw_len = 0;
  const MtResult rres = read_all_file(path, &raw, &raw_len);
  if (rres != MT_SUCCESS)
    return rres;

  static const char header[] = "mathot-save-v1\nchecksum=";
  const size_t header_len = sizeof(header) - 1;
  uint64_t expected = 0;
  if (raw_len < header_len + 17 || memcmp(raw, header, header_len) != 0 ||
      raw[header_len + 16] != '\n' ||
      !parse_hex64(raw + header_len, 16, &expected)) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const char *body = raw + header_len + 17;
  const size_t body_len = raw_len - (header_len + 17);
  if (fnv1a_64(body, body_len) != expected) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtSave *save = NULL;
  const MtResult cres = mt_save_create(&save);
  if (cres != MT_SUCCESS) {
    free(raw);
    return cres;
  }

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

  free(raw);
  *out = save;
  return MT_SUCCESS;
}
