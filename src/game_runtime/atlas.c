#include "atlas_pad.h"
#include "library_internal.h"
#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { ATLAS_MAX_FILE_BYTES = 4 * 1024 * 1024, ATLAS_JSON_MAX_DEPTH = 16 };

typedef struct {
  const char *p;
  const char *end;
} JsonCursor;

typedef struct {
  char id[64];
  int x;
  int y;
  int w;
  int h;
  float pivot_x;
  float pivot_y;
} ParsedAtlasFrame;

typedef struct {
  char image[MT_SCENE_ASSET_PATH_MAX];
  int cell_w;
  int cell_h;
  int margin;
  int spacing;
  int frame_count;
  ParsedAtlasFrame frames[STUDIO_ATLAS_MAX_FRAMES];
} ParsedAtlas;

static void set_err(char *buf, size_t cap, const char *msg) {
  if (buf && cap > 0)
    SDL_strlcpy(buf, msg ? msg : "", cap);
}

static void skip_ws(JsonCursor *c) {
  while (c->p < c->end &&
         (*c->p == ' ' || *c->p == '\t' || *c->p == '\r' || *c->p == '\n'))
    ++c->p;
}

static bool consume_char(JsonCursor *c, char ch) {
  skip_ws(c);
  if (c->p >= c->end || *c->p != ch)
    return false;
  ++c->p;
  return true;
}

static bool hex4(const char *p, const char *end, uint32_t *out) {
  if (end - p < 4)
    return false;
  uint32_t v = 0;
  for (int i = 0; i < 4; ++i) {
    const char ch = p[i];
    uint32_t d = 0;
    if (ch >= '0' && ch <= '9')
      d = (uint32_t)(ch - '0');
    else if (ch >= 'a' && ch <= 'f')
      d = (uint32_t)(10 + (ch - 'a'));
    else if (ch >= 'A' && ch <= 'F')
      d = (uint32_t)(10 + (ch - 'A'));
    else
      return false;
    v = (v << 4) | d;
  }
  *out = v;
  return true;
}

static bool append_utf8(char *out, size_t cap, size_t *len, uint32_t cp) {
  char tmp[4];
  size_t n = 0;
  if (cp == 0 || cp > 0x10FFFFU || (cp >= 0xD800U && cp <= 0xDFFFU))
    return false;
  if (cp <= 0x7FU) {
    tmp[0] = (char)cp;
    n = 1;
  } else if (cp <= 0x7FFU) {
    tmp[0] = (char)(0xC0U | (cp >> 6));
    tmp[1] = (char)(0x80U | (cp & 0x3FU));
    n = 2;
  } else if (cp <= 0xFFFFU) {
    tmp[0] = (char)(0xE0U | (cp >> 12));
    tmp[1] = (char)(0x80U | ((cp >> 6) & 0x3FU));
    tmp[2] = (char)(0x80U | (cp & 0x3FU));
    n = 3;
  } else {
    tmp[0] = (char)(0xF0U | (cp >> 18));
    tmp[1] = (char)(0x80U | ((cp >> 12) & 0x3FU));
    tmp[2] = (char)(0x80U | ((cp >> 6) & 0x3FU));
    tmp[3] = (char)(0x80U | (cp & 0x3FU));
    n = 4;
  }
  if (!out)
    return true;
  if (*len + n >= cap)
    return false;
  SDL_memcpy(out + *len, tmp, n);
  *len += n;
  return true;
}

static bool parse_string(JsonCursor *c, char *out, size_t cap) {
  skip_ws(c);
  if (c->p >= c->end || *c->p != '"')
    return false;
  ++c->p;
  size_t len = 0;
  while (c->p < c->end) {
    const unsigned char ch = (unsigned char)*c->p++;
    if (ch == '"') {
      if (out) {
        if (cap == 0 || len >= cap)
          return false;
        out[len] = '\0';
      }
      return true;
    }
    if (ch < 0x20U)
      return false;
    if (ch != '\\') {
      if (out) {
        if (len + 1 >= cap)
          return false;
        out[len++] = (char)ch;
      }
      continue;
    }
    if (c->p >= c->end)
      return false;
    const char esc = *c->p++;
    char decoded = 0;
    if (esc == '"' || esc == '\\' || esc == '/')
      decoded = esc;
    else if (esc == 'b')
      decoded = '\b';
    else if (esc == 'f')
      decoded = '\f';
    else if (esc == 'n')
      decoded = '\n';
    else if (esc == 'r')
      decoded = '\r';
    else if (esc == 't')
      decoded = '\t';
    else if (esc == 'u') {
      uint32_t cp = 0;
      if (!hex4(c->p, c->end, &cp))
        return false;
      c->p += 4;
      if (cp >= 0xD800U && cp <= 0xDBFFU) {
        uint32_t low = 0;
        if (c->end - c->p < 6 || c->p[0] != '\\' || c->p[1] != 'u' ||
            !hex4(c->p + 2, c->end, &low) || low < 0xDC00U || low > 0xDFFFU)
          return false;
        c->p += 6;
        cp = 0x10000U + (((cp - 0xD800U) << 10) | (low - 0xDC00U));
      }
      if (!append_utf8(out, cap, &len, cp))
        return false;
      continue;
    } else {
      return false;
    }
    if (out) {
      if (len + 1 >= cap)
        return false;
      out[len++] = decoded;
    }
  }
  return false;
}

static bool parse_number(JsonCursor *c, double *out_num, bool *out_is_int,
                         int64_t *out_int) {
  skip_ws(c);
  if (c->p >= c->end)
    return false;
  const char *start = c->p;
  bool neg = false;
  if (*c->p == '-') {
    neg = true;
    ++c->p;
  }
  if (c->p >= c->end || *c->p < '0' || *c->p > '9')
    return false;
  bool is_int = true;
  uint64_t acc = 0;
  bool int_overflow = false;
  if (*c->p == '0') {
    ++c->p;
    if (c->p < c->end && *c->p >= '0' && *c->p <= '9')
      return false;
  } else {
    while (c->p < c->end && *c->p >= '0' && *c->p <= '9') {
      const uint64_t d = (uint64_t)(*c->p - '0');
      if (acc > (uint64_t)INT64_MAX / 10 ||
          (acc == (uint64_t)INT64_MAX / 10 &&
           d > (uint64_t)INT64_MAX % 10 + (neg ? 1U : 0U)))
        int_overflow = true;
      else
        acc = acc * 10 + d;
      ++c->p;
    }
  }
  if (c->p < c->end && *c->p == '.') {
    is_int = false;
    ++c->p;
    if (c->p >= c->end || *c->p < '0' || *c->p > '9')
      return false;
    while (c->p < c->end && *c->p >= '0' && *c->p <= '9')
      ++c->p;
  }
  if (c->p < c->end && (*c->p == 'e' || *c->p == 'E')) {
    is_int = false;
    ++c->p;
    if (c->p < c->end && (*c->p == '+' || *c->p == '-'))
      ++c->p;
    if (c->p >= c->end || *c->p < '0' || *c->p > '9')
      return false;
    while (c->p < c->end && *c->p >= '0' && *c->p <= '9')
      ++c->p;
  }
  const size_t n = (size_t)(c->p - start);
  if (n == 0 || n >= 64)
    return false;
  char tmp[64];
  SDL_memcpy(tmp, start, n);
  tmp[n] = '\0';
  char *endptr = NULL;
  const double val = strtod(tmp, &endptr);
  if (endptr != tmp + n || !isfinite(val))
    return false;
  if (out_num)
    *out_num = val;
  if (out_is_int)
    *out_is_int = is_int && !int_overflow;
  if (out_int) {
    if (is_int && !int_overflow)
      *out_int =
          neg ? (acc == (uint64_t)INT64_MAX + 1U ? INT64_MIN : -(int64_t)acc)
              : (int64_t)acc;
    else
      *out_int = 0;
  }
  return true;
}

