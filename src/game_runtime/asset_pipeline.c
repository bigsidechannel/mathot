#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

void studio_asset_reg_init(StudioAssetRegistry *reg) {
  if (!reg)
    return;
  memset(reg, 0, sizeof *reg);
  reg->next_id = 1001ULL;
}

void studio_asset_reg_free(StudioAssetRegistry *reg) {
  if (!reg)
    return;
  SDL_free(reg->items);
  memset(reg, 0, sizeof *reg);
}

int studio_asset_reg_find_id(const StudioAssetRegistry *reg,
                             uint64_t asset_id) {
  if (!reg || asset_id == 0ULL)
    return -1;
  for (int i = 0; i < reg->count; ++i) {
    if (reg->items[i].asset_id == asset_id)
      return i;
  }
  return -1;
}

int studio_asset_reg_find_path(const StudioAssetRegistry *reg,
                               const char *rel_path) {
  if (!reg || !rel_path || !rel_path[0])
    return -1;
  for (int i = 0; i < reg->count; ++i) {
    if (strcmp(reg->items[i].rel_path, rel_path) == 0)
      return i;
  }
  return -1;
}

uint64_t studio_asset_reg_register(StudioAssetRegistry *reg,
                                   const char *rel_path, StudioAssetKind kind,
                                   uint64_t content_hash, int64_t mtime_ns) {
  if (!reg || !rel_path || !rel_path[0])
    return 0ULL;
  const int existing = studio_asset_reg_find_path(reg, rel_path);
  if (existing >= 0) {
    StudioAssetRecord *r = &reg->items[existing];
    r->kind = kind;
    r->content_hash = content_hash;
    r->mtime_ns = mtime_ns;
    r->missing = false;
    return r->asset_id;
  }
  if (reg->count >= reg->capacity) {
    int cap = reg->capacity > 0 ? reg->capacity * 2 : 16;
    StudioAssetRecord *next =
        SDL_realloc(reg->items, (size_t)cap * sizeof(StudioAssetRecord));
    if (!next)
      return 0ULL;
    reg->items = next;
    reg->capacity = cap;
  }
  if (reg->next_id == 0ULL)
    reg->next_id = 1001ULL;
  StudioAssetRecord *r = &reg->items[reg->count++];
  memset(r, 0, sizeof *r);
  r->asset_id = reg->next_id++;
  r->kind = kind;
  SDL_strlcpy(r->rel_path, rel_path, sizeof r->rel_path);
  r->content_hash = content_hash;
  r->mtime_ns = mtime_ns;
  r->import_meta = mt_asset_import_meta_legacy();
  return r->asset_id;
}

bool studio_asset_reg_relocate(StudioAssetRegistry *reg, uint64_t asset_id,
                               const char *new_rel_path) {
  const int idx = studio_asset_reg_find_id(reg, asset_id);
  if (idx < 0 || !new_rel_path || !new_rel_path[0])
    return false;
  const int conflict = studio_asset_reg_find_path(reg, new_rel_path);
  if (conflict >= 0 && conflict != idx)
    return false;
  SDL_strlcpy(reg->items[idx].rel_path, new_rel_path,
              sizeof reg->items[idx].rel_path);
  reg->items[idx].missing = false;
  return true;
}

bool studio_asset_reg_check_reimport(StudioAssetRegistry *reg,
                                     uint64_t asset_id, uint64_t new_hash,
                                     int64_t new_mtime_ns) {
  const int idx = studio_asset_reg_find_id(reg, asset_id);
  if (idx < 0)
    return false;
  StudioAssetRecord *r = &reg->items[idx];
  const bool changed =
      (r->content_hash != new_hash || r->mtime_ns != new_mtime_ns);
  if (changed) {
    r->content_hash = new_hash;
    r->mtime_ns = new_mtime_ns;
    r->dirty_reimport = true;
  }
  return changed;
}

void studio_asset_reg_mark_all_missing(StudioAssetRegistry *reg) {
  if (!reg)
    return;
  for (int i = 0; i < reg->count; ++i)
    reg->items[i].missing = true;
}

