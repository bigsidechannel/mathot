#if defined(__APPLE__)
// Expose the Darwin stat timespec fields as well as the openat flags.
// NOLINTNEXTLINE(bugprone-reserved-identifier)
#define _DARWIN_C_SOURCE 1
#elif !defined(_WIN32)
// NOLINTNEXTLINE(bugprone-reserved-identifier)
#define _POSIX_C_SOURCE 200809L
#endif
#include "map_internal.h"
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

static void copy_string(char *out, size_t cap, const char *text) {
  size_t i = 0;
  while (i + 1 < cap && text[i]) {
    out[i] = text[i];
    ++i;
  }
  out[i] = 0;
}

static MtResult report(MtMapError *error, MtResult result,
                       const char *message) {
  if (error)
    copy_string(error->message, sizeof error->message, message);
  return result;
}

void map_error(MtMap2D *map, MtResult result, const char *message) {
  MapStore *store = map->store;
  if (store->result == MT_SUCCESS)
    store->result = report(store->error, result, message);
}

bool map_extension(const char *path, const char *suffix) {
  if (!path || !suffix || strlen(path) <= strlen(suffix))
    return false;
  path += strlen(path) - strlen(suffix);
  for (; *suffix; ++path, ++suffix) {
    const char c = *path;
    if ((c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c) != *suffix)
      return false;
  }
  return true;
}

bool mt_map_path_supported(const char *path) {
  return map_extension(path, ".ldtk") || map_extension(path, ".tmj") ||
         map_extension(path, ".tsx");
}

void mt_map_free(MtMap2D *map) {
  if (!map)
    return;
  for (uint32_t i = 0; i < map->file_count; ++i) {
    MapFile *f = &map->store->files[i];
    free(f->root);
    free(f->bytes);
    free(f->strings);
  }
  free(map->store->tile_bounds);
  free(map->store->collision_bounds);
  free(map->store);
  free(map->layers);
  free(map->tiles);
  free(map->entities);
  free(map->fields);
  free(map->colliders);
  free(map->int_grids);
  free(map->int_cells);
  free(map);
}

static MtMap2D *new_map(MtMapError *error) {
  if (error)
    *error = (MtMapError){0};
  MtMap2D *map = calloc(1, sizeof *map);
  if (map) {
    map->store = calloc(1, sizeof *map->store);
    if (!map->store) {
      free(map);
      map = NULL;
    } else {
      map->store->error = error;
    }
  }
  if (!map)
    (void)report(error, MT_ERROR_OUT_OF_MEMORY, "Cannot allocate map storage.");
  return map;
}

MtMapSource mt_map_source(const MtMap2D *map, uint32_t index) {
  if (!map || index >= map->file_count)
    return (MtMapSource){0};
  const MapFile *file = &map->store->files[index];
  return (MtMapSource){file->name, {file->bytes, file->size}};
}

const char *mt_map_path(const MtMap2D *map) {
  return map && *map->store->path ? map->store->path : NULL;
}

static const char *base_name(const char *path) {
  const char *start = path;
  for (; *path; ++path)
    if (*path == '/' || *path == '\\')
      start = path + 1;
  return start;
}

/* Only canonical relative names are kept in snapshots. A tileset in a
 * subdirectory may refer back to its parent, never above the map folder. */
static bool resolve(const MapFile *parent, const char *name, char *out) {
  if (!name || !*name || *name == '/' || *name == '\\' || strchr(name, ':'))
    return false;
  size_t n = 0;
  if (parent) {
    const size_t prefix = (size_t)(base_name(parent->name) - parent->name);
    for (; n < prefix; ++n)
      out[n] = parent->name[n];
  }
  while (*name) {
    const char *start = name;
    while (*name && *name != '/' && *name != '\\') {
      if ((unsigned char)*name < 32)
        return false;
      ++name;
    }
    const size_t len = (size_t)(name - start);
    if (!len || (*name && !name[1]))
      return false;
    if (len == 2 && start[0] == '.' && start[1] == '.') {
      if (!n || !*name)
        return false;
      --n;
      while (n && out[n - 1] != '/')
        --n;
    } else if (len == 1 && *start == '.') {
      if (!*name)
        return false;
    } else {
      if (n + len + 1 >= MT_MAP_MAX_PATH || name[-1] == '.' || name[-1] == ' ')
        return false;
      for (; start < name; ++start)
        out[n++] = *start;
      if (*name)
        out[n++] = '/';
    }
    if (*name)
      ++name;
  }
  out[n] = 0;
  return n > 0;
}