static bool parse_int_range(JsonCursor *c, int min_v, int max_v, int *out) {
  bool is_int = false;
  int64_t v = 0;
  if (!parse_number(c, NULL, &is_int, &v) || !is_int || v < min_v || v > max_v)
    return false;
  *out = (int)v;
  return true;
}

static bool skip_value(JsonCursor *c, int depth);

static bool skip_array(JsonCursor *c, int depth) {
  if (depth > ATLAS_JSON_MAX_DEPTH || !consume_char(c, '['))
    return false;
  skip_ws(c);
  if (c->p < c->end && *c->p == ']') {
    ++c->p;
    return true;
  }
  for (;;) {
    if (!skip_value(c, depth + 1))
      return false;
    skip_ws(c);
    if (c->p >= c->end)
      return false;
    if (*c->p == ']') {
      ++c->p;
      return true;
    }
    if (*c->p != ',')
      return false;
    ++c->p;
  }
}

static bool skip_object(JsonCursor *c, int depth) {
  if (depth > ATLAS_JSON_MAX_DEPTH || !consume_char(c, '{'))
    return false;
  skip_ws(c);
  if (c->p < c->end && *c->p == '}') {
    ++c->p;
    return true;
  }
  for (;;) {
    if (!parse_string(c, NULL, 0) || !consume_char(c, ':') ||
        !skip_value(c, depth + 1))
      return false;
    skip_ws(c);
    if (c->p >= c->end)
      return false;
    if (*c->p == '}') {
      ++c->p;
      return true;
    }
    if (*c->p != ',')
      return false;
    ++c->p;
  }
}

static bool skip_value(JsonCursor *c, int depth) {
  if (depth > ATLAS_JSON_MAX_DEPTH)
    return false;
  skip_ws(c);
  if (c->p >= c->end)
    return false;
  const char ch = *c->p;
  if (ch == '"')
    return parse_string(c, NULL, 0);
  if (ch == '{')
    return skip_object(c, depth + 1);
  if (ch == '[')
    return skip_array(c, depth + 1);
  if (ch == '-' || (ch >= '0' && ch <= '9'))
    return parse_number(c, NULL, NULL, NULL);
  if (c->end - c->p >= 4 && SDL_strncmp(c->p, "true", 4) == 0) {
    c->p += 4;
    return true;
  }
  if (c->end - c->p >= 5 && SDL_strncmp(c->p, "false", 5) == 0) {
    c->p += 5;
    return true;
  }
  if (c->end - c->p >= 4 && SDL_strncmp(c->p, "null", 4) == 0) {
    c->p += 4;
    return true;
  }
  return false;
}

static bool parse_pivot(JsonCursor *c, float *out_px, float *out_py) {
  double px = 0.0, py = 0.0;
  if (!consume_char(c, '[') || !parse_number(c, &px, NULL, NULL) ||
      !consume_char(c, ',') || !parse_number(c, &py, NULL, NULL) ||
      !consume_char(c, ']'))
    return false;
  if (px < 0.0 || px > 1.0 || py < 0.0 || py > 1.0)
    return false;
  *out_px = (float)px;
  *out_py = (float)py;
  return true;
}

static bool parse_frame_obj(JsonCursor *c, ParsedAtlasFrame *out, char *err,
                            size_t err_cap) {
  if (!consume_char(c, '{')) {
    set_err(err, err_cap, "Atlas frame entry is not an object");
    return false;
  }
  ParsedAtlasFrame f = {.pivot_x = 0.5f, .pivot_y = 0.5f};
  bool has_id = false, has_x = false, has_y = false, has_w = false,
       has_h = false, has_pivot = false;
  skip_ws(c);
  if (c->p < c->end && *c->p == '}') {
    set_err(err, err_cap, "Empty atlas frame object");
    return false;
  }
  for (;;) {
    char key[64];
    if (!parse_string(c, key, sizeof(key)) || !consume_char(c, ':')) {
      set_err(err, err_cap, "Malformed atlas frame key");
      return false;
    }
    if (SDL_strcmp(key, "id") == 0) {
      if (has_id || !parse_string(c, f.id, sizeof(f.id)) ||
          !studio_anim_frame_id_valid(f.id)) {
        set_err(err, err_cap, "Invalid or duplicate frame ID");
        return false;
      }
      has_id = true;
    } else if (SDL_strcmp(key, "x") == 0) {
      if (has_x || !parse_int_range(c, 0, INT_MAX, &f.x)) {
        set_err(err, err_cap, "Invalid frame X coordinate");
        return false;
      }
      has_x = true;
    } else if (SDL_strcmp(key, "y") == 0) {
      if (has_y || !parse_int_range(c, 0, INT_MAX, &f.y)) {
        set_err(err, err_cap, "Invalid frame Y coordinate");
        return false;
      }
      has_y = true;
    } else if (SDL_strcmp(key, "w") == 0) {
      if (has_w || !parse_int_range(c, 1, INT_MAX, &f.w)) {
        set_err(err, err_cap, "Invalid frame width");
        return false;
      }
      has_w = true;
    } else if (SDL_strcmp(key, "h") == 0) {
      if (has_h || !parse_int_range(c, 1, INT_MAX, &f.h)) {
        set_err(err, err_cap, "Invalid frame height");
        return false;
      }
      has_h = true;
    } else if (SDL_strcmp(key, "pivot") == 0) {
      if (has_pivot || !parse_pivot(c, &f.pivot_x, &f.pivot_y)) {
        set_err(err, err_cap, "Invalid frame pivot");
        return false;
      }
      has_pivot = true;
    } else {
      if (!skip_value(c, 2)) {
        set_err(err, err_cap, "Failed to read atlas frame field");
        return false;
      }
    }
    skip_ws(c);
    if (c->p >= c->end) {
      set_err(err, err_cap, "Unterminated atlas frame object");
      return false;
    }
    if (*c->p == '}') {
      ++c->p;
      break;
    }
    if (*c->p != ',') {
      set_err(err, err_cap, "Missing comma in atlas frame object");
      return false;
    }
    ++c->p;
  }
  if (!has_id || !has_x || !has_y || !has_w || !has_h) {
    set_err(err, err_cap, "Missing required atlas frame field (id/x/y/w/h)");
    return false;
  }
  *out = f;
  return true;
}

