#include "map_internal.h"

/* The input stays verbatim for snapshots and field views. Decoded strings
 * are packed separately, never longer than the input plus one terminator
 * per token. No pointer into the growing token array escapes the parser. */
typedef struct {
  MtMap2D *map;
  MapFile *file;
  const char *p;
  const char *end;
  char *dst;
  uint32_t count, capacity;
} Parse;

static bool token(Parse *p, const char *key, MapKind kind) {
  if (p->map->store->tokens == MAP_TOKEN_LIMIT)
    return unsupported(p->map, "Map token limit exceeded.");
  if (p->count == p->capacity) {
    const uint32_t cap = p->capacity ? p->capacity * 2 : 128;
    Token *data = realloc(p->file->root, (size_t)cap * sizeof *data);
    if (!data)
      return map_fail(p->map, MT_ERROR_OUT_OF_MEMORY,
                      "Cannot allocate map tokens.");
    p->file->root = data;
    p->capacity = cap;
  }
  p->file->root[p->count++] =
      (Token){.key = key, .kind = kind, .raw = {p->p, 0}, .span = 1};
  ++p->map->store->tokens;
  return true;
}

static void finish(Parse *p, uint32_t index, const char *text) {
  Token *t = &p->file->root[index];
  t->text = text;
  t->span = p->count - index;
  t->raw.size = (size_t)(p->p - t->raw.data);
}

static bool take(Parse *p, char c) {
  if (p->p >= p->end || *p->p != c)
    return false;
  ++p->p;
  return true;
}

static bool literal(Parse *p, const char *s) {
  const size_t n = strlen(s);
  if ((size_t)(p->end - p->p) < n || memcmp(p->p, s, n) != 0)
    return false;
  p->p += n;
  return true;
}

static void spaces(Parse *p) {
  while (p->p < p->end && strchr(" \n\t\r", *p->p))
    ++p->p;
}

static int digit(char c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  if (c >= 'a' && c <= 'f')
    return c - 'a' + 10;
  if (c >= 'A' && c <= 'F')
    return c - 'A' + 10;
  return -1;
}

static bool valid_utf8(MtMapSpan input) {
  const unsigned char *s = (const unsigned char *)input.data;
  for (size_t i = 0; i < input.size;) {
    const unsigned lead = s[i++];
    if (!lead)
      return false;
    if (lead <= 127)
      continue;
    if (lead < 0xc2 || lead > 0xf4)
      return false;
    const size_t extra = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
    if (extra > input.size - i || (lead == 0xe0 && s[i] < 0xa0) ||
        (lead == 0xed && s[i] >= 0xa0) || (lead == 0xf0 && s[i] < 0x90) ||
        (lead == 0xf4 && s[i] >= 0x90))
      return false;
    for (size_t j = 0; j < extra; ++j)
      if ((s[i++] & 0xc0U) != 0x80U)
        return false;
  }
  return true;
}

static bool codepoint(Parse *p, uint32_t cp) {
  if (!cp || cp > 0x10ffff || (cp >= 0xd800 && cp <= 0xdfff))
    return false;
  if (cp <= 127) {
    *p->dst++ = (char)cp;
    return true;
  }
  if (cp < 0x800) {
    *p->dst++ = (char)(0xc0U | (cp >> 6U));
  } else {
    if (cp < 0x10000) {
      *p->dst++ = (char)(0xe0U | (cp >> 12U));
    } else {
      *p->dst++ = (char)(0xf0U | (cp >> 18U));
      *p->dst++ = (char)(0x80U | ((cp >> 12U) & 63U));
    }
    *p->dst++ = (char)(0x80U | ((cp >> 6U) & 63U));
  }
  *p->dst++ = (char)(0x80U | (cp & 63U));
  return true;
}

static bool hex4(Parse *p, uint32_t *out) {
  uint32_t n = 0;
  for (int i = 0; i < 4; ++i) {
    if (p->p == p->end || digit(*p->p) < 0)
      return false;
    n = n * 16 + (uint32_t)digit(*p->p++);
  }
  *out = n;
  return true;
}

