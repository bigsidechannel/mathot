#include "internal.h"
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <pthread.h>
#endif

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
  char *path;
} Entry;

typedef struct Owner {
  struct Owner *next;
  Entry *entry;
  MtAsset asset;
} Owner;

typedef struct AsyncJob {
  struct AsyncJob *next;
  MtAssetJob handle;
  const MtVfs *files;
  MtAssetKind kind;
  MtBlob source;
  MtImage image;
  MtResult status;
  bool libc_pixels;
  bool done;
  bool cancelled;
#ifdef _WIN32
  HANDLE thread;
  CRITICAL_SECTION lock;
#else
  pthread_t thread;
  pthread_mutex_t lock;
#endif
  char path[];
} AsyncJob;

struct MtResources {
  const MtVfs *files;
  Entry *entries;
  Owner *owners;
  AsyncJob *jobs;
  MtResourceStats stats;
};

static uint64_t next_id = 1;
static uint64_t next_job_id = 1;

static void lock_init(AsyncJob *job) {
#ifdef _WIN32
  InitializeCriticalSection(&job->lock);
#else
  pthread_mutex_init(&job->lock, NULL);
#endif
}

static void lock_destroy(AsyncJob *job) {
#ifdef _WIN32
  DeleteCriticalSection(&job->lock);
#else
  pthread_mutex_destroy(&job->lock);
#endif
}

static void lock_acquire(AsyncJob *job) {
#ifdef _WIN32
  EnterCriticalSection(&job->lock);
#else
  pthread_mutex_lock(&job->lock);
#endif
}

static void lock_release(AsyncJob *job) {
#ifdef _WIN32
  LeaveCriticalSection(&job->lock);
#else
  pthread_mutex_unlock(&job->lock);
#endif
}

static void thread_join(AsyncJob *job) {
#ifdef _WIN32
  WaitForSingleObject(job->thread, INFINITE);
  CloseHandle(job->thread);
#else
  pthread_join(job->thread, NULL);
#endif
}

static size_t image_bytes(MtImage img) {
  return (size_t)img.width * (size_t)img.height * 4u;
}

static size_t entry_bytes(const Entry *entry) {
  return entry->source.size + image_bytes(entry->image);
}

static void track_add(MtResources *resources, size_t bytes) {
  resources->stats.current_bytes += bytes;
  if (resources->stats.current_bytes > resources->stats.peak_bytes)
    resources->stats.peak_bytes = resources->stats.current_bytes;
}

static void track_sub(MtResources *resources, size_t bytes) {
  if (bytes <= resources->stats.current_bytes)
    resources->stats.current_bytes -= bytes;
  else
    resources->stats.current_bytes = 0;
}

static void free_pixels(MtImage *image, bool libc_pixels) {
  if (libc_pixels)
    free(image->rgba);
  else
    stbi_image_free(image->rgba);
  *image = (MtImage){0};
}

static MtResult decode_image_blob(const MtBlob *blob, const char *path,
                                  MtImage *out, bool *libc_pixels) {
  if (mt_is_ktx2(blob->bytes, blob->size)) {
    MtResult ktx = mt_decode_ktx2(blob->bytes, blob->size, path, out);
    if (ktx == MT_SUCCESS)
      *libc_pixels = true;
    return ktx;
  }
  int width = 0, height = 0;
  uint8_t *rgba = NULL;
  if (blob->size > 0 && blob->size <= INT_MAX)
    rgba = stbi_load_from_memory(blob->bytes, (int)blob->size, &width, &height,
                                 NULL, STBI_rgb_alpha);
  if (!rgba)
    return MT_FAIL(NULL, MT_ERROR_IO, "resources", path,
                   "Cannot decode PNG, JPEG or KTX2");
  *out = (MtImage){(unsigned)width, (unsigned)height, rgba};
  *libc_pixels = false;
  return MT_SUCCESS;
}

static void destroy_job(AsyncJob *job) {
  free_pixels(&job->image, job->libc_pixels);
  mt_blob_free(&job->source);
  lock_destroy(job);
  free(job);
}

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