static bool parse_atlas_json(const char *data, size_t len, ParsedAtlas *out,
                             char *err, size_t err_cap) {
  SDL_memset(out, 0, sizeof(*out));
  JsonCursor c = {.p = data, .end = data + len};
  if (!consume_char(&c, '{')) {
    set_err(err, err_cap, "Atlas JSON object not found");
    return false;
  }
  bool has_format = false, has_image = false, has_frames = false;
  bool has_cell_w = false, has_cell_h = false, has_margin = false,
       has_spacing = false;
  skip_ws(&c);
  if (c.p < c.end && *c.p == '}') {
    set_err(err, err_cap, "Empty atlas JSON file");
    return false;
  }
  for (;;) {
    char key[64];
    if (!parse_string(&c, key, sizeof(key)) || !consume_char(&c, ':')) {
      set_err(err, err_cap, "Malformed atlas JSON key");
      return false;
    }
    if (SDL_strcmp(key, "format") == 0) {
      char fmt[64];
      if (has_format || !parse_string(&c, fmt, sizeof(fmt)) ||
          SDL_strcmp(fmt, "mathot-atlas-v1") != 0) {
        set_err(err, err_cap, "Unsupported atlas format");
        return false;
      }
      has_format = true;
    } else if (SDL_strcmp(key, "image") == 0) {
      if (has_image || !parse_string(&c, out->image, sizeof(out->image)) ||
          !studio_anim_path_valid(out->image)) {
        set_err(err, err_cap, "Invalid or unsafe atlas image path");
        return false;
      }
      has_image = true;
    } else if (SDL_strcmp(key, "cell_w") == 0) {
      if (has_cell_w || !parse_int_range(&c, 0, INT_MAX, &out->cell_w)) {
        set_err(err, err_cap, "Invalid cell_w value");
        return false;
      }
      has_cell_w = true;
    } else if (SDL_strcmp(key, "cell_h") == 0) {
      if (has_cell_h || !parse_int_range(&c, 0, INT_MAX, &out->cell_h)) {
        set_err(err, err_cap, "Invalid cell_h value");
        return false;
      }
      has_cell_h = true;
    } else if (SDL_strcmp(key, "margin") == 0) {
      if (has_margin || !parse_int_range(&c, 0, INT_MAX, &out->margin)) {
        set_err(err, err_cap, "Invalid margin value");
        return false;
      }
      has_margin = true;
    } else if (SDL_strcmp(key, "spacing") == 0) {
      if (has_spacing || !parse_int_range(&c, 0, INT_MAX, &out->spacing)) {
        set_err(err, err_cap, "Invalid spacing value");
        return false;
      }
      has_spacing = true;
    } else if (SDL_strcmp(key, "frames") == 0) {
      if (has_frames || !consume_char(&c, '[')) {
        set_err(err, err_cap, "Malformed atlas frames array");
        return false;
      }
      has_frames = true;
      skip_ws(&c);
      if (c.p < c.end && *c.p == ']') {
        ++c.p;
      } else {
        for (;;) {
          if (out->frame_count >= STUDIO_ATLAS_MAX_FRAMES) {
            set_err(err, err_cap, "Atlas frame limit exceeded");
            return false;
          }
          ParsedAtlasFrame f = {0};
          if (!parse_frame_obj(&c, &f, err, err_cap))
            return false;
          for (int k = 0; k < out->frame_count; ++k) {
            if (SDL_strcmp(out->frames[k].id, f.id) == 0) {
              set_err(err, err_cap, "Duplicate frame ID in atlas");
              return false;
            }
          }
          out->frames[out->frame_count++] = f;
          skip_ws(&c);
          if (c.p >= c.end) {
            set_err(err, err_cap, "Unterminated atlas frames array");
            return false;
          }
          if (*c.p == ']') {
            ++c.p;
            break;
          }
          if (*c.p != ',') {
            set_err(err, err_cap, "Missing comma in atlas frames array");
            return false;
          }
          ++c.p;
        }
      }
    } else {
      if (!skip_value(&c, 1)) {
        set_err(err, err_cap, "Failed to read atlas JSON value");
        return false;
      }
    }
    skip_ws(&c);
    if (c.p >= c.end) {
      set_err(err, err_cap, "Unterminated atlas JSON object");
      return false;
    }
    if (*c.p == '}') {
      ++c.p;
      break;
    }
    if (*c.p != ',') {
      set_err(err, err_cap, "Missing comma in atlas JSON object");
      return false;
    }
    ++c.p;
  }
  skip_ws(&c);
  if (c.p != c.end) {
    set_err(err, err_cap, "Unexpected trailing characters in atlas JSON");
    return false;
  }
  if (!has_format || !has_image || !has_frames) {
    set_err(err, err_cap, "Atlasta zorunlu alan eksik (format/image/frames)");
    return false;
  }
  return true;
}

static bool read_file_alloc(const char *path, char **out_buf, size_t *out_len) {
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return false;
  if (fseek(fp, 0, SEEK_END) != 0) {
    fclose(fp);
    return false;
  }
  const long sz = ftell(fp);
  if (sz <= 0 || sz > ATLAS_MAX_FILE_BYTES || fseek(fp, 0, SEEK_SET) != 0) {
    fclose(fp);
    return false;
  }
  char *buf = (char *)SDL_malloc((size_t)sz + 1);
  if (!buf) {
    fclose(fp);
    return false;
  }
  const size_t got = fread(buf, 1, (size_t)sz, fp);
  const bool ok = got == (size_t)sz && !ferror(fp);
  fclose(fp);
  if (!ok) {
    SDL_free(buf);
    return false;
  }
  buf[got] = '\0';
  *out_buf = buf;
  *out_len = got;
  return true;
}

static bool atlas_parent_dir(const char *path, char *out, size_t cap) {
  const char *slash = NULL;
  for (const char *p = path; *p; ++p)
    if (*p == '/' || *p == '\\')
      slash = p;
  if (!slash)
    return SDL_snprintf(out, cap, ".") < (int)cap;
  const size_t n = (size_t)(slash - path);
  if (n == 0)
    return SDL_snprintf(out, cap, "/") < (int)cap;
  if (n >= cap)
    return false;
  SDL_memcpy(out, path, n);
  out[n] = '\0';
  return true;
}

static bool resolve_atlas_image_disk_path(const char *atlas_disk_path,
                                          const char *image_rel, char *out,
                                          size_t cap) {
  char dir[1280];
  if (!atlas_parent_dir(atlas_disk_path, dir, sizeof(dir)))
    return false;
  return SDL_snprintf(out, cap, "%s/%s", dir, image_rel) < (int)cap;
}

static bool resolve_atlas_image_rel(const char *atlas_rel_path,
                                    const char *image_rel, char *out,
                                    size_t cap) {
  const char *slash = SDL_strrchr(atlas_rel_path, '/');
  if (!slash)
    return SDL_snprintf(out, cap, "%s", image_rel) < (int)cap;
  const size_t dir_len = (size_t)(slash - atlas_rel_path);
  return SDL_snprintf(out, cap, "%.*s/%s", (int)dir_len, atlas_rel_path,
                      image_rel) < (int)cap;
}

static SDL_Surface *load_rgba_png(const char *path) {
  SDL_Surface *src = SDL_LoadPNG(path);
  if (!src)
    return NULL;
  SDL_Surface *rgba = SDL_ConvertSurface(src, SDL_PIXELFORMAT_RGBA32);
  SDL_DestroySurface(src);
  return rgba;
}

static bool parse_and_check_atlas_disk(const char *atlas_disk_path,
                                       ParsedAtlas *out_parsed,
                                       SDL_Surface **out_surface, char *err,
                                       size_t err_cap) {
  char *buf = NULL;
  size_t len = 0;
  if (!read_file_alloc(atlas_disk_path, &buf, &len)) {
    set_err(err, err_cap, "Failed to read atlas file");
    return false;
  }
  const bool parsed_ok = parse_atlas_json(buf, len, out_parsed, err, err_cap);
  SDL_free(buf);
  if (!parsed_ok)
    return false;
  char img_path[1400];
  if (!resolve_atlas_image_disk_path(atlas_disk_path, out_parsed->image,
                                     img_path, sizeof(img_path))) {
    set_err(err, err_cap, "Atlas PNG path is too long");
    return false;
  }
  SDL_Surface *surf = load_rgba_png(img_path);
  if (!surf || surf->w <= 0 || surf->h <= 0 || surf->pitch != surf->w * 4) {
    SDL_DestroySurface(surf);
    set_err(err, err_cap, "Atlas PNG file is missing or corrupt");
    return false;
  }
  for (int i = 0; i < out_parsed->frame_count; ++i) {
    const ParsedAtlasFrame *f = &out_parsed->frames[i];
    if ((int64_t)f->x + (int64_t)f->w > (int64_t)surf->w ||
        (int64_t)f->y + (int64_t)f->h > (int64_t)surf->h) {
      SDL_DestroySurface(surf);
      set_err(err, err_cap, "Atlas frame rectangle exceeds image bounds");
      return false;
    }
  }
  if (out_surface)
    *out_surface = surf;
  else
    SDL_DestroySurface(surf);
  return true;
}

bool studio_atlas_validate_file(const char *atlas_file_path, char *err_buf,
                                size_t err_cap) {
  if (!atlas_file_path || !atlas_file_path[0]) {
    set_err(err_buf, err_cap, "Invalid atlas path");
    return false;
  }
  ParsedAtlas *parsed = (ParsedAtlas *)SDL_calloc(1, sizeof(*parsed));
  if (!parsed) {
    set_err(err_buf, err_cap, "Out of memory");
    return false;
  }
  const bool ok = parse_and_check_atlas_disk(atlas_file_path, parsed, NULL,
                                             err_buf, err_cap);
  SDL_free(parsed);
  return ok;
}

