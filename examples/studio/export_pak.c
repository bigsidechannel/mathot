#ifndef _WIN32
#define _POSIX_C_SOURCE 200809L
#endif
#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>
#ifndef _WIN32
#include <sys/types.h>
#endif

static const char kPakMagic[4] = {'M', 'P', 'A', 'K'};
enum { kPakVersionV1 = 1U, kPakHdrBytes = 16U, kPakEntryBytes = 148U };

static int pak_seek64(FILE *fp, uint64_t offset) {
#ifdef _WIN32
  return _fseeki64(fp, (__int64)offset, SEEK_SET);
#else
  return fseeko(fp, (off_t)offset, SEEK_SET);
#endif
}

static void put_u32_le(unsigned char *p, uint32_t v) {
  p[0] = (unsigned char)(v & 0xFFU);
  p[1] = (unsigned char)((v >> 8) & 0xFFU);
  p[2] = (unsigned char)((v >> 16) & 0xFFU);
  p[3] = (unsigned char)((v >> 24) & 0xFFU);
}

static void put_u64_le(unsigned char *p, uint64_t v) {
  for (int i = 0; i < 8; ++i)
    p[i] = (unsigned char)((v >> (i * 8)) & 0xFFU);
}

static uint32_t get_u32_le(const unsigned char *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

static uint64_t get_u64_le(const unsigned char *p) {
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i)
    v |= (uint64_t)p[i] << (i * 8);
  return v;
}

static bool safe_pak_rel_path(const char *path, char *out, size_t cap) {
  if (!path || !path[0])
    return false;
  size_t len = strlen(path);
  if (len == 0 || len >= cap)
    return false;
  if (path[0] == '/' || path[0] == '\\')
    return false;
  for (size_t i = 0; i < len; ++i) {
    char ch = path[i];
    if (ch == '\\')
      ch = '/';
    if (ch == ':' && i == 1)
      return false;
    out[i] = ch;
  }
  out[len] = '\0';
  if (strstr(out, "../") != NULL || strcmp(out, "..") == 0 ||
      strstr(out, "/..") != NULL)
    return false;
  return true;
}