int studio_asset_reg_find_missing_by_hash(const StudioAssetRegistry *reg,
                                          StudioAssetKind kind,
                                          uint64_t content_hash) {
  if (!reg || content_hash == 0ULL)
    return -1;
  int found = -1;
  for (int i = 0; i < reg->count; ++i) {
    const StudioAssetRecord *r = &reg->items[i];
    if (!r->missing || r->kind != kind || r->content_hash != content_hash)
      continue;
    if (found >= 0)
      return -1; /* Belirsiz çoklu eşleşmeyi yeniden bağlama. */
    found = i;
  }
  return found;
}

int studio_asset_reg_count_missing(const StudioAssetRegistry *reg) {
  if (!reg)
    return 0;
  int n = 0;
  for (int i = 0; i < reg->count; ++i) {
    if (reg->items[i].missing)
      ++n;
  }
  return n;
}

bool studio_asset_reg_remove_path(StudioAssetRegistry *reg,
                                  const char *rel_path) {
  const int idx = studio_asset_reg_find_path(reg, rel_path);
  if (idx < 0)
    return false;
  for (int i = idx; i + 1 < reg->count; ++i)
    reg->items[i] = reg->items[i + 1];
  reg->count--;
  return true;
}

int studio_asset_reg_prune_missing(StudioAssetRegistry *reg) {
  if (!reg || reg->count <= 0)
    return 0;
  int dst = 0;
  int removed = 0;
  for (int i = 0; i < reg->count; ++i) {
    if (reg->items[i].missing) {
      ++removed;
      continue;
    }
    if (dst != i)
      reg->items[dst] = reg->items[i];
    ++dst;
  }
  reg->count = dst;
  return removed;
}

bool studio_asset_reg_set_import_meta(StudioAssetRegistry *reg,
                                      const char *rel_path,
                                      MtAssetImportMeta meta) {
  if (!reg || !rel_path || !rel_path[0] ||
      mt_asset_import_meta_validate(&meta, nullptr) != MT_SUCCESS)
    return false;
  const int idx = studio_asset_reg_find_path(reg, rel_path);
  if (idx < 0 || reg->items[idx].kind != STUDIO_ASSET_IMAGE)
    return false;
  meta.has_explicit = true;
  reg->items[idx].import_meta = meta;
  return true;
}

bool studio_asset_reg_get_import_meta(const StudioAssetRegistry *reg,
                                      const char *rel_path,
                                      MtAssetImportMeta *out_meta) {
  if (!reg || !rel_path || !rel_path[0] || !out_meta)
    return false;
  const int idx = studio_asset_reg_find_path(reg, rel_path);
  if (idx < 0 || reg->items[idx].kind != STUDIO_ASSET_IMAGE)
    return false;
  *out_meta = reg->items[idx].import_meta;
  return true;
}

uint64_t studio_asset_reg_import_meta_hash(const StudioAssetRegistry *reg) {
  uint64_t h = 14695981039346656037ULL;
  if (!reg || reg->count <= 0)
    return h;
  int *order = SDL_malloc((size_t)reg->count * sizeof(int));
  if (!order)
    return h;
  int n = 0;
  for (int i = 0; i < reg->count; ++i) {
    const StudioAssetRecord *r = &reg->items[i];
    if (!r->missing && r->kind == STUDIO_ASSET_IMAGE &&
        r->import_meta.has_explicit)
      order[n++] = i;
  }
  for (int i = 0; i < n; ++i) {
    for (int j = i + 1; j < n; ++j) {
      if (strcmp(reg->items[order[i]].rel_path, reg->items[order[j]].rel_path) >
          0) {
        const int tmp = order[i];
        order[i] = order[j];
        order[j] = tmp;
      }
    }
  }
  for (int k = 0; k < n; ++k) {
    const StudioAssetRecord *r = &reg->items[order[k]];
    const size_t plen = strlen(r->rel_path);
    for (size_t c = 0U; c <= plen; ++c) {
      h ^= (uint64_t)(unsigned char)r->rel_path[c];
      h *= 1099511628211ULL;
    }
    h = mt_asset_import_meta_hash(&r->import_meta, h);
  }
  SDL_free(order);
  return h;
}