static char *dup_str(const char *src) {
  if (!src)
    return NULL;
  const size_t length = strlen(src);
  char *copy = length < SIZE_MAX ? malloc(length + 1u) : NULL;
  if (!copy)
    return NULL;
  for (size_t i = 0; i <= length; ++i)
    copy[i] = src[i];
  return copy;
}

static void discard(Entry *entry) {
  free_pixels(&entry->image, entry->libc_pixels);
  mt_blob_free(&entry->source);
  free(entry->path);
  free(entry);
}

void mt_resources_destroy(MtResources *resources) {
  if (!resources)
    return;
  while (resources->jobs) {
    AsyncJob *job = resources->jobs;
    resources->jobs = job->next;
    lock_acquire(job);
    job->cancelled = true;
    lock_release(job);
    thread_join(job);
    destroy_job(job);
  }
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

static MtResult update(MtResources *resources, Entry *entry, bool tracked) {
  MtBlob next = {0};
  MtResult result = mt_vfs_read(resources->files, entry->path, &next);
  if (result != MT_SUCCESS)
    return result;
  if (entry->source.bytes && entry->source.size == next.size &&
      memcmp(entry->source.bytes, next.bytes, next.size) == 0) {
    mt_blob_free(&next);
    return MT_SUCCESS;
  }
  MtImage decoded = {0};
  bool libc_pixels = false;
  if (entry->kind == MT_ASSET_IMAGE) {
    result = decode_image_blob(&next, entry->path, &decoded, &libc_pixels);
    if (result != MT_SUCCESS) {
      mt_blob_free(&next);
      return result;
    }
  }
  const size_t old_bytes = tracked ? entry_bytes(entry) : 0;
  const size_t new_bytes = next.size + image_bytes(decoded);
  if (tracked)
    track_add(resources, new_bytes);
  if (entry->kind == MT_ASSET_IMAGE) {
    free_pixels(&entry->image, entry->libc_pixels);
    entry->image = decoded;
    entry->libc_pixels = libc_pixels;
  }
  if (entry->source.bytes)
    resources->stats.reloaded++;
  mt_blob_free(&entry->source);
  entry->source = next;
  if (tracked)
    track_sub(resources, old_bytes);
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

static Entry *find_entry(const MtResources *resources, const char *path,
                         MtAssetKind kind) {
  for (Entry *entry = resources->entries; entry; entry = entry->next)
    if (entry->kind == kind && strcmp(path, entry->path) == 0)
      return entry;
  return NULL;
}

static Entry *alloc_entry(const char *path, MtAssetKind kind) {
  Entry *entry = calloc(1, sizeof(*entry));
  if (!entry)
    return NULL;
  entry->path = dup_str(path);
  if (!entry->path) {
    free(entry);
    return NULL;
  }
  entry->kind = kind;
  return entry;
}

MtResult mt_asset_acquire(MtResources *resources, const char *path,
                          MtAssetKind kind, MtAsset *out) {
  if (!resources || !path || !out ||
      (kind != MT_ASSET_IMAGE && kind != MT_ASSET_BYTES))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "acquire",
                   "Invalid asset request");
  Entry *existing = find_entry(resources, path, kind);
  if (existing)
    return own(resources, existing, out);
  Entry *entry = alloc_entry(path, kind);
  if (!entry)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", path,
                   "Cannot allocate asset");
  MtResult result = update(resources, entry, false);
  if (result == MT_SUCCESS)
    result = own(resources, entry, out);
  if (result != MT_SUCCESS) {
    discard(entry);
    return result;
  }
  entry->next = resources->entries;
  resources->entries = entry;
  resources->stats.loaded++;
  track_add(resources, entry_bytes(entry));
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
    track_sub(resources, entry_bytes(entry));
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
      MtResult result = update(resources, entry, true);
      if (first == MT_SUCCESS)
        first = result;
    }
  return first;
}