static bool json_escape(Parse *p) {
  if (p->p == p->end)
    return false;
  const char c = *p->p++;
  static const char keys[] = "\"\\/bfnrt";
  static const char chars[] = "\"\\/\b\f\n\r\t";
  const char *k = strchr(keys, c);
  if (k) {
    *p->dst++ = chars[k - keys];
    return true;
  }
  uint32_t cp;
  if (c != 'u' || !hex4(p, &cp))
    return false;
  if (cp >= 0xd800 && cp <= 0xdbff) {
    uint32_t lo;
    if (!literal(p, "\\u") || !hex4(p, &lo) || lo < 0xdc00 || lo > 0xdfff)
      return false;
    cp = 0x10000 + (cp - 0xd800) * 1024 + lo - 0xdc00;
  }
  return codepoint(p, cp);
}

static bool xml_escape(Parse *p) {
  if (take(p, '#')) {
    const int base = take(p, 'x') ? 16 : 10;
    uint32_t cp = 0;
    while (p->p < p->end && *p->p != ';') {
      const int v = digit(*p->p++);
      if (v < 0 || v >= base || cp > 0x10ffff)
        return false;
      cp = cp * (uint32_t)base + (uint32_t)v;
    }
    return take(p, ';') && codepoint(p, cp);
  }
  static const char *const entities[] = {"amp;", "lt;", "gt;", "quot;",
                                         "apos;"};
  for (size_t i = 0; i < 5; ++i)
    if (literal(p, entities[i])) {
      *p->dst++ = "&<>\"'"[i];
      return true;
    }
  return false;
}

static const char *quoted(Parse *p, bool xml) {
  char *start = p->dst;
  const char q = (char)(xml && take(p, '\'') ? '\'' : take(p, '"') ? '"' : 0);
  if (!q)
    return NULL;
  while (p->p < p->end && *p->p != q) {
    const char c = *p->p++;
    if (xml && c == '&') {
      if (!xml_escape(p))
        return NULL;
    } else if (!xml && c == '\\') {
      if (!json_escape(p))
        return NULL;
    } else {
      if ((xml && c == '<') ||
          ((unsigned char)c < 32 && (!xml || !strchr("\r\n\t", c))))
        return NULL;
      *p->dst++ = c;
    }
  }
  if (!take(p, q))
    return NULL;
  *p->dst++ = 0;
  return start;
}

static bool decimal(char c) { return c >= '0' && c <= '9'; }

static bool digits(Parse *p) {
  const char *start = p->p;
  while (p->p < p->end && decimal(*p->p))
    ++p->p;
  return p->p != start;
}

static bool number(Parse *p) {
  (void)take(p, '-');
  if (!take(p, '0') && !digits(p))
    return false;
  if (take(p, '.') && !digits(p))
    return false;
  if (take(p, 'e') || take(p, 'E')) {
    if (!take(p, '-'))
      (void)take(p, '+');
    if (!digits(p))
      return false;
  }
  return true;
}

static const char *copy_text(Parse *p, const char *start) {
  char *dst = p->dst;
  while (start < p->p)
    *p->dst++ = *start++;
  *p->dst++ = 0;
  return dst;
}

static bool unique_key(const Parse *p, uint32_t index, const char *key) {
  unsigned count = 0;
  for (uint32_t i = index + 1; i < p->count; i += p->file->root[i].span)
    if (++count > 1024 || same(p->file->root[i].key, key))
      return false;
  return true;
}