static void release_atlas_frames(MtRenderer *renderer, StudioAtlas *at) {
  if (!at)
    return;
  if (at->sheet_texture.id && renderer)
    (void)mt_texture_release(renderer, at->sheet_texture);
  at->sheet_texture = (MtTexture){0};
  at->sheet_w = 0;
  at->sheet_h = 0;
  at->gpu_sheet_w = 0;
  at->gpu_sheet_h = 0;
  at->pad_px = 0;
  at->import_meta = mt_asset_import_meta_legacy();
  if (at->frames) {
    for (int i = 0; i < at->frame_count; ++i)
      at->frames[i].texture = (MtTexture){0};
    SDL_free(at->frames);
    at->frames = NULL;
  }
  at->frame_count = 0;
}

void studio_atlases_clear(Studio *s) {
  if (!s)
    return;
  for (int i = 0; i < s->atlas_count && i < STUDIO_ATLAS_MAX; ++i)
    release_atlas_frames(s->renderer, &s->atlases[i]);
  SDL_memset(s->atlases, 0, sizeof(s->atlases));
  s->atlas_count = 0;
  s->selected_atlas = -1;
  s->selected_atlas_frame = 0;
}

static bool has_atlas_suffix(const char *name) {
  const size_t len = SDL_strlen(name);
  if (len > 6 && SDL_strcasecmp(name + len - 6, ".atlas") == 0)
    return true;
  if (len > 11 && SDL_strcasecmp(name + len - 11, ".atlas.json") == 0)
    return true;
  return false;
}

static void atlas_short_name(const char *rel_path, char *out, size_t cap) {
  const char *base = rel_path;
  for (const char *p = rel_path; *p; ++p)
    if (*p == '/' || *p == '\\')
      base = p + 1;
  SDL_strlcpy(out, base, cap);
  size_t len = SDL_strlen(out);
  if (len > 11 && SDL_strcasecmp(out + len - 11, ".atlas.json") == 0)
    out[len - 11] = '\0';
  else if (len > 6 && SDL_strcasecmp(out + len - 6, ".atlas") == 0)
    out[len - 6] = '\0';
}

static bool full_project_path(const Studio *s, const char *rel, char *out,
                              size_t cap) {
  if (s->has_project && s->project_dir[0])
    return SDL_snprintf(out, cap, "%s/%s", s->project_dir, rel) < (int)cap;
  return SDL_snprintf(out, cap, "%s", rel) < (int)cap;
}

static void load_single_atlas(Studio *s, const char *sub_rel) {
  if (s->atlas_count >= STUDIO_ATLAS_MAX)
    return;
  char rel_path[MT_SCENE_ASSET_PATH_MAX];
  if (SDL_snprintf(rel_path, sizeof(rel_path), "assets/%s", sub_rel) >=
          (int)sizeof(rel_path) ||
      !studio_anim_atlas_path_valid(rel_path))
    return;
  for (int i = 0; i < s->atlas_count; ++i)
    if (SDL_strcmp(s->atlases[i].path, rel_path) == 0)
      return;
  char disk_path[1280];
  if (!full_project_path(s, rel_path, disk_path, sizeof(disk_path)))
    return;
  StudioAtlas *at = &s->atlases[s->atlas_count++];
  SDL_memset(at, 0, sizeof(*at));
  SDL_strlcpy(at->path, rel_path, sizeof(at->path));
  atlas_short_name(rel_path, at->name, sizeof(at->name));

  ParsedAtlas *parsed = (ParsedAtlas *)SDL_calloc(1, sizeof(*parsed));
  if (!parsed) {
    at->broken = true;
    SDL_strlcpy(at->error, "Out of memory", sizeof(at->error));
    return;
  }
  SDL_Surface *surf = NULL;
  if (!parse_and_check_atlas_disk(disk_path, parsed, &surf, at->error,
                                  sizeof(at->error))) {
    at->broken = true;
    SDL_free(parsed);
    return;
  }
  if (!resolve_atlas_image_rel(rel_path, parsed->image, at->image,
                               sizeof(at->image)) ||
      !studio_anim_path_valid(at->image)) {
    at->broken = true;
    SDL_strlcpy(at->error, "Invalid atlas image path", sizeof(at->error));
    SDL_DestroySurface(surf);
    SDL_free(parsed);
    return;
  }
  at->cell_w = parsed->cell_w;
  at->cell_h = parsed->cell_h;
  at->margin = parsed->margin;
  at->spacing = parsed->spacing;

  at->sheet_w = surf->w;
  at->sheet_h = surf->h;
  at->gpu_sheet_w = surf->w;
  at->gpu_sheet_h = surf->h;
  at->pad_px = 0;
  MtAssetImportMeta meta = mt_asset_import_meta_legacy();
  if (studio_get_asset_import_meta(s, at->image, &meta))
    at->import_meta = meta;
  else
    at->import_meta = mt_asset_import_meta_legacy();
  const MtTextureCreateOptions tex_opts =
      studio_lib_texture_options(&at->import_meta);

  if (parsed->frame_count > 0) {
    at->frames = (StudioAtlasFrame *)SDL_calloc((size_t)parsed->frame_count,
                                                sizeof(StudioAtlasFrame));
    if (!at->frames) {
      at->broken = true;
      SDL_strlcpy(at->error, "Failed to allocate frame array",
                  sizeof(at->error));
      SDL_DestroySurface(surf);
      SDL_free(parsed);
      return;
    }

    const size_t row_bytes = (size_t)surf->w * 4U;
    uint8_t *tight_src = NULL;
    uint8_t *src_rgba = (uint8_t *)surf->pixels;
    if (surf->pitch != (int)row_bytes) {
      tight_src = (uint8_t *)SDL_malloc(row_bytes * (size_t)surf->h);
      if (!tight_src) {
        release_atlas_frames(s->renderer, at);
        at->broken = true;
        SDL_strlcpy(at->error, "Out of memory during atlas upload",
                    sizeof(at->error));
        SDL_DestroySurface(surf);
        SDL_free(parsed);
        return;
      }
      for (int y = 0; y < surf->h; ++y)
        SDL_memcpy(tight_src + (size_t)y * row_bytes,
                   (const uint8_t *)surf->pixels +
                       (size_t)y * (size_t)surf->pitch,
                   row_bytes);
      src_rgba = tight_src;
    }

    /* Smooth 2D or mipped atlases extrude each frame border and run per-cell
     * alpha-aware RGB bleeding so minification/trilinear sampling never bleeds
     * neighbor frame colors or dark halos. */
    const bool want_pad =
        at->import_meta.profile == MT_ASSET_PROFILE_SMOOTH_2D ||
        at->import_meta.mip_mode == MT_ASSET_MIPS_ON;
    MtAtlasPlacedCell *placed = NULL;
    MtAtlasPadLayout pad_layout = {0};
    uint8_t *padded_rgba = NULL;
    bool used_padding = false;
    if (want_pad) {
      MtAtlasCellRect *cells = (MtAtlasCellRect *)SDL_calloc(
          (size_t)parsed->frame_count, sizeof(*cells));
      placed = (MtAtlasPlacedCell *)SDL_calloc((size_t)parsed->frame_count,
                                               sizeof(*placed));
      if (cells && placed) {
        for (int i = 0; i < parsed->frame_count; ++i) {
          cells[i] = (MtAtlasCellRect){
              .x = (uint32_t)parsed->frames[i].x,
              .y = (uint32_t)parsed->frames[i].y,
              .w = (uint32_t)parsed->frames[i].w,
              .h = (uint32_t)parsed->frames[i].h,
          };
        }
        static const uint32_t kPadTries[3] = {MT_ATLAS_DEFAULT_PAD_PX, 2U, 1U};
        MtAtlasPadSpec pad_spec = {
            .pad_px = MT_ATLAS_DEFAULT_PAD_PX,
            .align_px = 0U,
            .max_sheet_dim = MT_ATLAS_DEFAULT_MAX_DIM,
            .color_space = tex_opts.color_space,
            .alpha_mode = tex_opts.alpha_mode,
        };
        bool planned = false;
        for (size_t t = 0U; t < 3U; ++t) {
          pad_spec.pad_px = kPadTries[t];
          if (mt_atlas_pad_plan(
                  cells, (size_t)parsed->frame_count,
                  (MtMipExtent){(uint32_t)surf->w, (uint32_t)surf->h}, pad_spec,
                  placed, &pad_layout)) {
            planned = true;
            break;
          }
        }
        if (planned) {
          padded_rgba = (uint8_t *)SDL_malloc(pad_layout.sheet_bytes);
          if (padded_rgba &&
              mt_atlas_pad_build_rgba8(
                  &(MtAtlasPadBuildSpec){
                      .src_rgba = src_rgba,
                      .src_extent = {(uint32_t)surf->w, (uint32_t)surf->h},
                      .cells = cells,
                      .placed = placed,
                      .cell_count = (size_t)parsed->frame_count,
                      .spec = pad_spec,
                      .layout = pad_layout,
                  },
                  padded_rgba, pad_layout.sheet_bytes)) {
            used_padding = true;
          } else {
            SDL_free(padded_rgba);
            padded_rgba = NULL;
          }
        }
      }
      SDL_free(cells);
    }

    bool upload_ok = true;
    if (s->renderer) {
      if (used_padding) {
        upload_ok =
            mt_texture_create_ex(
                s->renderer,
                (MtImage){pad_layout.sheet_w, pad_layout.sheet_h, padded_rgba},
                tex_opts, &at->sheet_texture) == MT_SUCCESS;
      } else {
        upload_ok =
            mt_texture_create_ex(
                s->renderer,
                (MtImage){(unsigned)surf->w, (unsigned)surf->h, src_rgba},
                tex_opts, &at->sheet_texture) == MT_SUCCESS;
      }
    }
    SDL_free(padded_rgba);
    SDL_free(tight_src);

    if (!upload_ok) {
      SDL_free(placed);
      release_atlas_frames(s->renderer, at);
      at->broken = true;
      SDL_strlcpy(at->error, "Failed to upload atlas sheet texture",
                  sizeof(at->error));
    } else {
      if (used_padding) {
        at->gpu_sheet_w = (int)pad_layout.sheet_w;
        at->gpu_sheet_h = (int)pad_layout.sheet_h;
        at->pad_px = (int)pad_layout.pad_px;
      }
      const float inv_w = 1.0f / (float)surf->w;
      const float inv_h = 1.0f / (float)surf->h;
      for (int i = 0; i < parsed->frame_count; ++i) {
        const ParsedAtlasFrame *pf = &parsed->frames[i];
        StudioAtlasFrame *df = &at->frames[i];
        SDL_strlcpy(df->id, pf->id, sizeof(df->id));
        df->x = pf->x;
        df->y = pf->y;
        df->w = pf->w;
        df->h = pf->h;
        df->pivot_x = pf->pivot_x;
        df->pivot_y = pf->pivot_y;
        df->aspect = (float)pf->w / (float)pf->h;
        if (used_padding) {
          df->uv_min = (MtVec2){placed[i].u0, placed[i].v0};
          df->uv_max = (MtVec2){placed[i].u1, placed[i].v1};
        } else {
          df->uv_min = (MtVec2){(float)pf->x * inv_w, (float)pf->y * inv_h};
          df->uv_max = (MtVec2){(float)(pf->x + pf->w) * inv_w,
                                (float)(pf->y + pf->h) * inv_h};
        }
        df->texture = at->sheet_texture;
      }
      SDL_free(placed);
      at->frame_count = parsed->frame_count;
    }
  }
  SDL_DestroySurface(surf);
  SDL_free(parsed);
}