MtResult mt_resources_relocate(MtResources *resources, MtAssetRelocate spec) {
  if (!resources || !spec.old_path || !spec.old_path[0] || !spec.new_path ||
      !spec.new_path[0])
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "relocate",
                   "Invalid relocate path");
  size_t match_count = 0;
  for (Entry *entry = resources->entries; entry; entry = entry->next) {
    if (strcmp(entry->path, spec.old_path) == 0)
      ++match_count;
  }
  if (match_count == 0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", spec.old_path,
                   "Relocate source not cached");
  if (strcmp(spec.old_path, spec.new_path) == 0)
    return MT_SUCCESS;
  for (Entry *entry = resources->entries; entry; entry = entry->next) {
    if (strcmp(entry->path, spec.new_path) == 0)
      return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources",
                     spec.new_path, "Relocate target already cached");
  }
  typedef struct {
    Entry *entry;
    char *copy;
  } RelocSlot;
  RelocSlot *slots = calloc(match_count, sizeof(*slots));
  if (!slots)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", "relocate",
                   "Cannot allocate relocate buffers");
  size_t idx = 0;
  for (Entry *entry = resources->entries; entry && idx < match_count;
       entry = entry->next) {
    if (strcmp(entry->path, spec.old_path) == 0) {
      char *copy = dup_str(spec.new_path);
      if (!copy) {
        for (size_t k = 0; k < idx; ++k)
          free(slots[k].copy);
        free(slots);
        return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", "relocate",
                       "Cannot allocate relocated path");
      }
      slots[idx].entry = entry;
      slots[idx].copy = copy;
      ++idx;
    }
  }
  for (size_t i = 0; i < idx; ++i) {
    if (slots[i].entry) {
      free(slots[i].entry->path);
      slots[i].entry->path = slots[i].copy;
    }
  }
  free(slots);
  return MT_SUCCESS;
}

const char *mt_asset_path(const MtResources *resources, MtAsset asset) {
  const Entry *entry = lookup(resources, asset);
  return entry ? entry->path : NULL;
}

bool mt_resources_is_cached(const MtResources *resources, const char *path,
                            MtAssetKind kind) {
  if (!resources || !path || !path[0] ||
      (kind != MT_ASSET_IMAGE && kind != MT_ASSET_BYTES))
    return false;
  return find_entry(resources, path, kind) != NULL;
}

MtResourceStats mt_resources_stats(const MtResources *resources) {
  return resources ? resources->stats : (MtResourceStats){0};
}

static void run_worker(AsyncJob *job) {
  lock_acquire(job);
  const bool early_cancel = job->cancelled;
  lock_release(job);
  if (early_cancel) {
    lock_acquire(job);
    job->done = true;
    lock_release(job);
    return;
  }
  MtBlob blob = {0};
  MtImage img = {0};
  bool libc_pixels = false;
  MtResult status = mt_vfs_read(job->files, job->path, &blob);
  if (status == MT_SUCCESS) {
    lock_acquire(job);
    const bool mid_cancel = job->cancelled;
    lock_release(job);
    if (!mid_cancel && job->kind == MT_ASSET_IMAGE)
      status = decode_image_blob(&blob, job->path, &img, &libc_pixels);
    else if (mid_cancel)
      status = MT_ERROR_IO;
  }
  lock_acquire(job);
  if (job->cancelled || status != MT_SUCCESS) {
    free_pixels(&img, libc_pixels);
    mt_blob_free(&blob);
    job->status = job->cancelled ? MT_SUCCESS : status;
  } else {
    job->source = blob;
    job->image = img;
    job->libc_pixels = libc_pixels;
    job->status = MT_SUCCESS;
  }
  job->done = true;
  lock_release(job);
}

#ifdef _WIN32
static DWORD WINAPI worker_entry(LPVOID arg) {
  run_worker((AsyncJob *)arg);
  return 0;
}
#else
static void *worker_entry(void *arg) {
  run_worker((AsyncJob *)arg);
  return NULL;
}
#endif