bool studio_asset_reg_save(const StudioAssetRegistry *reg,
                           const char *meta_path) {
  if (!reg || !meta_path || !meta_path[0])
    return false;
  char tmp[1120];
  if (SDL_snprintf(tmp, sizeof tmp, "%s.tmp", meta_path) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = fprintf(fp, "mathot-assets-v1\nnext=%llu\n",
                    (unsigned long long)reg->next_id) >= 0;
  for (int i = 0; ok && i < reg->count; ++i) {
    const StudioAssetRecord *r = &reg->items[i];
    ok = fprintf(fp, "asset=%llu|%d|%llu|%lld|%s\n",
                 (unsigned long long)r->asset_id, (int)r->kind,
                 (unsigned long long)r->content_hash, (long long)r->mtime_ns,
                 r->rel_path) >= 0;
  }
  for (int i = 0; ok && i < reg->count; ++i) {
    const StudioAssetRecord *r = &reg->items[i];
    if (r->kind != STUDIO_ASSET_IMAGE || !r->import_meta.has_explicit)
      continue;
    char imp_line[MT_ASSET_META_LINE_MAX];
    size_t imp_len = 0U;
    if (mt_asset_import_format_line(r->asset_id, &r->import_meta,
                                    (MtAssetTextOut){.buf = imp_line,
                                                     .cap = sizeof imp_line,
                                                     .out_len = &imp_len},
                                    nullptr) != MT_SUCCESS) {
      ok = false;
      break;
    }
    ok = fprintf(fp, "%s\n", imp_line) >= 0;
  }
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, meta_path)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

static bool reg_only_ws(const char *p) {
  while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
    ++p;
  return *p == '\0';
}

static bool reg_path_valid(const char *path) {
  if (!path || !path[0] || strpbrk(path, "|\\\r\n") != NULL || path[0] == '/')
    return false;
  const char *p = path;
  while (*p) {
    const char *sl = strchr(p, '/');
    const size_t len = sl ? (size_t)(sl - p) : strlen(p);
    if (len == 0u || (len == 1u && p[0] == '.') ||
        (len == 2u && p[0] == '.' && p[1] == '.'))
      return false;
    if (!sl)
      break;
    p = sl + 1;
  }
  return true;
}

static bool reg_next_line(const char *raw, size_t size, size_t *cursor,
                          char *out, size_t cap) {
  if (*cursor >= size)
    return false;
  const size_t start = *cursor;
  size_t end = start;
  while (end < size && raw[end] != '\n')
    ++end;
  *cursor = end < size ? end + 1U : size;
  size_t len = end - start;
  if (len > 0U && raw[start + len - 1U] == '\r')
    --len;
  if (len >= cap) {
    out[0] = '\0';
    return false;
  }
  if (len > 0U)
    memcpy(out, raw + start, len);
  out[len] = '\0';
  return true;
}

int studio_asset_reg_load(StudioAssetRegistry *reg, const char *meta_path) {
  if (!reg || !meta_path || !meta_path[0])
    return -1;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(meta_path, &info))
    return 0;
  if (info.type != SDL_PATHTYPE_FILE || info.size < 0 ||
      info.size > 4LL * 1024LL * 1024LL)
    return -1;
  size_t fsz = 0U;
  char *raw = (char *)SDL_LoadFile(meta_path, &fsz);
  if (!raw)
    return -1;
  if (fsz == 0U || memchr(raw, '\0', fsz) != nullptr) {
    SDL_free(raw);
    return -1;
  }
  size_t cursor = 0U;
  char line[512];
  if (!reg_next_line(raw, fsz, &cursor, line, sizeof line) ||
      strcmp(line, "mathot-assets-v1") != 0) {
    SDL_free(raw);
    return -1;
  }
  StudioAssetRegistry parsed;
  studio_asset_reg_init(&parsed);
  bool ok = true;
  while (ok && cursor < fsz) {
    if (!reg_next_line(raw, fsz, &cursor, line, sizeof line)) {
      ok = false;
      break;
    }
    if (line[0] == '\0' || line[0] == '#')
      continue;
    if (strncmp(line, "next=", 5) == 0) {
      unsigned long long nxt = 0;
      int nread = 0;
      ok = sscanf(line + 5, "%llu%n", &nxt, &nread) == 1 && nxt > 0ULL &&
           reg_only_ws(line + 5 + nread);
      if (ok && nxt > parsed.next_id)
        parsed.next_id = (uint64_t)nxt;
    } else if (strncmp(line, "asset=", 6) == 0) {
      unsigned long long aid = 0, chash = 0;
      long long mt = 0;
      int kind = 0;
      int nread = 0;
      char path[192];
      if (sscanf(line + 6, "%llu|%d|%llu|%lld|%191[^\n]%n", &aid, &kind, &chash,
                 &mt, path, &nread) != 5 ||
          line[6 + nread] != '\0' || aid == 0ULL ||
          kind < (int)STUDIO_ASSET_IMAGE || kind > (int)STUDIO_ASSET_OTHER ||
          !reg_path_valid(path) ||
          studio_asset_reg_find_id(&parsed, (uint64_t)aid) >= 0 ||
          studio_asset_reg_find_path(&parsed, path) >= 0) {
        ok = false;
      } else {
        const uint64_t got = studio_asset_reg_register(
            &parsed, path, (StudioAssetKind)kind, (uint64_t)chash, (int64_t)mt);
        if (got == 0ULL) {
          ok = false;
        } else {
          parsed.items[parsed.count - 1].asset_id = (uint64_t)aid;
          if ((uint64_t)aid >= parsed.next_id)
            parsed.next_id = (uint64_t)aid + 1ULL;
        }
      }
    } else if (strncmp(line, "import=", 7) == 0) {
      uint64_t imp_id = 0ULL;
      MtAssetImportMeta imp_meta = mt_asset_import_meta_legacy();
      if (mt_asset_import_parse_line(line, &imp_id, &imp_meta, nullptr) !=
          MT_SUCCESS) {
        ok = false;
      } else {
        const int idx = studio_asset_reg_find_id(&parsed, imp_id);
        if (idx < 0 || parsed.items[idx].kind != STUDIO_ASSET_IMAGE ||
            parsed.items[idx].import_meta.has_explicit) {
          ok = false;
        } else {
          parsed.items[idx].import_meta = imp_meta;
        }
      }
    } else {
      ok = false;
    }
  }
  SDL_free(raw);
  if (!ok) {
    studio_asset_reg_free(&parsed);
    return -1;
  }
  studio_asset_reg_free(reg);
  *reg = parsed;
  return 1;
}