#ifdef _WIN32
static bool disk_info(const MapStore *store, const char *name, MapStamp *stamp,
                      FILE **stream) {
  char path[2 * MT_MAP_MAX_PATH];
  const size_t base = (size_t)(base_name(store->path) - store->path);
  for (size_t i = 0; i < base; ++i)
    path[i] = store->path[i];
  wchar_t wide[2 * MT_MAP_MAX_PATH];
  WIN32_FILE_ATTRIBUTE_DATA info;
  for (size_t i = 0;; ++i) {
    path[base + i] = name[i];
    if (name[i] && name[i] != '/')
      continue;
    path[base + i] = 0;
    if (!MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide,
                             2 * MT_MAP_MAX_PATH) ||
        !GetFileAttributesExW(wide, GetFileExInfoStandard, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
      return false;
    if (!name[i])
      break;
    path[base + i] = '\\';
  }
  if ((info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || info.nFileSizeHigh)
    return false;
  *stamp = (MapStamp){.sec = info.ftLastWriteTime.dwHighDateTime,
                      .sub = info.ftLastWriteTime.dwLowDateTime,
                      .size = info.nFileSizeLow,
                      .changed = info.ftCreationTime.dwHighDateTime,
                      .changed_sub = info.ftCreationTime.dwLowDateTime};
  if (stream)
    *stream = _wfopen(wide, L"rb");
  return !stream || *stream != NULL;
}
#else
static bool disk_info(const MapStore *store, const char *name, MapStamp *stamp,
                      FILE **stream) {
  char part[MT_MAP_MAX_PATH];
  const size_t base = (size_t)(base_name(store->path) - store->path);
  for (size_t i = 0; i < base; ++i)
    part[i] = store->path[i];
  part[base] = 0;
  int fd = open(base ? part : ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
  if (fd < 0)
    return false;
  for (;;) {
    size_t n = 0;
    while (*name && *name != '/')
      part[n++] = *name++;
    part[n] = 0;
    const int flags = O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK;
    const int next = openat(fd, part, *name ? flags | O_DIRECTORY : flags);
    (void)close(fd);
    if (next < 0)
      return false;
    fd = next;
    if (!*name)
      break;
    ++name;
  }
  struct stat st;
  if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size <= 0) {
    (void)close(fd);
    return false;
  }
#if defined(__APPLE__)
  *stamp = (MapStamp){st.st_mtimespec.tv_sec,  st.st_mtimespec.tv_nsec,
                      (uint64_t)st.st_size,    st.st_ctimespec.tv_sec,
                      st.st_ctimespec.tv_nsec, (uint64_t)st.st_ino};
#else
  *stamp =
      (MapStamp){st.st_mtim.tv_sec, st.st_mtim.tv_nsec, (uint64_t)st.st_size,
                 st.st_ctim.tv_sec, st.st_ctim.tv_nsec, (uint64_t)st.st_ino};
#endif
  if (stream) {
    *stream = fdopen(fd, "rb");
    if (*stream)
      return true;
  }
  (void)close(fd);
  return !stream;
}
#endif

bool mt_map_changed(const MtMap2D *map) {
  if (!mt_map_path(map))
    return false;
  for (uint32_t i = 0; i < map->file_count; ++i) {
    const MapFile *f = &map->store->files[i];
    MapStamp now;
    if (!disk_info(map->store, f->name, &now, NULL) ||
        now.size != f->stamp.size || now.sec != f->stamp.sec ||
        now.sub != f->stamp.sub || now.changed != f->stamp.changed ||
        now.changed_sub != f->stamp.changed_sub || now.inode != f->stamp.inode)
      return true;
  }
  return false;
}

static MapFile *add_source(MtMap2D *map, const char *name, size_t size) {
  MapStore *s = map->store;
  char normalized[MT_MAP_MAX_PATH];
  if (map->file_count >= MT_MAP_MAX_FILES || !size ||
      size > MAP_BYTE_LIMIT - s->bytes) {
    unsupported(map, "Map exceeds the source count or size limit.");
    return NULL;
  }
  if (!resolve(NULL, name, normalized) || !same(name, normalized) ||
      (!map->file_count &&
       (!mt_map_path_supported(name) || strchr(name, '/')))) {
    invalid(map, "Invalid map source name.");
    return NULL;
  }
  for (uint32_t i = 0; i < map->file_count; ++i)
    if (same(name, s->files[i].name)) {
      invalid(map, "Duplicate map file.");
      return NULL;
    }
  MapFile *f = &s->files[map->file_count];
  f->bytes = malloc(size + 1);
  if (!f->bytes) {
    map_fail(map, MT_ERROR_OUT_OF_MEMORY, "Cannot allocate map source.");
    return NULL;
  }
  f->id = map->file_count++;
  copy_string(f->name, sizeof f->name, name);
  f->size = size;
  f->bytes[size] = 0;
  s->bytes += size;
  return f;
}

static MapFile *disk_source(MtMap2D *map, const char *name) {
  FILE *fp = NULL;
  MapStamp stamp;
  if (!disk_info(map->store, name, &stamp, &fp)) {
    map_fail(map, MT_ERROR_IO, "Missing, linked or inaccessible map file.");
    return NULL;
  }
  MapFile *f = NULL;
  if (!stamp.size || stamp.size > MAP_BYTE_LIMIT)
    invalid(map, "Empty or oversized map file.");
  else
    f = add_source(map, name, (size_t)stamp.size);
  const bool read_ok = f && fread(f->bytes, 1, f->size, fp) == f->size &&
                       fgetc(fp) == EOF && !ferror(fp);
  if (fclose(fp) || !read_ok) {
    map_fail(map, MT_ERROR_IO, "Could not read map file.");
    return NULL;
  }
  f->stamp = stamp;
  f->used = true;
  return f;
}

MapFile *map_dependency(MtMap2D *map, const MapFile *parent, const char *name) {
  char path[MT_MAP_MAX_PATH];
  if (!resolve(parent, name, path) ||
      !(map_extension(path, ".tsx") || map_extension(path, ".tsj") ||
        map_extension(path, ".ldtkl") || map_extension(path, ".png"))) {
    invalid(map, "Unsafe or unsupported map dependency path.");
    return NULL;
  }
  for (uint32_t i = 1; i < map->file_count; ++i) {
    MapFile *f = &map->store->files[i];
    if (same(f->name, path)) {
      f->used = true;
      return f;
    }
  }
  if (mt_map_path(map))
    return disk_source(map, path);
  invalid(map, "Missing embedded map dependency.");
  return NULL;
}

static uint64_t hash_span(uint64_t hash, MtMapSpan span) {
  for (size_t i = 0; i < 4; ++i)
    hash = (hash ^ ((span.size >> (8 * i)) & 255U)) * UINT64_C(1099511628211);
  for (size_t i = 0; i < span.size; ++i)
    hash = (hash ^ (unsigned char)span.data[i]) * UINT64_C(1099511628211);
  return hash;
}

static uint64_t digest(const MtMap2D *map) {
  uint64_t h = UINT64_C(14695981039346656037);
  for (uint32_t i = 0; map && i < map->file_count; ++i) {
    const MtMapSource src = mt_map_source(map, i);
    h = hash_span(h, (MtMapSpan){src.name, strlen(src.name)});
    h = hash_span(h, src.bytes);
  }
  return h;
}

static MtResult commit(MtMap2D *map, MtMap2D **out) {
  if (map_ok(map) && map->file_count) {
    MapFile *file = &map->store->files[0];
    file->used = true;
    if (map_parse(map, file)) {
      MapContext ctx = {.map = map,
                        .file = file,
                        .value = file->root,
                        .opacity = 1,
                        .visible = true};
      const bool ok =
          map_extension(file->name, ".ldtk") ? map_ldtk(ctx) : map_tiled(ctx);
      if (!ok)
        invalid(map, "Invalid or incomplete map data.");
    }
  }
  for (uint32_t i = 0; i < map->file_count; ++i) {
    MapFile *f = &map->store->files[i];
    if (!f->used)
      invalid(map, "Unexpected embedded file.");
    free(f->root);
    f->root = NULL;
  }
  if (map_ok(map))
    (void)map_build_index(map);
  if (map_ok(map) && mt_map_changed(map))
    map_fail(map, MT_ERROR_IO,
             "Map changed while loading. Retry after saving.");
  const MtResult result = map->store->result;
  if (result != MT_SUCCESS) {
    mt_map_free(map);
    return result;
  }
  map->store->error = NULL;
  map->digest = digest(map);
  mt_map_free(*out);
  *out = map->file_count ? map : NULL;
  if (!*out)
    mt_map_free(map);
  return MT_SUCCESS;
}

MtResult mt_map_load(const char *path, MtMap2D **out, MtMapError *error) {
  if (!out || !mt_map_path_supported(path) || strlen(path) >= MT_MAP_MAX_PATH)
    return report(error, MT_ERROR_INVALID_ARGUMENT,
                  "Invalid map path or output.");
  MtMap2D *map = new_map(error);
  if (!map)
    return MT_ERROR_OUT_OF_MEMORY;
  copy_string(map->store->path, MT_MAP_MAX_PATH, path);
  (void)disk_source(map, base_name(path));
  return commit(map, out);
}

MtResult mt_map_decode(const MtMapSource *sources, size_t count, MtMap2D **out,
                       MtMapError *error) {
  if (!out || !sources || !count || count > MT_MAP_MAX_FILES)
    return report(error, MT_ERROR_INVALID_ARGUMENT,
                  "Invalid map source list or output.");
  MtMap2D *map = new_map(error);
  if (!map)
    return MT_ERROR_OUT_OF_MEMORY;
  for (size_t i = 0; i < count; ++i) {
    if (!sources[i].bytes.data) {
      invalid(map, "Missing source data.");
      break;
    }
    MapFile *f = add_source(map, sources[i].name, sources[i].bytes.size);
    if (!f)
      break;
    for (size_t j = 0; j < f->size; ++j)
      f->bytes[j] = sources[i].bytes.data[j];
  }
  return commit(map, out);
}

/* Snapshot integers have fixed widths and little-endian byte order. */
static bool put_word(FILE *file, uint32_t word) {
  for (unsigned i = 0; i < 4; ++i)
    if (fputc((int)((word >> (8 * i)) & 255U), file) == EOF)
      return false;
  return true;
}
static bool get_word(FILE *file, uint32_t *out) {
  uint32_t value = 0;
  for (unsigned i = 0; i < 4; ++i) {
    const int c = fgetc(file);
    if (c == EOF)
      return false;
    value |= (uint32_t)c << (8 * i);
  }
  *out = value;
  return true;
}

static const char signature[] = "mathot-map-v1\n";

bool mt_map_write(const MtMap2D *map, FILE *file) {
  const uint64_t h = map ? map->digest : digest(NULL);
  const uint32_t n = map ? map->file_count : 0;
  if (!file || fputs(signature, file) == EOF || !put_word(file, n) ||
      !put_word(file, (uint32_t)h) || !put_word(file, (uint32_t)(h >> 32U)))
    return false;
  for (uint32_t i = 0; i < n; ++i) {
    const MtMapSource s = mt_map_source(map, i);
    const size_t len = strlen(s.name);
    if (!put_word(file, (uint32_t)len) ||
        !put_word(file, (uint32_t)s.bytes.size) ||
        fwrite(s.name, 1, len, file) != len ||
        fwrite(s.bytes.data, 1, s.bytes.size, file) != s.bytes.size)
      return false;
  }
  return !ferror(file);
}

MtResult mt_map_read(FILE *file, MtMap2D **out, MtMapError *error) {
  if (!file || !out)
    return report(error, MT_ERROR_INVALID_ARGUMENT,
                  "Invalid map stream or output.");
  MtMap2D *map = new_map(error);
  if (!map)
    return MT_ERROR_OUT_OF_MEMORY;
  uint32_t n = 0, lo = 0, hi = 0;
  char header[sizeof signature];
  if (!fgets(header, sizeof header, file) || !same(header, signature) ||
      !get_word(file, &n) || n > MT_MAP_MAX_FILES || !get_word(file, &lo) ||
      !get_word(file, &hi))
    invalid(map, "Invalid map snapshot header.");
  for (uint32_t i = 0; map_ok(map) && i < n; ++i) {
    char name[MT_MAP_MAX_PATH];
    uint32_t len, size;
    if (!get_word(file, &len) || len >= MT_MAP_MAX_PATH ||
        !get_word(file, &size) || fread(name, 1, len, file) != len ||
        memchr(name, 0, len)) {
      invalid(map, "Invalid map snapshot file name.");
      break;
    }
    name[len] = 0;
    MapFile *f = add_source(map, name, size);
    if (!f || fread(f->bytes, 1, size, file) != size)
      invalid(map, "Truncated map snapshot.");
  }
  if (map_ok(map) && (fgetc(file) != EOF || ferror(file) ||
                      digest(map) != (((uint64_t)hi << 32U) | lo)))
    invalid(map, "Map snapshot checksum failed.");
  return commit(map, out);
}