MtResult mt_asset_acquire_async(MtResources *resources, const char *path,
                                MtAssetKind kind, MtAssetJob *out) {
  if (!resources || !path || !out || !next_job_id ||
      (kind != MT_ASSET_IMAGE && kind != MT_ASSET_BYTES))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources",
                   "acquire_async", "Invalid async asset request");
  const size_t length = strlen(path);
  AsyncJob *job = length < SIZE_MAX - sizeof(*job)
                      ? calloc(1, sizeof(*job) + length + 1)
                      : NULL;
  if (!job)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", path,
                   "Cannot allocate async job");
  for (size_t i = 0; i <= length; ++i)
    job->path[i] = path[i];
  job->files = resources->files;
  job->kind = kind;
  job->handle.id = next_job_id++;
  lock_init(job);
#ifdef _WIN32
  job->thread = CreateThread(NULL, 0, worker_entry, job, 0, NULL);
  if (!job->thread) {
    destroy_job(job);
    return MT_FAIL(NULL, MT_ERROR_INTERNAL, "resources", path,
                   "Cannot start worker thread");
  }
#else
  if (pthread_create(&job->thread, NULL, worker_entry, job) != 0) {
    destroy_job(job);
    return MT_FAIL(NULL, MT_ERROR_INTERNAL, "resources", path,
                   "Cannot start worker thread");
  }
#endif
  job->next = resources->jobs;
  resources->jobs = job;
  *out = job->handle;
  return MT_SUCCESS;
}

static AsyncJob **find_job_link(MtResources *resources, MtAssetJob handle) {
  if (!resources || !handle.id)
    return NULL;
  AsyncJob **link = &resources->jobs;
  while (*link && (*link)->handle.id != handle.id)
    link = &(*link)->next;
  return *link ? link : NULL;
}

static MtResult commit_job(MtResources *resources, AsyncJob *job,
                           MtAsset *out) {
  if (job->status != MT_SUCCESS)
    return job->status;
  Entry *existing = find_entry(resources, job->path, job->kind);
  if (existing)
    return own(resources, existing, out);
  Entry *entry = alloc_entry(job->path, job->kind);
  if (!entry)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "resources", job->path,
                   "Cannot allocate asset");
  MtResult result = own(resources, entry, out);
  if (result != MT_SUCCESS) {
    discard(entry);
    return result;
  }
  entry->source = job->source;
  entry->image = job->image;
  entry->libc_pixels = job->libc_pixels;
  job->source = (MtBlob){0};
  job->image = (MtImage){0};
  job->libc_pixels = false;
  entry->next = resources->entries;
  resources->entries = entry;
  resources->stats.loaded++;
  track_add(resources, entry_bytes(entry));
  return MT_SUCCESS;
}

MtResult mt_asset_job_poll(MtResources *resources, MtAssetJob job,
                           MtJobState *state, MtAsset *out) {
  if (!state || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "job_poll",
                   "Missing state or output");
  AsyncJob **link = find_job_link(resources, job);
  if (!link)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "job_poll",
                   "Invalid async job handle");
  AsyncJob *item = *link;
  lock_acquire(item);
  const bool done = item->done;
  lock_release(item);
  if (!done) {
    *state = MT_JOB_PENDING;
    return MT_SUCCESS;
  }
  *link = item->next;
  thread_join(item);
  MtResult result = commit_job(resources, item, out);
  destroy_job(item);
  *state = result == MT_SUCCESS ? MT_JOB_READY : MT_JOB_FAILED;
  return result;
}

MtResult mt_asset_job_wait(MtResources *resources, MtAssetJob job,
                           MtAsset *out) {
  if (!out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "job_wait",
                   "Missing output");
  AsyncJob **link = find_job_link(resources, job);
  if (!link)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "job_wait",
                   "Invalid async job handle");
  AsyncJob *item = *link;
  *link = item->next;
  thread_join(item);
  MtResult result = commit_job(resources, item, out);
  destroy_job(item);
  return result;
}

MtResult mt_asset_job_cancel(MtResources *resources, MtAssetJob job) {
  AsyncJob **link = find_job_link(resources, job);
  if (!link)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "resources", "job_cancel",
                   "Invalid async job handle");
  AsyncJob *item = *link;
  *link = item->next;
  lock_acquire(item);
  item->cancelled = true;
  lock_release(item);
  thread_join(item);
  destroy_job(item);
  return MT_SUCCESS;
}