typedef struct {
  Studio *s;
  const char *root;
  const char *sub;
  int depth;
} AtlasScanCtx;

static void scan_atlas_dir(Studio *s, const char *root, const char *sub,
                           int depth);

static SDL_EnumerationResult SDLCALL scan_atlas_cb(void *userdata,
                                                   const char *dirname,
                                                   const char *fname) {
  AtlasScanCtx *ctx = (AtlasScanCtx *)userdata;
  if (ctx->s->atlas_count >= STUDIO_ATLAS_MAX)
    return SDL_ENUM_SUCCESS;
  if (SDL_strcmp(fname, ".") == 0 || SDL_strcmp(fname, "..") == 0)
    return SDL_ENUM_CONTINUE;
  char full[1280], rel[256];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", dirname, fname) >=
      (int)sizeof(full))
    return SDL_ENUM_CONTINUE;
  if (ctx->sub[0]) {
    if (SDL_snprintf(rel, sizeof(rel), "%s/%s", ctx->sub, fname) >=
        (int)sizeof(rel))
      return SDL_ENUM_CONTINUE;
  } else {
    SDL_strlcpy(rel, fname, sizeof(rel));
  }
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(full, &info))
    return SDL_ENUM_CONTINUE;
  if (info.type == SDL_PATHTYPE_DIRECTORY) {
    if (ctx->depth < 4)
      scan_atlas_dir(ctx->s, ctx->root, rel, ctx->depth + 1);
  } else if (has_atlas_suffix(fname)) {
    load_single_atlas(ctx->s, rel);
  }
  return SDL_ENUM_CONTINUE;
}

static void scan_atlas_dir(Studio *s, const char *root, const char *sub,
                           int depth) {
  char dir[1280];
  if (sub[0]) {
    if (SDL_snprintf(dir, sizeof(dir), "%s/%s", root, sub) >= (int)sizeof(dir))
      return;
  } else {
    SDL_strlcpy(dir, root, sizeof(dir));
  }
  AtlasScanCtx ctx = {.s = s, .root = root, .sub = sub, .depth = depth};
  (void)SDL_EnumerateDirectory(dir, scan_atlas_cb, &ctx);
}

