#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static const char kPakMagic[4] = {'M', 'P', 'A', 'K'};
enum { kPakVersionV1 = 1U };

uint64_t studio_pak_hash_bytes(const void *data, size_t n) {
  uint64_t h = 14695981039346656037ULL;
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

typedef struct {
  char magic[4];
  uint32_t version;
  uint32_t entry_count;
  uint32_t reserved;
} PakDiskHeader;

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

  PakDiskHeader hdr = {0};
  memcpy(hdr.magic, kPakMagic, 4);
  hdr.version = kPakVersionV1;
  hdr.entry_count = (uint32_t)count;

  bool ok = fwrite(&hdr, sizeof hdr, 1, fp) == 1;
  uint64_t data_offset =
      (uint64_t)sizeof(hdr) + (uint64_t)count * sizeof(StudioPakIndexEntry);
  for (int i = 0; ok && i < count; ++i) {
    if (!entries[i].path[0] || (entries[i].size > 0U && !entries[i].data)) {
      ok = false;
      break;
    }
    StudioPakIndexEntry idx = {0};
    SDL_strlcpy(idx.path, entries[i].path, sizeof idx.path);
    idx.offset = data_offset;
    idx.size = entries[i].size;
    idx.fnv1a_64 = studio_pak_hash_bytes(entries[i].data, entries[i].size);
    ok = fwrite(&idx, sizeof idx, 1, fp) == 1;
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
  PakDiskHeader hdr = {0};
  if (fread(&hdr, sizeof hdr, 1, fp) != 1 ||
      memcmp(hdr.magic, kPakMagic, 4) != 0 || hdr.version != kPakVersionV1 ||
      hdr.entry_count > 65536U) {
    fclose(fp);
    return -1;
  }
  if (hdr.entry_count > 0U) {
    out_index->entries =
        SDL_calloc(hdr.entry_count, sizeof(StudioPakIndexEntry));
    if (!out_index->entries ||
        fread(out_index->entries, sizeof(StudioPakIndexEntry), hdr.entry_count,
              fp) != hdr.entry_count) {
      SDL_free(out_index->entries);
      out_index->entries = NULL;
      fclose(fp);
      return -1;
    }
    out_index->count = (int)hdr.entry_count;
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
  const StudioPakIndexEntry *found = NULL;
  for (int i = 0; i < idx->count; ++i) {
    if (strcmp(idx->entries[i].path, entry_path) == 0) {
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
      fseek(fp, (long)found->offset, SEEK_SET) == 0 &&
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