static int next_pow2(int v) {
  int p = 16;
  while (p < v && p < 8192)
    p *= 2;
  return p;
}

bool studio_atlas_pack_rects(StudioAtlasPackRect *rects, int count, int padding,
                             int *out_atlas_w, int *out_atlas_h) {
  if (!rects || count <= 0 || padding < 0)
    return false;
  int max_w = 0;
  int area = 0;
  for (int i = 0; i < count; ++i) {
    if (rects[i].w <= 0 || rects[i].h <= 0)
      return false;
    const int rw = rects[i].w + padding;
    const int rh = rects[i].h + padding;
    if (rw > max_w)
      max_w = rw;
    area += rw * rh;
  }
  int target_w = next_pow2(max_w);
  while (target_w * target_w < area && target_w < 4096)
    target_w *= 2;

  int cx = padding;
  int cy = padding;
  int shelf_h = 0;
  for (int i = 0; i < count; ++i) {
    if (cx + rects[i].w + padding > target_w) {
      cx = padding;
      cy += shelf_h + padding;
      shelf_h = 0;
    }
    rects[i].out_x = cx;
    rects[i].out_y = cy;
    cx += rects[i].w + padding;
    if (rects[i].h > shelf_h)
      shelf_h = rects[i].h;
  }
  if (out_atlas_w)
    *out_atlas_w = target_w;
  if (out_atlas_h)
    *out_atlas_h = next_pow2(cy + shelf_h + padding);
  return true;
}