void studio_atlases_reload(Studio *s) {
  if (!s)
    return;
  char prev_path[MT_SCENE_ASSET_PATH_MAX] = {0};
  char prev_fid[64] = {0};
  if (s->selected_atlas >= 0 && s->selected_atlas < s->atlas_count) {
    const StudioAtlas *prev = &s->atlases[s->selected_atlas];
    SDL_strlcpy(prev_path, prev->path, sizeof(prev_path));
    if (!prev->broken && prev->frames && s->selected_atlas_frame >= 0 &&
        s->selected_atlas_frame < prev->frame_count)
      SDL_strlcpy(prev_fid, prev->frames[s->selected_atlas_frame].id,
                  sizeof(prev_fid));
  }
  StudioAtlas prev_atlases[STUDIO_ATLAS_MAX];
  const int prev_count =
      s->atlas_count < STUDIO_ATLAS_MAX ? s->atlas_count : STUDIO_ATLAS_MAX;
  for (int i = 0; i < prev_count; ++i)
    prev_atlases[i] = s->atlases[i];
  SDL_memset(s->atlases, 0, sizeof(s->atlases));
  s->atlas_count = 0;
  s->selected_atlas = -1;
  s->selected_atlas_frame = 0;
  char dir[1280];
  if (!full_project_path(s, "assets", dir, sizeof(dir))) {
    for (int p = 0; p < prev_count; ++p)
      release_atlas_frames(s->renderer, &prev_atlases[p]);
    return;
  }
  scan_atlas_dir(s, dir, "", 0);
  /* Bozuk atlas yeniden yüklemesinde önceki geçerli önizlemeyi koru. */
  bool preserved_any = false;
  for (int i = 0; i < s->atlas_count; ++i) {
    StudioAtlas *cur = &s->atlases[i];
    if (!cur->broken)
      continue;
    for (int p = 0; p < prev_count; ++p) {
      StudioAtlas *pr = &prev_atlases[p];
      if (!pr->broken && pr->frame_count > 0 && pr->frames &&
          (!s->renderer || pr->sheet_texture.id != 0) &&
          SDL_strcmp(pr->path, cur->path) == 0) {
        release_atlas_frames(s->renderer, cur);
        cur->sheet_texture = pr->sheet_texture;
        cur->sheet_w = pr->sheet_w;
        cur->sheet_h = pr->sheet_h;
        cur->gpu_sheet_w = pr->gpu_sheet_w;
        cur->gpu_sheet_h = pr->gpu_sheet_h;
        cur->pad_px = pr->pad_px;
        cur->import_meta = pr->import_meta;
        cur->frames = pr->frames;
        cur->frame_count = pr->frame_count;
        cur->cell_w = pr->cell_w;
        cur->cell_h = pr->cell_h;
        cur->margin = pr->margin;
        cur->spacing = pr->spacing;
        SDL_strlcpy(cur->image, pr->image, sizeof(cur->image));
        cur->broken = false;
        cur->error[0] = '\0';
        pr->sheet_texture = (MtTexture){0};
        pr->frames = NULL;
        pr->frame_count = 0;
        preserved_any = true;
        break;
      }
    }
  }
  for (int p = 0; p < prev_count; ++p)
    release_atlas_frames(s->renderer, &prev_atlases[p]);
  if (preserved_any)
    studio_status(s,
                  "Broken atlas reimport ignored; previous preview preserved.");
  /* Deterministik sıralama (dosya sistemi sırasından bağımsız). */
  for (int i = 0; i < s->atlas_count; ++i) {
    for (int j = i + 1; j < s->atlas_count; ++j) {
      if (SDL_strcmp(s->atlases[i].path, s->atlases[j].path) > 0) {
        const StudioAtlas tmp = s->atlases[i];
        s->atlases[i] = s->atlases[j];
        s->atlases[j] = tmp;
      }
    }
  }
  if (prev_path[0]) {
    for (int i = 0; i < s->atlas_count; ++i) {
      if (SDL_strcmp(s->atlases[i].path, prev_path) == 0 &&
          !s->atlases[i].broken && s->atlases[i].frame_count > 0) {
        s->selected_atlas = i;
        s->selected_atlas_frame = 0;
        if (prev_fid[0]) {
          for (int k = 0; k < s->atlases[i].frame_count; ++k) {
            if (SDL_strcmp(s->atlases[i].frames[k].id, prev_fid) == 0) {
              s->selected_atlas_frame = k;
              break;
            }
          }
        }
        return;
      }
    }
  }
  for (int i = 0; i < s->atlas_count; ++i) {
    if (!s->atlases[i].broken && s->atlases[i].frame_count > 0) {
      s->selected_atlas = i;
      s->selected_atlas_frame = 0;
      return;
    }
  }
  s->selected_atlas = -1;
  s->selected_atlas_frame = 0;
}

static bool stage_copy_file(const char *src, const char *dst, char *out_tmp,
                            size_t cap) {
  for (int attempt = 0; attempt <= 32; ++attempt) {
    const int n = attempt == 0 ? SDL_snprintf(out_tmp, cap, "%s.tmp", dst)
                               : SDL_snprintf(out_tmp, cap, "%s.tmp.%d", dst,
                                              attempt - 1);
    if (n < 0 || (size_t)n >= cap)
      return false;
    FILE *fp = fopen(out_tmp, "wbx");
    if (!fp) {
      if (errno == EEXIST)
        continue;
      return false;
    }
    FILE *in = fopen(src, "rb");
    if (!in) {
      fclose(fp);
      (void)SDL_RemovePath(out_tmp);
      return false;
    }
    unsigned char chunk[4096];
    bool ok = true;
    for (;;) {
      const size_t r = fread(chunk, 1, sizeof(chunk), in);
      if (r > 0 && fwrite(chunk, 1, r, fp) != r) {
        ok = false;
        break;
      }
      if (r < sizeof(chunk)) {
        if (ferror(in))
          ok = false;
        break;
      }
    }
    fclose(in);
    const bool closed = fclose(fp) == 0;
    if (!ok || !closed) {
      (void)SDL_RemovePath(out_tmp);
      return false;
    }
    return true;
  }
  return false;
}

static bool pick_bak_file(const char *dst, char *out_bak, size_t cap) {
  for (int attempt = 0; attempt <= 32; ++attempt) {
    const int n = attempt == 0 ? SDL_snprintf(out_bak, cap, "%s.bak", dst)
                               : SDL_snprintf(out_bak, cap, "%s.bak.%d", dst,
                                              attempt - 1);
    if (n < 0 || (size_t)n >= cap)
      return false;
    if (!SDL_GetPathInfo(out_bak, NULL))
      return true;
  }
  return false;
}

static bool ensure_parent_dirs(const char *file_path) {
  char dir[1400];
  if (!atlas_parent_dir(file_path, dir, sizeof(dir)))
    return false;
  return SDL_CreateDirectory(dir);
}