uint64_t studio_pak_hash_bytes(const void *data, size_t n) {
  uint64_t h = 14695981039346656037ULL;
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

bool studio_pak_write(const char *pak_path, const StudioPakInputEntry *entries,
                      int count) {
  if (!pak_path || !pak_path[0] || count < 0 || (count > 0 && !entries))
    return false;
  char tmp[1120];
  if (SDL_snprintf(tmp, sizeof tmp, "%s.tmp", pak_path) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;

  unsigned char hdr[kPakHdrBytes];
  memset(hdr, 0, sizeof hdr);
  memcpy(hdr, kPakMagic, 4);
  put_u32_le(hdr + 4, kPakVersionV1);
  put_u32_le(hdr + 8, (uint32_t)count);

  bool ok = fwrite(hdr, sizeof hdr, 1, fp) == 1;
  uint64_t data_offset =
      (uint64_t)kPakHdrBytes + (uint64_t)count * (uint64_t)kPakEntryBytes;
  for (int i = 0; ok && i < count; ++i) {
    char norm[128];
    if (!safe_pak_rel_path(entries[i].path, norm, sizeof norm) ||
        (entries[i].size > 0U && !entries[i].data)) {
      ok = false;
      break;
    }
    unsigned char rec[kPakEntryBytes];
    memset(rec, 0, sizeof rec);
    memcpy(rec, norm, strlen(norm));
    put_u64_le(rec + 128, data_offset);
    put_u32_le(rec + 136, entries[i].size);
    put_u64_le(rec + 140,
               studio_pak_hash_bytes(entries[i].data, entries[i].size));
    ok = fwrite(rec, sizeof rec, 1, fp) == 1;
    data_offset += entries[i].size;
  }
  for (int i = 0; ok && i < count; ++i) {
    if (entries[i].size > 0U)
      ok = fwrite(entries[i].data, 1, entries[i].size, fp) == entries[i].size;
  }
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, pak_path)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

int studio_pak_read_index(const char *pak_path, StudioPakIndex *out_index) {
  if (!pak_path || !pak_path[0] || !out_index)
    return -1;
  memset(out_index, 0, sizeof *out_index);
  FILE *fp = fopen(pak_path, "rb");
  if (!fp)
    return 0;
  unsigned char hdr[kPakHdrBytes];
  if (fread(hdr, sizeof hdr, 1, fp) != 1 || memcmp(hdr, kPakMagic, 4) != 0) {
    fclose(fp);
    return -1;
  }
  const uint32_t ver = get_u32_le(hdr + 4);
  const uint32_t count = get_u32_le(hdr + 8);
  if (ver != kPakVersionV1 || count > 65536U) {
    fclose(fp);
    return -1;
  }
  if (count > 0U) {
    out_index->entries = SDL_calloc(count, sizeof(StudioPakIndexEntry));
    if (!out_index->entries) {
      fclose(fp);
      return -1;
    }
    for (uint32_t i = 0; i < count; ++i) {
      unsigned char rec[kPakEntryBytes];
      if (fread(rec, sizeof rec, 1, fp) != 1) {
        SDL_free(out_index->entries);
        out_index->entries = NULL;
        fclose(fp);
        return -1;
      }
      rec[127] = '\0';
      char norm[128];
      if (!safe_pak_rel_path((const char *)rec, norm, sizeof norm)) {
        SDL_free(out_index->entries);
        out_index->entries = NULL;
        fclose(fp);
        return -1;
      }
      SDL_strlcpy(out_index->entries[i].path, norm,
                  sizeof out_index->entries[i].path);
      out_index->entries[i].offset = get_u64_le(rec + 128);
      out_index->entries[i].size = get_u32_le(rec + 136);
      out_index->entries[i].fnv1a_64 = get_u64_le(rec + 140);
    }
    out_index->count = (int)count;
  }
  fclose(fp);
  return 1;
}

void studio_pak_index_free(StudioPakIndex *idx) {
  if (!idx)
    return;
  SDL_free(idx->entries);
  memset(idx, 0, sizeof *idx);
}

bool studio_pak_extract_entry(const char *pak_path, const StudioPakIndex *idx,
                              const char *entry_path, void **out_data,
                              uint32_t *out_size) {
  if (!pak_path || !idx || !entry_path || !out_data || !out_size)
    return false;
  *out_data = NULL;
  *out_size = 0U;
  char norm[128];
  if (!safe_pak_rel_path(entry_path, norm, sizeof norm))
    return false;
  const StudioPakIndexEntry *found = NULL;
  for (int i = 0; i < idx->count; ++i) {
    if (strcmp(idx->entries[i].path, norm) == 0) {
      found = &idx->entries[i];
      break;
    }
  }
  if (!found)
    return false;
  FILE *fp = fopen(pak_path, "rb");
  if (!fp)
    return false;
  void *buf = SDL_malloc(found->size > 0U ? found->size : 1U);
  if (!buf) {
    fclose(fp);
    return false;
  }
  bool ok =
      pak_seek64(fp, found->offset) == 0 &&
      (found->size == 0U || fread(buf, 1, found->size, fp) == found->size);
  fclose(fp);
  if (!ok || studio_pak_hash_bytes(buf, found->size) != found->fnv1a_64) {
    SDL_free(buf);
    return false;
  }
  *out_data = buf;
  *out_size = found->size;
  return true;
}

static bool ensure_parent_dirs(const char *full_path) {
  char buf[1280];
  SDL_strlcpy(buf, full_path, sizeof buf);
  for (char *p = buf + 1; *p; ++p) {
    if (*p == '/' || *p == '\\') {
      const char saved = *p;
      *p = '\0';
      (void)SDL_CreateDirectory(buf);
      *p = saved;
    }
  }
  return true;
}

bool studio_pak_unpack_to_dir(const char *pak_path, const char *dest_dir) {
  if (!pak_path || !pak_path[0] || !dest_dir || !dest_dir[0])
    return false;
  StudioPakIndex idx = {0};
  if (studio_pak_read_index(pak_path, &idx) != 1 || idx.count <= 0) {
    studio_pak_index_free(&idx);
    return false;
  }
  bool ok = SDL_CreateDirectory(dest_dir);
  for (int i = 0; ok && i < idx.count; ++i) {
    const StudioPakIndexEntry *e = &idx.entries[i];
    char norm[128];
    if (!safe_pak_rel_path(e->path, norm, sizeof norm)) {
      ok = false;
      break;
    }
    void *data = NULL;
    uint32_t sz = 0;
    if (!studio_pak_extract_entry(pak_path, &idx, norm, &data, &sz)) {
      ok = false;
      break;
    }
    char out_file[1280];
    if (SDL_snprintf(out_file, sizeof out_file, "%s/%s", dest_dir, norm) >=
        (int)sizeof out_file) {
      SDL_free(data);
      ok = false;
      break;
    }
    ensure_parent_dirs(out_file);
    ok = SDL_SaveFile(out_file, data ? data : "", sz);
    SDL_free(data);
  }
  studio_pak_index_free(&idx);
  return ok;
}