static bool json_value(Parse *p, const char *key, unsigned depth) {
  spaces(p);
  const char *start = p->p;
  const uint32_t index = p->count;
  if (depth > MAP_DEPTH || start == p->end || !token(p, key, MAP_NUMBER))
    return false;
  Token *t = &p->file->root[index];
  if (*start == '[' || *start == '{') {
    const bool obj = *p->p++ == '{';
    t->kind = obj ? MAP_OBJECT : MAP_ARRAY;
    const char end = obj ? '}' : ']';
    spaces(p);
    if (!take(p, end)) {
      do {
        const char *name = NULL;
        if (obj) {
          spaces(p);
          name = quoted(p, false);
          spaces(p);
          if (!name || !take(p, ':') || !unique_key(p, index, name))
            return false;
        }
        if (!json_value(p, name, depth + 1))
          return false;
        spaces(p);
      } while (take(p, ','));
      if (!take(p, end))
        return false;
    }
    finish(p, index, NULL);
  } else if (*start == '"') {
    t->kind = MAP_STRING;
    const char *text = quoted(p, false);
    if (!text)
      return false;
    finish(p, index, text);
  } else {
    if (literal(p, "true") || literal(p, "false"))
      t->kind = MAP_BOOL;
    else if (literal(p, "null"))
      t->kind = MAP_NULL;
    else if (!number(p))
      return false;
    finish(p, index, copy_text(p, start));
  }
  return true;
}

static const char *xml_name(Parse *p) {
  const char *start = p->p;
  while (p->p < p->end) {
    const char c = *p->p;
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' ||
        c == ':' || (start != p->p && (decimal(c) || c == '-' || c == '.')))
      ++p->p;
    else
      break;
  }
  return start != p->p ? copy_text(p, start) : NULL;
}

static bool xml_misc(Parse *p) {
  for (;;) {
    spaces(p);
    if (!literal(p, "<!--"))
      return true;
    const char *end = strstr(p->p, "--");
    if (!end || end[2] != '>')
      return false;
    p->p = end + 3;
  }
}

/* TSX only. No processing instructions, DTDs or external entities. */
static bool element(Parse *p, unsigned depth) {
  const uint32_t index = p->count;
  if (depth > MAP_DEPTH || !token(p, NULL, MAP_XML) || !take(p, '<'))
    return false;
  const char *name = xml_name(p);
  if (!name)
    return false;
  p->file->root[index].key = name;
  for (;;) {
    const char *before = p->p;
    spaces(p);
    if (literal(p, "/>")) {
      finish(p, index, NULL);
      return true;
    }
    if (take(p, '>'))
      break;
    if (before == p->p)
      return false;
    const char *key = xml_name(p);
    spaces(p);
    if (!key || !unique_key(p, index, key) || !take(p, '='))
      return false;
    spaces(p);
    if (!token(p, key, MAP_STRING))
      return false;
    const char *value = quoted(p, true);
    if (!value)
      return false;
    finish(p, p->count - 1, value);
  }
  while (xml_misc(p)) {
    if (literal(p, "</")) {
      if (!literal(p, name))
        return false;
      spaces(p);
      if (!take(p, '>'))
        return false;
      finish(p, index, NULL);
      return true;
    }
    if (p->p == p->end)
      return false;
    if (*p->p == '<') {
      if (!element(p, depth + 1))
        return false;
    } else {
      if (!same(name, "property") && !same(name, "text"))
        return false;
      while (p->p < p->end && *p->p != '<') {
        if (take(p, '&')) {
          if (!xml_escape(p))
            return false;
        } else
          ++p->p;
      }
    }
  }
  return false;
}

bool map_parse(MtMap2D *map, MapFile *file) {
  if (file->root)
    return map_ok(map);
  if (!valid_utf8((MtMapSpan){file->bytes, file->size}))
    return invalid(map, "Map text must be valid UTF-8 without NUL.");
  file->strings = malloc(2 * file->size + 1);
  if (!file->strings)
    return map_fail(map, MT_ERROR_OUT_OF_MEMORY,
                    "Cannot allocate map strings.");
  Parse p = {.map = map,
             .file = file,
             .p = file->bytes,
             .end = file->bytes + file->size,
             .dst = file->strings};
  (void)literal(&p, "\xef\xbb\xbf");
  bool ok;
  if (map_extension(file->name, ".tsx")) {
    if (literal(&p, "<?xml")) {
      const char *end = strstr(p.p, "?>");
      if (!end)
        return invalid(map, "Malformed TSX declaration.");
      p.p = end + 2;
    }
    ok = xml_misc(&p) && element(&p, 0) && xml_misc(&p) &&
         same(file->root->key, "tileset");
  } else {
    ok = json_value(&p, NULL, 0) && is_kind(file->root, MAP_OBJECT);
  }
  spaces(&p);
  if (!ok || p.p != p.end)
    return invalid(map, "Malformed or incomplete map document.");
  return true;
}