bool studio_atlas_import(Studio *s, const char *src_atlas_path) {
  if (!s || !src_atlas_path || !src_atlas_path[0])
    return false;
  const char *base = src_atlas_path;
  for (const char *p = src_atlas_path; *p; ++p)
    if (*p == '/' || *p == '\\')
      base = p + 1;
  char rel_atlas[MT_SCENE_ASSET_PATH_MAX];
  if (!has_atlas_suffix(base) ||
      SDL_snprintf(rel_atlas, sizeof(rel_atlas), "assets/%s", base) >=
          (int)sizeof(rel_atlas) ||
      !studio_anim_atlas_path_valid(rel_atlas)) {
    studio_status(s, "Invalid atlas file name (.atlas or .atlas.json).");
    return false;
  }
  ParsedAtlas *parsed = (ParsedAtlas *)SDL_calloc(1, sizeof(*parsed));
  if (!parsed) {
    studio_status(s, "Out of memory during atlas import.");
    return false;
  }
  char err[128] = {0};
  if (!parse_and_check_atlas_disk(src_atlas_path, parsed, NULL, err,
                                  sizeof(err))) {
    SDL_free(parsed);
    char msg[192];
    SDL_snprintf(msg, sizeof(msg),
                 "Atlas rejected (%s); existing data preserved.",
                 err[0] ? err : "invalid format");
    studio_status(s, msg);
    return false;
  }
  char src_img[1400], dst_atlas[1400], dst_img[1400],
      rel_img[MT_SCENE_ASSET_PATH_MAX];
  if (!resolve_atlas_image_disk_path(src_atlas_path, parsed->image, src_img,
                                     sizeof(src_img)) ||
      !resolve_atlas_image_rel(rel_atlas, parsed->image, rel_img,
                               sizeof(rel_img)) ||
      !full_project_path(s, rel_atlas, dst_atlas, sizeof(dst_atlas)) ||
      !full_project_path(s, rel_img, dst_img, sizeof(dst_img))) {
    SDL_free(parsed);
    studio_status(s, "Atlas target path is too long.");
    return false;
  }
  SDL_free(parsed);

  if (!ensure_parent_dirs(dst_atlas) || !ensure_parent_dirs(dst_img)) {
    studio_status(s, "Failed to create atlas target directory.");
    return false;
  }

  /* İki dosyayı (PNG + atlas JSON) yedekleyerek atomik yerleştir. */
  const char *srcs[2] = {src_img, src_atlas_path};
  const char *dsts[2] = {dst_img, dst_atlas};
  char stage[2][1440] = {{0}};
  char bak[2][1440] = {{0}};
  bool need[2] = {SDL_strcmp(src_img, dst_img) != 0,
                  SDL_strcmp(src_atlas_path, dst_atlas) != 0};
  bool staged[2] = {false, false};
  bool had_orig[2] = {false, false};
  bool backed[2] = {false, false};
  bool committed[2] = {false, false};

  bool ok = true;
  for (int i = 0; ok && i < 2; ++i) {
    if (!need[i])
      continue;
    ok = stage_copy_file(srcs[i], dsts[i], stage[i], sizeof(stage[i]));
    staged[i] = ok;
  }
  for (int i = 0; ok && i < 2; ++i) {
    if (!need[i])
      continue;
    SDL_PathInfo info;
    had_orig[i] = SDL_GetPathInfo(dsts[i], &info);
    if (had_orig[i]) {
      if (info.type != SDL_PATHTYPE_FILE ||
          !pick_bak_file(dsts[i], bak[i], sizeof(bak[i])) ||
          !SDL_RenamePath(dsts[i], bak[i])) {
        ok = false;
        break;
      }
      backed[i] = true;
    }
    if (!SDL_RenamePath(stage[i], dsts[i])) {
      ok = false;
      break;
    }
    staged[i] = false;
    committed[i] = true;
  }
  if (!ok) {
    for (int i = 0; i < 2; ++i)
      if (staged[i])
        (void)SDL_RemovePath(stage[i]);
    for (int i = 1; i >= 0; --i) {
      if (backed[i])
        (void)SDL_RenamePath(bak[i], dsts[i]);
      else if (committed[i] && !had_orig[i])
        (void)SDL_RemovePath(dsts[i]);
    }
    studio_status(s, "Failed to write atlas atomically; existing files kept.");
    return false;
  }
  for (int i = 0; i < 2; ++i)
    if (backed[i])
      (void)SDL_RemovePath(bak[i]);

  const int prev_filter = s->filter;
  const int prev_offset = s->offset;
  char prev_asset[MT_SCENE_ASSET_PATH_MAX] = {0};
  if (s->selected_asset >= 0 && s->selected_asset < s->count)
    SDL_strlcpy(prev_asset, s->media[s->selected_asset].path,
                sizeof(prev_asset));

  studio_reload_assets(s);

  int img_idx = -1;
  int img_visible_pos = -1;
  int vis_count = 0;
  for (int i = 0; i < s->count; ++i) {
    const bool in_filter =
        (prev_filter == 0) || (prev_filter == 1 && !s->media[i].audio);
    if (!s->media[i].audio && !s->media[i].broken &&
        SDL_strcmp(s->media[i].path, rel_img) == 0) {
      img_idx = i;
      if (in_filter)
        img_visible_pos = vis_count;
    }
    if (in_filter)
      ++vis_count;
  }
  int prev_asset_idx = -1;
  if (prev_asset[0]) {
    for (int i = 0; i < s->count; ++i) {
      if (!s->media[i].audio && !s->media[i].broken &&
          SDL_strcmp(s->media[i].path, prev_asset) == 0) {
        prev_asset_idx = i;
        break;
      }
    }
  }
  s->filter = prev_filter;
  if ((prev_filter == 0 || prev_filter == 1) && img_visible_pos >= 0)
    s->offset = img_visible_pos;
  else
    s->offset = prev_offset;
  if (prev_asset_idx >= 0)
    s->selected_asset = prev_asset_idx;
  else if (img_idx >= 0)
    s->selected_asset = img_idx;

  const StudioAtlas *loaded = studio_atlas_find(s, rel_atlas);
  if (!loaded || loaded->broken) {
    studio_status(s, "Atlas loaded but validation failed.");
    return false;
  }
  for (int i = 0; i < s->atlas_count; ++i) {
    if (SDL_strcmp(s->atlases[i].path, rel_atlas) == 0) {
      if (s->atlases[i].frame_count > 0) {
        if (s->selected_atlas != i)
          s->selected_atlas_frame = 0;
        s->selected_atlas = i;
        if (s->selected_atlas_frame < 0 ||
            s->selected_atlas_frame >= s->atlases[i].frame_count)
          s->selected_atlas_frame = 0;
      }
      break;
    }
  }
  int missing_refs = 0;
  for (int c = 0; c < s->anim_bank.count; ++c) {
    const StudioAnimClip *clip = &s->anim_bank.clips[c];
    for (size_t j = 0; j < clip->count; ++j) {
      if (clip->sources[j].kind == STUDIO_ANIM_SRC_ATLAS_ID &&
          SDL_strcmp(clip->sources[j].data.atlas.atlas_path, rel_atlas) == 0 &&
          !studio_atlas_find_frame(s, rel_atlas,
                                   clip->sources[j].data.atlas.frame_id))
        ++missing_refs;
    }
  }
  char msg[192];
  if (missing_refs > 0)
    SDL_snprintf(msg, sizeof(msg),
                 "Atlas imported (%s); %d clip frame(s) missing (Diagnostics).",
                 loaded->name, missing_refs);
  else
    SDL_snprintf(msg, sizeof(msg), "Atlas imported: %s (%d frames).",
                 loaded->name, loaded->frame_count);
  studio_status(s, msg);
  return true;
}

const StudioAtlas *studio_atlas_find(const Studio *s, const char *atlas_path) {
  if (!s || !atlas_path || !atlas_path[0])
    return NULL;
  for (int i = 0; i < s->atlas_count && i < STUDIO_ATLAS_MAX; ++i)
    if (SDL_strcmp(s->atlases[i].path, atlas_path) == 0)
      return &s->atlases[i];
  return NULL;
}

const StudioAtlasFrame *studio_atlas_find_frame(const Studio *s,
                                                const char *atlas_path,
                                                const char *frame_id) {
  if (!frame_id || !frame_id[0])
    return NULL;
  const StudioAtlas *at = studio_atlas_find(s, atlas_path);
  if (!at || at->broken || !at->frames || at->frame_count <= 0)
    return NULL;
  for (int i = 0; i < at->frame_count; ++i)
    if (SDL_strcmp(at->frames[i].id, frame_id) == 0)
      return &at->frames[i];
  return NULL;
}

int studio_active_atlas_index(const Studio *s) {
  if (!s || s->atlas_count <= 0)
    return -1;
  if (s->selected_atlas >= 0 && s->selected_atlas < s->atlas_count &&
      !s->atlases[s->selected_atlas].broken &&
      s->atlases[s->selected_atlas].frame_count > 0)
    return s->selected_atlas;
  for (int i = 0; i < s->atlas_count && i < STUDIO_ATLAS_MAX; ++i)
    if (!s->atlases[i].broken && s->atlases[i].frame_count > 0)
      return i;
  return -1;
}

int studio_active_atlas_frame_index(const Studio *s, int atlas_index) {
  if (!s || atlas_index < 0 || atlas_index >= s->atlas_count)
    return -1;
  const StudioAtlas *at = &s->atlases[atlas_index];
  if (at->broken || !at->frames || at->frame_count <= 0)
    return -1;
  if (s->selected_atlas_frame >= 0 && s->selected_atlas_frame < at->frame_count)
    return s->selected_atlas_frame;
  return 0;
}

typedef struct {
  char value[64];
} AtlasIdSlot;

static bool id_already_used(const AtlasIdSlot *ids, int count,
                            const char *cand) {
  for (int i = 0; i < count; ++i)
    if (SDL_strcmp(ids[i].value, cand) == 0)
      return true;
  return false;
}

