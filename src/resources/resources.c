#include "internal.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

typedef struct Entry {
  struct Entry *next;
  MtBlob source;
  MtImage image;
  size_t references;
  MtAssetKind kind;
  bool libc_pixels;
  char path[];
} Entry;

typedef struct Owner {
  struct Owner *next;
  Entry *entry;
  MtAsset asset;
} Owner;

struct MtResources {
  const MtVfs *files;
  Entry *entries;
  Owner *owners;
  MtResourceStats stats;
};

static uint64_t next_id = 1;

MtResult mt_resources_create(const MtVfs *files, MtResources **out) {
  if (!files || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "create",
                   "Missing files or output");
  MtResources *resources = calloc(1, sizeof(*resources));
  if (!resources)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", "create",
                   "Allocation failed");
  resources->files = files;
  *out = resources;
  return MT_SUCCESS;
}

static void free_pixels(MtImage *image, bool libc_pixels) {
  if (libc_pixels)
    free(image->rgba);
  else
    stbi_image_free(image->rgba);
  *image = (MtImage){0};
}

static void discard(Entry *entry) {
  free_pixels(&entry->image, entry->libc_pixels);
  mt_blob_free(&entry->source);
  free(entry);
}

void mt_resources_destroy(MtResources *resources) {
  if (!resources)
    return;
  while (resources->owners) {
    Owner *owner = resources->owners;
    resources->owners = owner->next;
    free(owner);
  }
  while (resources->entries) {
    Entry *entry = resources->entries;
    resources->entries = entry->next;
    discard(entry);
  }
  free(resources);
}

static MtResult update(MtResources *resources, Entry *entry) {
  MtBlob next = {0};
  MtResult result = mt_vfs_read(resources->files, entry->path, &next);
  if (result != MT_SUCCESS)
    return result;
  if (entry->source.bytes && entry->source.size == next.size &&
      memcmp(entry->source.bytes, next.bytes, next.size) == 0) {
    mt_blob_free(&next);
    return MT_SUCCESS;
  }
  if (entry->kind == MT_ASSET_IMAGE) {
    MtImage decoded = {0};
    bool libc_pixels = false;
    if (mt_is_ktx2(next.bytes, next.size)) {
      MtResult ktx =
          mt_decode_ktx2(next.bytes, next.size, entry->path, &decoded);
      if (ktx != MT_SUCCESS) {
        mt_blob_free(&next);
        return ktx;
      }
      libc_pixels = true;
    } else {
      int width = 0, height = 0;
      uint8_t *rgba = NULL;
      if (next.size > 0 && next.size <= INT_MAX)
        rgba = stbi_load_from_memory(next.bytes, (int)next.size, &width,
                                     &height, NULL, STBI_rgb_alpha);
      if (!rgba) {
        mt_blob_free(&next);
        return MT_FAIL(NULL, MT_ERROR_IO, "resources", entry->path,
                       "Cannot decode PNG, JPEG or KTX2");
      }
      decoded = (MtImage){(unsigned)width, (unsigned)height, rgba};
    }
    free_pixels(&entry->image, entry->libc_pixels);
    entry->image = decoded;
    entry->libc_pixels = libc_pixels;
  }
  if (entry->source.bytes)
    resources->stats.reloaded++;
  mt_blob_free(&entry->source);
  entry->source = next;
  return MT_SUCCESS;
}

static Entry *lookup(const MtResources *resources, MtAsset asset) {
  if (resources && asset.id)
    for (const Owner *owner = resources->owners; owner; owner = owner->next)
      if (owner->asset.id == asset.id)
        return owner->entry;
  return NULL;
}

static MtResult own(MtResources *resources, Entry *entry, MtAsset *out) {
  if (!entry || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "retain",
                   "Invalid asset or output");
  Owner *owner = next_id ? malloc(sizeof(*owner)) : NULL;
  if (!owner)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", "retain",
                   "Cannot allocate owner");
  owner->asset.id = next_id++;
  owner->entry = entry;
  owner->next = resources->owners;
  resources->owners = owner;
  entry->references++;
  *out = owner->asset;
  return MT_SUCCESS;
}

MtResult mt_asset_acquire(MtResources *resources, const char *path,
                          MtAssetKind kind, MtAsset *out) {
  if (!resources || !path || !out ||
      (kind != MT_ASSET_IMAGE && kind != MT_ASSET_BYTES))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "acquire",
                   "Invalid asset request");
  for (Entry *entry = resources->entries; entry; entry = entry->next)
    if (entry->kind == kind && strcmp(path, entry->path) == 0)
      return own(resources, entry, out);
  size_t length = strlen(path);
  Entry *entry = length < SIZE_MAX - sizeof(*entry)
                     ? calloc(1, sizeof(*entry) + length + 1)
                     : NULL;
  if (!entry)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", path,
                   "Cannot allocate asset");
  for (size_t i = 0; i <= length; ++i)
    entry->path[i] = path[i];
  entry->kind = kind;
  MtResult result = update(resources, entry);
  if (result == MT_SUCCESS)
    result = own(resources, entry, out);
  if (result != MT_SUCCESS) {
    discard(entry);
    return result;
  }
  entry->next = resources->entries;
  resources->entries = entry;
  resources->stats.loaded++;
  return MT_SUCCESS;
}

MtResult mt_asset_retain(MtResources *resources, MtAsset asset, MtAsset *out) {
  return own(resources, lookup(resources, asset), out);
}

MtResult mt_asset_release(MtResources *resources, MtAsset asset) {
  Owner **link = resources ? &resources->owners : NULL;
  while (link && *link && (*link)->asset.id != asset.id)
    link = &(*link)->next;
  if (!link || !*link)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "release",
                   "Invalid asset owner");
  Owner *owner = *link;
  Entry *entry = owner->entry;
  *link = owner->next;
  free(owner);
  if (--entry->references == 0) {
    Entry **slot = &resources->entries;
    while (*slot != entry)
      slot = &(*slot)->next;
    *slot = entry->next;
    discard(entry);
    resources->stats.released++;
  }
  return MT_SUCCESS;
}

const MtImage *mt_asset_image(const MtResources *resources, MtAsset asset) {
  const Entry *entry = lookup(resources, asset);
  return entry && entry->kind == MT_ASSET_IMAGE ? &entry->image : NULL;
}

const MtBlob *mt_asset_bytes(const MtResources *resources, MtAsset asset) {
  const Entry *entry = lookup(resources, asset);
  return entry && entry->kind == MT_ASSET_BYTES ? &entry->source : NULL;
}

MtResult mt_resources_refresh(MtResources *resources) {
  if (!resources)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "refresh",
                   "Invalid store");
  MtResult first = MT_SUCCESS;
  for (Entry *entry = resources->entries; entry; entry = entry->next)
    if (entry->kind == MT_ASSET_IMAGE) {
      MtResult result = update(resources, entry);
      if (first == MT_SUCCESS)
        first = result;
    }
  return first;
}

MtResourceStats mt_resources_stats(const MtResources *resources) {
  return resources ? resources->stats : (MtResourceStats){0};
}
