#include <mathot/editor_scene.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

enum { MT_SCENE_MAX_BYTES = 16 * 1024 * 1024 };

typedef struct {
  char *data;
  size_t len;
  size_t cap;
} StrBuf;

static MtResult buf_append_char(StrBuf *buf, char ch) {
  if (buf->len + 2 > buf->cap) {
    const size_t next_cap = buf->cap == 0 ? 512 : buf->cap * 2;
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

static MtResult buf_append_u64(StrBuf *buf, uint64_t value) {
  char rev[32];
  size_t n = 0;
  do {
    rev[n++] = (char)('0' + (value % 10ULL));
    value /= 10ULL;
  } while (value > 0);
  while (n > 0) {
    const MtResult res = buf_append_char(buf, rev[--n]);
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

static MtResult buf_append_hex32(StrBuf *buf, uint32_t value) {
  static const char digits[] = "0123456789abcdef";
  for (int shift = 28; shift >= 0; shift -= 4) {
    const unsigned nibble = (unsigned)((value >> (unsigned)shift) & 0xfU);
    const MtResult res = buf_append_char(buf, digits[nibble]);
    if (res != MT_SUCCESS)
      return res;
  }
  return MT_SUCCESS;
}

static uint32_t float_to_bits(float v) {
  const union {
    float f;
    uint32_t u;
  } c = {.f = v};
  return c.u;
}

static float bits_to_float(uint32_t bits) {
  const union {
    uint32_t u;
    float f;
  } c = {.u = bits};
  return c.f;
}

static uint64_t fnv1a_64(const char *data, size_t len) {
  uint64_t hash = 14695981039346656037ULL;
  for (size_t i = 0; i < len; ++i) {
    hash ^= (uint64_t)(unsigned char)data[i];
    hash *= 1099511628211ULL;
  }
  return hash;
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

static bool parse_hex32(const char *src, size_t len, uint32_t *out) {
  if (len != 8)
    return false;
  uint32_t acc = 0;
  for (size_t i = 0; i < 8; ++i) {
    const unsigned char c = (unsigned char)src[i];
    uint32_t nibble = 0;
    if (c >= '0' && c <= '9')
      nibble = (uint32_t)(c - '0');
    else if (c >= 'a' && c <= 'f')
      nibble = (uint32_t)(c - 'a') + 10U;
    else if (c >= 'A' && c <= 'F')
      nibble = (uint32_t)(c - 'A') + 10U;
    else
      return false;
    acc = (acc << 4U) | nibble;
  }
  *out = acc;
  return true;
}

static bool parse_u64(const char *src, size_t len, uint64_t *out) {
  if (len == 0 || len > 20)
    return false;
  uint64_t acc = 0;
  for (size_t i = 0; i < len; ++i) {
    const unsigned char c = (unsigned char)src[i];
    if (c < '0' || c > '9')
      return false;
    const uint64_t digit = (uint64_t)(c - '0');
    if (acc > (UINT64_MAX - digit) / 10ULL)
      return false;
    acc = acc * 10ULL + digit;
  }
  *out = acc;
  return true;
}

static bool text_safe(const char *s, size_t max_cap, bool allow_empty) {
  if (s == NULL)
    return false;
  size_t len = 0;
  for (const char *p = s; *p != '\0'; ++p) {
    if (*p == '\n' || *p == '\r' || *p == '|')
      return false;
    if (++len >= max_cap)
      return false;
  }
  return allow_empty || len > 0;
}

static bool transform_finite(MtTransform2 t) {
  return isfinite(t.translation.x) && isfinite(t.translation.y) &&
         isfinite(t.scale.x) && isfinite(t.scale.y) && isfinite(t.radians);
}

static bool node_valid(const MtEditorNode *n) {
  return n != NULL && n->id != 0 && n->parent_id != n->id &&
         text_safe(n->name, MT_SCENE_NODE_NAME_MAX, false) &&
         text_safe(n->asset, MT_SCENE_ASSET_PATH_MAX, true) &&
         transform_finite(n->transform);
}

static const MtEditorNode *find_node(const MtEditorScene *scene, uint64_t id) {
  for (size_t i = 0; i < scene->count; ++i) {
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  }
  return NULL;
}

void mt_editor_scene_init(MtEditorScene *scene) {
  if (scene == NULL)
    return;
  *scene = (MtEditorScene){.format_version = 1};
}

void mt_editor_scene_free(MtEditorScene *scene) {
  if (scene == NULL)
    return;
  free(scene->nodes);
  *scene = (MtEditorScene){0};
}

static MtResult append_node(MtEditorScene *scene, MtEditorNode node) {
  if (scene->count == scene->capacity) {
    const size_t next_cap = scene->capacity == 0 ? 16 : scene->capacity * 2;
    if (next_cap < scene->capacity ||
        next_cap > SIZE_MAX / sizeof(MtEditorNode))
      return MT_ERROR_OUT_OF_MEMORY;
    MtEditorNode *grown =
        realloc(scene->nodes, next_cap * sizeof(MtEditorNode));
    if (grown == NULL)
      return MT_ERROR_OUT_OF_MEMORY;
    scene->nodes = grown;
    scene->capacity = next_cap;
  }
  scene->nodes[scene->count++] = node;
  if (scene->format_version == 0)
    scene->format_version = 1;
  return MT_SUCCESS;
}

MtResult mt_editor_scene_add(MtEditorScene *scene, MtEditorNode node) {
  if (scene == NULL || !node_valid(&node) ||
      find_node(scene, node.id) != NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  return append_node(scene, node);
}

typedef struct {
  uint64_t id;
  size_t original;
  size_t parent;
  enum { UNSEEN, VISITING, DONE } mark;
} NodeLink;

static int compare_id(const void *lhs, const void *rhs) {
  const NodeLink *a = lhs, *b = rhs;
  return (a->id > b->id) - (a->id < b->id);
}

/* Sıralama yalnız geçici dizinde yapılır. Çizim sırası değişmez. */
static bool validate_links(const MtEditorScene *scene, NodeLink *links) {
  const size_t n = scene->count;
  bool ordered = true;
  for (size_t i = 0; i < n; i++) {
    const MtEditorNode *node = &scene->nodes[i];
    if (!node_valid(node))
      return false;
    links[i] = (NodeLink){.id = node->id, .original = i, .parent = n};
    if (i && links[i - 1].id >= node->id)
      ordered = false;
  }
  if (!ordered)
    qsort(links, n, sizeof *links, compare_id);
  for (size_t i = 0; i < n; i++) {
    if (i && links[i - 1].id == links[i].id)
      return false;
    NodeLink key = {.id = scene->nodes[links[i].original].parent_id};
    if (key.id) {
      NodeLink *parent = bsearch(&key, links, n, sizeof *links, compare_id);
      if (!parent)
        return false;
      links[i].parent = (size_t)(parent - links);
    }
  }
  /* Her yol yalnız bir defa tamamlanır. Derin zincirlerde özyineleme yok. */
  for (size_t i = 0; i < n; i++) {
    size_t j = i;
    while (j < n && links[j].mark == UNSEEN) {
      links[j].mark = VISITING;
      j = links[j].parent;
    }
    if (j < n && links[j].mark == VISITING)
      return false;
    for (j = i; j < n && links[j].mark == VISITING; j = links[j].parent)
      links[j].mark = DONE;
  }
  return true;
}

MtResult mt_editor_scene_validate(const MtEditorScene *scene) {
  if (!scene || (scene->count && !scene->nodes))
    return MT_ERROR_INVALID_ARGUMENT;
  if (scene->format_version > 1)
    return MT_ERROR_UNSUPPORTED;
  NodeLink local[64];
  if (scene->count > SIZE_MAX / sizeof(NodeLink))
    return MT_ERROR_OUT_OF_MEMORY;
  NodeLink *links =
      scene->count <= 64 ? local : malloc(scene->count * sizeof *links);
  if (!links)
    return MT_ERROR_OUT_OF_MEMORY;
  bool ok = validate_links(scene, links);
  if (links != local)
    free(links);
  return ok ? MT_SUCCESS : MT_ERROR_INVALID_ARGUMENT;
}

#ifdef _WIN32
static wchar_t *utf8_to_wide(const char *utf8) {
  const int n =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, NULL, 0);
  if (n <= 0)
    return NULL;
  wchar_t *w = calloc((size_t)n, sizeof(wchar_t));
  if (w == NULL)
    return NULL;
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8, -1, w, n) == 0) {
    free(w);
    return NULL;
  }
  return w;
}

static FILE *open_u8(const char *path, const wchar_t *mode) {
  wchar_t *w = utf8_to_wide(path);
  if (w == NULL)
    return NULL;
  FILE *fp = _wfopen(w, mode);
  free(w);
  return fp;
}

static bool atomic_replace(const char *tmp_path, const char *dst_path) {
  wchar_t *wt = utf8_to_wide(tmp_path);
  wchar_t *wd = utf8_to_wide(dst_path);
  if (wt == NULL || wd == NULL) {
    free(wt);
    free(wd);
    return false;
  }
  const BOOL ok =
      MoveFileExW(wt, wd, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
  free(wt);
  free(wd);
  return ok != 0;
}

static void rm_u8(const char *path) {
  wchar_t *w = utf8_to_wide(path);
  if (w != NULL) {
    (void)DeleteFileW(w);
    free(w);
  }
}
#else
static FILE *open_u8(const char *path, const char *mode) {
  return fopen(path, mode);
}

static bool atomic_replace(const char *tmp_path, const char *dst_path) {
  return rename(tmp_path, dst_path) == 0;
}

static void rm_u8(const char *path) { (void)remove(path); }
#endif

MtResult mt_editor_scene_save(const MtEditorScene *scene, const char *path) {
  if (path == NULL || path[0] == '\0')
    return MT_ERROR_INVALID_ARGUMENT;
  const MtResult valid = mt_editor_scene_validate(scene);
  if (valid != MT_SUCCESS)
    return valid;

  StrBuf body = {0};
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    MtResult r = buf_append_u64(&body, n->id);
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_u64(&body, n->parent_id);
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_hex32(&body, float_to_bits(n->transform.translation.x));
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_hex32(&body, float_to_bits(n->transform.translation.y));
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_hex32(&body, float_to_bits(n->transform.radians));
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_hex32(&body, float_to_bits(n->transform.scale.x));
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_hex32(&body, float_to_bits(n->transform.scale.y));
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, n->visible ? '1' : '0');
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_str(&body, n->name);
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '|');
    if (r == MT_SUCCESS)
      r = buf_append_str(&body, n->asset);
    if (r == MT_SUCCESS)
      r = buf_append_char(&body, '\n');
    if (r != MT_SUCCESS) {
      free(body.data);
      return r;
    }
  }

  const uint64_t sum = fnv1a_64(body.data ? body.data : "", body.len);
  StrBuf full = {0};
  MtResult r = buf_append_str(&full, "mathot-scene-v1\nchecksum=");
  if (r == MT_SUCCESS)
    r = buf_append_hex64(&full, sum);
  if (r == MT_SUCCESS)
    r = buf_append_char(&full, '\n');
  if (r == MT_SUCCESS && body.len > 0)
    r = buf_append_str(&full, body.data);
  free(body.data);
  if (r != MT_SUCCESS) {
    free(full.data);
    return r;
  }

  // Yalnızca bu çağrının oluşturduğu dosya değiştirilebilir veya silinebilir.
  const size_t plen = strlen(path);
  if (plen > SIZE_MAX - 6) {
    free(full.data);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  char *tmp_path = calloc(plen + 6, 1);
  if (tmp_path == NULL) {
    free(full.data);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  for (size_t i = 0; i < plen; ++i)
    tmp_path[i] = path[i];
  static const char suffix[] = ".tmp";
  for (size_t i = 0; i < sizeof(suffix); ++i)
    tmp_path[plen + i] = suffix[i];
  tmp_path[plen + 5] = '\0';
  FILE *fp = NULL;
  for (int attempt = 0; attempt <= 10; ++attempt) {
    if (attempt > 0)
      tmp_path[plen + 4] = (char)('0' + attempt - 1);
#ifdef _WIN32
    fp = open_u8(tmp_path, L"wbx");
#else
    fp = open_u8(tmp_path, "wbx");
#endif
    if (fp || errno != EEXIST)
      break;
  }
  if (fp == NULL) {
    free(tmp_path);
    free(full.data);
    return MT_ERROR_IO;
  }
  const bool written = fwrite(full.data, 1, full.len, fp) == full.len;
  const int flushed = fflush(fp);
  const int closed = fclose(fp);
  free(full.data);
  if (!written || flushed != 0 || closed != 0) {
    rm_u8(tmp_path);
    free(tmp_path);
    return MT_ERROR_IO;
  }
  const bool moved = atomic_replace(tmp_path, path);
  if (!moved)
    rm_u8(tmp_path);
  free(tmp_path);
  return moved ? MT_SUCCESS : MT_ERROR_IO;
}

static bool next_field(const char *line, size_t len, size_t *pos,
                       const char **out_ptr, size_t *out_len) {
  if (*pos > len)
    return false;
  const size_t start = *pos;
  size_t cur = start;
  while (cur < len && line[cur] != '|')
    ++cur;
  *out_ptr = line + start;
  *out_len = cur - start;
  *pos = cur < len ? cur + 1 : len + 1;
  return true;
}

static MtResult parse_node_line(const char *line, size_t len,
                                MtEditorNode *out) {
  size_t pos = 0;
  const char *f[10];
  size_t fl[10];
  for (size_t i = 0; i < 10; ++i) {
    if (!next_field(line, len, &pos, &f[i], &fl[i]))
      return MT_ERROR_INVALID_ARGUMENT;
  }
  if (pos != len + 1)
    return MT_ERROR_INVALID_ARGUMENT;

  MtEditorNode node = {0};
  uint32_t tx = 0;
  uint32_t ty = 0;
  uint32_t rad = 0;
  uint32_t sx = 0;
  uint32_t sy = 0;
  if (!parse_u64(f[0], fl[0], &node.id) ||
      !parse_u64(f[1], fl[1], &node.parent_id) ||
      !parse_hex32(f[2], fl[2], &tx) || !parse_hex32(f[3], fl[3], &ty) ||
      !parse_hex32(f[4], fl[4], &rad) || !parse_hex32(f[5], fl[5], &sx) ||
      !parse_hex32(f[6], fl[6], &sy) || fl[7] != 1 ||
      (f[7][0] != '0' && f[7][0] != '1')) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (fl[8] == 0 || fl[8] >= MT_SCENE_NODE_NAME_MAX ||
      fl[9] >= MT_SCENE_ASSET_PATH_MAX) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  node.transform.translation = (MtVec2){bits_to_float(tx), bits_to_float(ty)};
  node.transform.radians = bits_to_float(rad);
  node.transform.scale = (MtVec2){bits_to_float(sx), bits_to_float(sy)};
  node.visible = f[7][0] == '1';
  for (size_t i = 0; i < fl[8]; ++i)
    node.name[i] = f[8][i];
  node.name[fl[8]] = '\0';
  for (size_t i = 0; i < fl[9]; ++i)
    node.asset[i] = f[9][i];
  node.asset[fl[9]] = '\0';
  if (!node_valid(&node))
    return MT_ERROR_INVALID_ARGUMENT;
  *out = node;
  return MT_SUCCESS;
}

MtResult mt_editor_scene_load(const char *path, MtEditorScene *out) {
  if (path == NULL || path[0] == '\0' || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;

#ifdef _WIN32
  FILE *fp = open_u8(path, L"rb");
#else
  FILE *fp = open_u8(path, "rb");
#endif
  if (fp == NULL)
    return MT_ERROR_IO;
  if (fseek(fp, 0, SEEK_END) != 0) {
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  const long raw_size = ftell(fp);
  if (raw_size < 0 || raw_size > MT_SCENE_MAX_BYTES ||
      fseek(fp, 0, SEEK_SET) != 0) {
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  const size_t raw_len = (size_t)raw_size;
  char *raw = calloc(raw_len + 1, 1);
  if (raw == NULL) {
    (void)fclose(fp);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  if (raw_len > 0 && fread(raw, 1, raw_len, fp) != raw_len) {
    free(raw);
    (void)fclose(fp);
    return MT_ERROR_IO;
  }
  (void)fclose(fp);

  size_t first_nl = 0;
  while (first_nl < raw_len && raw[first_nl] != '\n')
    ++first_nl;
  if (first_nl >= raw_len) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  static const char v1_tag[] = "mathot-scene-v1";
  static const char generic_prefix[] = "mathot-scene-v";
  if (first_nl != sizeof(v1_tag) - 1 ||
      memcmp(raw, v1_tag, sizeof(v1_tag) - 1) != 0) {
    const bool known =
        first_nl >= sizeof(generic_prefix) - 1 &&
        memcmp(raw, generic_prefix, sizeof(generic_prefix) - 1) == 0;
    free(raw);
    return known ? MT_ERROR_UNSUPPORTED : MT_ERROR_INVALID_ARGUMENT;
  }

  static const char csum_prefix[] = "checksum=";
  const size_t csum_start = first_nl + 1;
  const size_t csum_len = sizeof(csum_prefix) - 1;
  uint64_t expected = 0;
  if (raw_len < csum_start + csum_len + 17 ||
      memcmp(raw + csum_start, csum_prefix, csum_len) != 0 ||
      raw[csum_start + csum_len + 16] != '\n' ||
      !parse_hex64(raw + csum_start + csum_len, 16, &expected)) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const size_t body_start = csum_start + csum_len + 17;
  const char *body = raw + body_start;
  const size_t body_len = raw_len - body_start;
  if (fnv1a_64(body, body_len) != expected) {
    free(raw);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtEditorScene loaded = {0};
  mt_editor_scene_init(&loaded);
  size_t pos = 0;
  while (pos < body_len) {
    size_t line_len = 0;
    while (pos + line_len < body_len && body[pos + line_len] != '\n')
      ++line_len;
    if (pos + line_len >= body_len) {
      mt_editor_scene_free(&loaded);
      free(raw);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    MtEditorNode node = {0};
    MtResult r = parse_node_line(body + pos, line_len, &node);
    if (r == MT_SUCCESS)
      r = append_node(&loaded, node); /* Toplu doğrulama aşağıda. */
    if (r != MT_SUCCESS) {
      mt_editor_scene_free(&loaded);
      free(raw);
      return r;
    }
    pos += line_len + 1;
  }
  free(raw);

  const MtResult valid = mt_editor_scene_validate(&loaded);
  if (valid != MT_SUCCESS) {
    mt_editor_scene_free(&loaded);
    return valid;
  }

  mt_editor_scene_free(out);
  *out = loaded;
  return MT_SUCCESS;
}