bool studio_atlas_slice_png(Studio *s, const char *rel_png, int cell_w,
                            int cell_h, int margin, int spacing, char *err_buf,
                            size_t err_cap) {
  if (!s || !rel_png || !rel_png[0] || !studio_anim_path_valid(rel_png)) {
    set_err(err_buf, err_cap, "Invalid PNG path for atlas slicing");
    return false;
  }
  if (cell_w <= 0 || cell_h <= 0 || margin < 0 || spacing < 0) {
    set_err(err_buf, err_cap,
            "Invalid grid parameters (cell>0, margin/spacing>=0)");
    return false;
  }
  char disk_png[1400];
  if (!full_project_path(s, rel_png, disk_png, sizeof(disk_png))) {
    set_err(err_buf, err_cap, "Atlas PNG path is too long");
    return false;
  }
  SDL_Surface *surf = load_rgba_png(disk_png);
  if (!surf || surf->w <= 0 || surf->h <= 0) {
    SDL_DestroySurface(surf);
    set_err(err_buf, err_cap, "Atlas PNG file is missing or corrupt");
    return false;
  }
  const int w = surf->w;
  const int h = surf->h;
  SDL_DestroySurface(surf);
  if ((int64_t)margin + cell_w > w || (int64_t)margin + cell_h > h) {
    set_err(err_buf, err_cap, "Grid cell and margin exceed PNG dimensions");
    return false;
  }
  const int64_t step_x = (int64_t)cell_w + (int64_t)spacing;
  const int64_t step_y = (int64_t)cell_h + (int64_t)spacing;
  const int cols = (int)(((int64_t)w - margin - cell_w) / step_x) + 1;
  const int rows = (int)(((int64_t)h - margin - cell_h) / step_y) + 1;
  const int64_t total64 = (int64_t)cols * (int64_t)rows;
  if (cols <= 0 || rows <= 0 || total64 <= 0 ||
      total64 > STUDIO_ATLAS_MAX_FRAMES) {
    set_err(err_buf, err_cap, "Sliced frame count out of allowed range");
    return false;
  }
  const int total = (int)total64;

  /* Hedef <png_koku>.atlas.json yolunu olustur. */
  char rel_atlas[MT_SCENE_ASSET_PATH_MAX];
  const size_t plen = SDL_strlen(rel_png);
  const size_t stem_len =
      (plen > 4 && SDL_strcasecmp(rel_png + plen - 4, ".png") == 0) ? (plen - 4)
                                                                    : plen;
  if (stem_len + 12 >= sizeof(rel_atlas)) {
    set_err(err_buf, err_cap, "Target atlas path is too long");
    return false;
  }
  SDL_memcpy(rel_atlas, rel_png, stem_len);
  SDL_memcpy(rel_atlas + stem_len, ".atlas.json", 12);
  if (!studio_anim_atlas_path_valid(rel_atlas)) {
    set_err(err_buf, err_cap, "Target atlas path is invalid");
    return false;
  }
  const char *base_png = rel_png;
  for (const char *p = rel_png; *p; ++p)
    if (*p == '/' || *p == '\\')
      base_png = p + 1;
  for (const char *p = base_png; *p; ++p) {
    if (*p == '"' || *p == '\\' || (unsigned char)*p < 0x20U) {
      set_err(err_buf, err_cap, "Unsupported character in PNG file name");
      return false;
    }
  }
  char dst_atlas[1400];
  if (!full_project_path(s, rel_atlas, dst_atlas, sizeof(dst_atlas))) {
    set_err(err_buf, err_cap, "Target atlas disk path is too long");
    return false;
  }

  /* Mevcut atlas varsa kare kimliklerini indeks sirasiyla koru. */
  AtlasIdSlot *ids = SDL_calloc((size_t)total, sizeof(*ids));
  if (!ids) {
    set_err(err_buf, err_cap, "Out of memory");
    return false;
  }
  ParsedAtlas *existing = (ParsedAtlas *)SDL_calloc(1, sizeof(*existing));
  bool has_existing = false;
  if (existing && SDL_GetPathInfo(dst_atlas, NULL)) {
    char *ebuf = NULL;
    size_t elen = 0;
    if (read_file_alloc(dst_atlas, &ebuf, &elen)) {
      char ignore[128] = {0};
      has_existing =
          parse_atlas_json(ebuf, elen, existing, ignore, sizeof(ignore));
      SDL_free(ebuf);
    }
  }
  for (int i = 0; i < total; ++i) {
    if (has_existing && existing && i < existing->frame_count &&
        existing->frames[i].id[0] &&
        !id_already_used(ids, i, existing->frames[i].id)) {
      SDL_strlcpy(ids[i].value, existing->frames[i].id, sizeof(ids[i].value));
    } else {
      char cand[64];
      int suffix = i;
      for (;;) {
        SDL_snprintf(cand, sizeof(cand), "frame_%d", suffix);
        if (!id_already_used(ids, i, cand))
          break;
        ++suffix;
      }
      SDL_strlcpy(ids[i].value, cand, sizeof(ids[i].value));
    }
  }
  SDL_free(existing);

  /* Gecici dosyaya yaz ve yeniden okuyarak dogrula. */
  char tmp_path[1440] = {0};
  FILE *fp = NULL;
  for (int attempt = 0; attempt <= 32; ++attempt) {
    const int n =
        attempt == 0
            ? SDL_snprintf(tmp_path, sizeof(tmp_path), "%s.tmp", dst_atlas)
            : SDL_snprintf(tmp_path, sizeof(tmp_path), "%s.tmp.%d", dst_atlas,
                           attempt - 1);
    if (n < 0 || (size_t)n >= sizeof(tmp_path)) {
      SDL_free(ids);
      set_err(err_buf, err_cap, "Temporary atlas path too long");
      return false;
    }
    fp = fopen(tmp_path, "wbx");
    if (fp)
      break;
    if (errno != EEXIST) {
      SDL_free(ids);
      set_err(err_buf, err_cap, "Cannot create temporary atlas file");
      return false;
    }
  }
  if (!fp) {
    SDL_free(ids);
    set_err(err_buf, err_cap, "Cannot allocate temporary atlas file");
    return false;
  }
  bool wok = fprintf(fp,
                     "{\n  \"format\": \"mathot-atlas-v1\",\n"
                     "  \"image\": \"%s\",\n"
                     "  \"cell_w\": %d,\n  \"cell_h\": %d,\n"
                     "  \"margin\": %d,\n  \"spacing\": %d,\n"
                     "  \"frames\": [\n",
                     base_png, cell_w, cell_h, margin, spacing) >= 0;
  for (int r_i = 0; wok && r_i < rows; ++r_i) {
    for (int c_i = 0; wok && c_i < cols; ++c_i) {
      const int idx = r_i * cols + c_i;
      const int fx = margin + c_i * (cell_w + spacing);
      const int fy = margin + r_i * (cell_h + spacing);
      wok = fprintf(fp,
                    "    {\"id\": \"%s\", \"x\": %d, \"y\": %d, "
                    "\"w\": %d, \"h\": %d}%s\n",
                    ids[idx].value, fx, fy, cell_w, cell_h,
                    (idx + 1 < total) ? "," : "") >= 0;
    }
  }
  if (wok)
    wok = fputs("  ]\n}\n", fp) >= 0;
  const bool flushed = wok && fflush(fp) == 0;
  const bool closed = fclose(fp) == 0;
  SDL_free(ids);
  if (!flushed || !closed ||
      !studio_atlas_validate_file(tmp_path, err_buf, err_cap)) {
    (void)SDL_RemovePath(tmp_path);
    return false;
  }

  /* Mevcut dosyayi yedekle ve atomik yer degistir; hatada geri al. */
  char bak_path[1440] = {0};
  const bool had_orig = SDL_GetPathInfo(dst_atlas, NULL);
  if (had_orig) {
    if (!pick_bak_file(dst_atlas, bak_path, sizeof(bak_path)) ||
        !SDL_RenamePath(dst_atlas, bak_path)) {
      (void)SDL_RemovePath(tmp_path);
      set_err(err_buf, err_cap, "Failed to back up existing atlas file");
      return false;
    }
  }
  if (!SDL_RenamePath(tmp_path, dst_atlas)) {
    (void)SDL_RemovePath(tmp_path);
    if (had_orig)
      (void)SDL_RenamePath(bak_path, dst_atlas);
    set_err(err_buf, err_cap, "Failed to replace atlas file atomically");
    return false;
  }
  if (had_orig)
    (void)SDL_RemovePath(bak_path);

  studio_atlases_reload(s);
  for (int i = 0; i < s->atlas_count; ++i) {
    if (SDL_strcmp(s->atlases[i].path, rel_atlas) == 0 &&
        !s->atlases[i].broken && s->atlases[i].frame_count > 0) {
      s->selected_atlas = i;
      s->selected_atlas_frame = 0;
      break;
    }
  }
  return true;
}