const Token *map_get(const Token *obj, const char *key) {
  MAP_EACH(t, obj)
  if (same(t->key, key))
    return t;
  return NULL;
}

const char *map_text(const char *key, const Token *obj, const char *fallback) {
  const Token *v = map_get(obj, key);
  return is_kind(v, MAP_STRING) ? v->text : fallback;
}

bool map_uint(const Token *v, uint32_t *out) {
  if ((!is_kind(v, MAP_NUMBER) && !is_kind(v, MAP_STRING)) || !*v->text)
    return false;
  uint32_t n = 0;
  for (const char *p = v->text; *p; ++p) {
    if (!decimal(*p))
      return false;
    const uint32_t d = (uint32_t)(*p - '0');
    if (n > (UINT32_MAX - d) / 10)
      return false;
    n = n * 10 + d;
  }
  *out = n;
  return true;
}

/* Map geometry is bounded. Read decimal points independently of the user's
 * locale. Property values are never rounded or converted here. */
bool map_number(const Token *v, double *out) {
  if (!is_kind(v, MAP_NUMBER) && !is_kind(v, MAP_STRING))
    return false;
  const char *p = v->text;
  const bool neg = *p == '-';
  if (neg)
    ++p;
  if (!decimal(*p))
    return false;
  double n = 0;
  while (decimal(*p)) {
    n = 10 * n + (*p++ - '0');
    if (n > 1.0e100)
      return false;
  }
  if (*p == '.') {
    ++p;
    if (!decimal(*p))
      return false;
    double scale = 0.1;
    while (decimal(*p)) {
      n += scale * (*p++ - '0');
      scale *= 0.1;
    }
  }
  if (*p == 'e' || *p == 'E') {
    ++p;
    const bool minus = *p == '-';
    if (minus || *p == '+')
      ++p;
    if (!decimal(*p))
      return false;
    int exp = 0;
    while (decimal(*p)) {
      exp = exp * 10 + (*p++ - '0');
      if (exp > 100)
        return false;
    }
    n *= pow(10, minus ? -exp : exp);
  }
  if (*p || n > MAP_PIXEL_LIMIT || !isfinite(n))
    return false;
  *out = neg ? -n : n;
  return true;
}

bool map_pair(const Token *v, MtVec2 *out) {
  double x, y;
  if (!is_kind(v, MAP_ARRAY) || v->span != 3 || v[1].kind != MAP_NUMBER ||
      v[2].kind != MAP_NUMBER || !map_number(v + 1, &x) ||
      !map_number(v + 2, &y))
    return false;
  *out = (MtVec2){(float)x, (float)y};
  return true;
}

float map_float(MapContext ctx, const char *key, float fallback) {
  const Token *v = map_get(ctx.value, key);
  if (!v)
    return fallback;
  double x;
  if ((ctx.value->kind != MAP_XML && v->kind != MAP_NUMBER) ||
      !map_number(v, &x)) {
    invalid(ctx.map, "Invalid numeric map attribute.");
    return fallback;
  }
  return (float)x;
}

uint32_t map_unsigned(MapContext ctx, const char *key, uint32_t fallback) {
  const Token *v = map_get(ctx.value, key);
  if (!v)
    return fallback;
  uint32_t x;
  if ((ctx.value->kind != MAP_XML && v->kind != MAP_NUMBER) ||
      !map_uint(v, &x)) {
    invalid(ctx.map, "Invalid integer map attribute.");
    return fallback;
  }
  return x;
}

bool map_bool(MapContext ctx, const char *key, bool fallback) {
  const Token *v = map_get(ctx.value, key);
  if (!v)
    return fallback;
  if (v->kind == MAP_BOOL)
    return same(v->text, "true");
  if (ctx.value->kind == MAP_XML && v->kind == MAP_STRING &&
      (same(v->text, "0") || same(v->text, "1")))
    return same(v->text, "1");
  invalid(ctx.map, "Invalid boolean map attribute.");
  return fallback;
}
