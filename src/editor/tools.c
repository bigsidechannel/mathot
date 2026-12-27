#include <mathot/editor_tools.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

static bool ends_with_ci(const char *text, const char *suffix) {
  const size_t tlen = strlen(text);
  const size_t slen = strlen(suffix);
  if (tlen < slen)
    return false;
  for (size_t i = 0; i < slen; ++i) {
    char a = text[tlen - slen + i];
    char b = suffix[i];
    if (a >= 'A' && a <= 'Z')
      a = (char)(a - 'A' + 'a');
    if (b >= 'A' && b <= 'Z')
      b = (char)(b - 'A' + 'a');
    if (a != b)
      return false;
  }
  return true;
}

static char *join_rel(const char *dir, const char *rel) {
  const size_t dlen = strlen(dir);
  const size_t rlen = strlen(rel);
  const bool sep = dlen > 0 && dir[dlen - 1] != '/' && dir[dlen - 1] != '\\';
  char *out = calloc(dlen + (sep ? 1 : 0) + rlen + 1, 1);
  if (out == NULL)
    return NULL;
  size_t pos = 0;
  for (size_t i = 0; i < dlen; ++i)
    out[pos++] = dir[i];
  if (sep)
    out[pos++] = '/';
  for (size_t i = 0; i < rlen; ++i)
    out[pos++] = rel[i];
  return out;
}

#ifdef _WIN32
static FILE *open_rb(const char *path) {
  const int n =
      MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
  if (n <= 0)
    return NULL;
  wchar_t *w = calloc((size_t)n, sizeof(wchar_t));
  if (w == NULL)
    return NULL;
  FILE *fp = NULL;
  if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, w, n) != 0)
    fp = _wfopen(w, L"rb");
  free(w);
  return fp;
}
#else
static FILE *open_rb(const char *path) { return fopen(path, "rb"); }
#endif

static MtEditorAssetKind detect_kind(const char *rel_path) {
  if (ends_with_ci(rel_path, ".png") || ends_with_ci(rel_path, ".ktx2"))
    return MT_EDITOR_ASSET_IMAGE;
  if (ends_with_ci(rel_path, ".wav") || ends_with_ci(rel_path, ".flac") ||
      ends_with_ci(rel_path, ".mp3"))
    return MT_EDITOR_ASSET_AUDIO;
  return MT_EDITOR_ASSET_UNKNOWN;
}

static bool header_valid(const char *rel_path, const uint8_t *hdr, size_t n) {
  if (ends_with_ci(rel_path, ".png")) {
    static const uint8_t png_sig[8] = {0x89, 'P',  'N',  'G',
                                       0x0d, 0x0a, 0x1a, 0x0a};
    return n >= 8 && memcmp(hdr, png_sig, 8) == 0;
  }
  if (ends_with_ci(rel_path, ".wav")) {
    return n >= 12 && memcmp(hdr, "RIFF", 4) == 0 &&
           memcmp(hdr + 8, "WAVE", 4) == 0;
  }
  if (ends_with_ci(rel_path, ".flac")) {
    return n >= 4 && memcmp(hdr, "fLaC", 4) == 0;
  }
  return n > 0;
}

MtResult mt_editor_asset_inspect(MtAssetInspectQuery query,
                                 MtEditorAssetInfo *out) {
  if (query.project_dir == NULL || query.project_dir[0] == '\0' ||
      query.rel_path == NULL || query.rel_path[0] == '\0' || out == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t rlen = strlen(query.rel_path);
  if (rlen >= MT_SCENE_ASSET_PATH_MAX)
    return MT_ERROR_INVALID_ARGUMENT;

  char *full = join_rel(query.project_dir, query.rel_path);
  if (full == NULL)
    return MT_ERROR_OUT_OF_MEMORY;

  MtEditorAssetInfo info = {.kind = detect_kind(query.rel_path)};
  for (size_t i = 0; i <= rlen; ++i)
    info.path[i] = query.rel_path[i];

  FILE *fp = open_rb(full);
  free(full);
  if (fp == NULL) {
    info.status = MT_EDITOR_ASSET_MISSING;
    *out = info;
    return MT_SUCCESS;
  }
  uint8_t hdr[16] = {0};
  const size_t got = fread(hdr, 1, sizeof(hdr), fp);
  (void)fclose(fp);
  info.status = header_valid(query.rel_path, hdr, got)
                    ? MT_EDITOR_ASSET_OK
                    : MT_EDITOR_ASSET_CORRUPT;
  *out = info;
  return MT_SUCCESS;
}

MtResult mt_editor_asset_relink(MtEditorScene *scene, MtAssetRelinkSpec spec,
                                size_t *out_updated) {
  if (scene == NULL || spec.old_path == NULL || spec.new_path == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  const size_t nlen = strlen(spec.new_path);
  if (nlen >= MT_SCENE_ASSET_PATH_MAX)
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0; i < nlen; ++i) {
    if (spec.new_path[i] == '\n' || spec.new_path[i] == '\r' ||
        spec.new_path[i] == '|')
      return MT_ERROR_INVALID_ARGUMENT;
  }
  size_t updated = 0;
  for (size_t i = 0; i < scene->count; ++i) {
    if (strcmp(scene->nodes[i].asset, spec.old_path) == 0) {
      for (size_t k = 0; k <= nlen; ++k)
        scene->nodes[i].asset[k] = spec.new_path[k];
      ++updated;
    }
  }
  if (out_updated != NULL)
    *out_updated = updated;
  return MT_SUCCESS;
}

MtResult mt_editor_scene_pick(const MtEditorScene *scene,
                              MtEditorPickQuery query, uint64_t *out_id) {
  if (scene == NULL || out_id == NULL || !isfinite(query.half_size) ||
      query.half_size <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec2 world = {0};
  const MtResult cres = mt_camera2_screen_to_world(
      query.camera, query.width, query.height, query.screen, &world);
  if (cres != MT_SUCCESS)
    return cres;

  uint64_t picked = 0;
  /* Sondan başa tara: üstte çizilen (daha büyük dizinli) nesne öncelikli. */
  for (size_t rev = scene->count; rev > 0; --rev) {
    const MtEditorNode *n = &scene->nodes[rev - 1];
    if (!n->visible)
      continue;
    const float hx = fabsf(n->transform.scale.x) * query.half_size;
    const float hy = fabsf(n->transform.scale.y) * query.half_size;
    MtTransform2 inverse = mt_transform2_identity();
    inverse.radians = -n->transform.radians;
    const MtVec2 local = mt_transform2_point(
        inverse, mt_vec2_sub(world, n->transform.translation));
    const float dx = fabsf(local.x);
    const float dy = fabsf(local.y);
    if (dx <= hx && dy <= hy) {
      picked = n->id;
      break;
    }
  }
  *out_id = picked;
  return MT_SUCCESS;
}

MtResult mt_editor_scene_reparent(MtEditorScene *scene, MtReparentSpec spec) {
  if (scene == NULL || spec.node_id == 0 || spec.node_id == spec.new_parent_id)
    return MT_ERROR_INVALID_ARGUMENT;
  MtEditorNode *target = NULL;
  for (size_t i = 0; i < scene->count; ++i) {
    if (scene->nodes[i].id == spec.node_id) {
      target = &scene->nodes[i];
      break;
    }
  }
  if (target == NULL)
    return MT_ERROR_INVALID_ARGUMENT;

  const uint64_t old_parent = target->parent_id;
  target->parent_id = spec.new_parent_id;
  const MtResult valid = mt_editor_scene_validate(scene);
  if (valid != MT_SUCCESS) {
    target->parent_id = old_parent;
    return valid;
  }
  return MT_SUCCESS;
}

MtResult mt_editor_snap_grid(MtVec2 point, float grid_step, MtVec2 *out) {
  if (out == NULL || !isfinite(point.x) || !isfinite(point.y) ||
      !isfinite(grid_step) || grid_step <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float sx = roundf(point.x / grid_step) * grid_step;
  const float sy = roundf(point.y / grid_step) * grid_step;
  if (!isfinite(sx) || !isfinite(sy))
    return MT_ERROR_INVALID_ARGUMENT;
  *out = (MtVec2){sx, sy};
  return MT_SUCCESS;
}

/* Değişmeyen blokları komşu geri alma kayıtları paylaşır. */
enum { PAGE_NODES = 32 };
typedef struct {
  size_t refs;
  MtEditorNode nodes[];
} HistoryPage;
typedef struct {
  struct PageRef {
    HistoryPage *page;
  } *pages;
  size_t page_count;
  size_t count;
  uint64_t tag;
} Snapshot;

struct MtEditorHistory {
  Snapshot *items;
  size_t capacity;
  size_t count;
  size_t cursor;
};

static void snapshot_free(Snapshot *s) {
  for (size_t i = 0; i < s->page_count; i++) {
    HistoryPage *page = s->pages[i].page;
    if (--page->refs == 0)
      free(page);
  }
  free(s->pages);
  *s = (Snapshot){0};
}

static size_t page_length(size_t count, size_t i) {
  size_t left = count - i * PAGE_NODES;
  return left < PAGE_NODES ? left : PAGE_NODES;
}

static MtResult snapshot_clone_from(const MtEditorScene *scene, uint64_t tag,
                                    const Snapshot *base, Snapshot *out) {
  Snapshot next = {.count = scene->count, .tag = tag};
  size_t pages = scene->count / PAGE_NODES + (scene->count % PAGE_NODES != 0);
  if (pages) {
    next.pages = calloc(pages, sizeof *next.pages);
    if (!next.pages)
      return MT_ERROR_OUT_OF_MEMORY;
  }
  for (size_t i = 0; i < pages; i++) {
    const size_t len = page_length(scene->count, i);
    const size_t bytes = len * sizeof(MtEditorNode);
    const MtEditorNode *nodes = scene->nodes + i * PAGE_NODES;
    HistoryPage *page = NULL;
    if (base && i < base->page_count && len == page_length(base->count, i) &&
        memcmp(base->pages[i].page->nodes, nodes, bytes) == 0) {
      page = base->pages[i].page;
      ++page->refs;
    } else {
      page = malloc(sizeof *page + bytes);
      if (!page) {
        snapshot_free(&next);
        return MT_ERROR_OUT_OF_MEMORY;
      }
      page->refs = 1;
      for (size_t k = 0; k < len; ++k)
        page->nodes[k] = nodes[k];
    }
    next.pages[next.page_count++].page = page;
  }
  *out = next;
  return MT_SUCCESS;
}

static MtResult snapshot_apply(const Snapshot *snap, MtEditorScene *scene) {
  MtEditorScene next = {
      .format_version = 1, .count = snap->count, .capacity = snap->count};
  if (next.count) {
    next.nodes = calloc(next.count, sizeof *next.nodes);
    if (!next.nodes)
      return MT_ERROR_OUT_OF_MEMORY;
    for (size_t i = 0; i < snap->page_count; i++)
      for (size_t k = 0; k < page_length(next.count, i); ++k)
        next.nodes[i * PAGE_NODES + k] = snap->pages[i].page->nodes[k];
  }
  mt_editor_scene_free(scene);
  *scene = next;
  return MT_SUCCESS;
}

MtResult mt_editor_history_create(size_t capacity, MtEditorHistory **out) {
  if (capacity == 0 || out == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  MtEditorHistory *h = calloc(1, sizeof(*h));
  if (h == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  h->items = calloc(capacity, sizeof(Snapshot));
  if (h->items == NULL) {
    free(h);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  h->capacity = capacity;
  *out = h;
  return MT_SUCCESS;
}

void mt_editor_history_destroy(MtEditorHistory *history) {
  if (history == NULL)
    return;
  for (size_t i = 0; i < history->count; ++i)
    snapshot_free(&history->items[i]);
  free(history->items);
  free(history);
}

void mt_editor_history_break_coalesce(MtEditorHistory *history) {
  if (history != NULL && history->count > 0)
    history->items[history->count - 1].tag = 0;
}

MtResult mt_editor_history_push(MtEditorHistory *history,
                                const MtEditorScene *scene,
                                uint64_t coalesce_tag) {
  if (!history)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtResult valid = mt_editor_scene_validate(scene);
  if (valid != MT_SUCCESS)
    return valid;
  const Snapshot *base =
      history->cursor ? &history->items[history->cursor - 1] : NULL;

  Snapshot snap = {0};
  const MtResult cres = snapshot_clone_from(scene, coalesce_tag, base, &snap);
  if (cres != MT_SUCCESS)
    return cres;

  /* Yeni değişiklikte eski yineleme dalını temizle. */
  while (history->count > history->cursor) {
    --history->count;
    snapshot_free(&history->items[history->count]);
  }

  /* Aynı sürükleme etiketiyle ardışık kaydı tek işlemde birleştir. */
  if (coalesce_tag != 0 && history->count > 0 &&
      history->items[history->count - 1].tag == coalesce_tag) {
    snapshot_free(&history->items[history->count - 1]);
    history->items[history->count - 1] = snap;
    history->cursor = history->count;
    return MT_SUCCESS;
  }

  if (history->count == history->capacity) {
    snapshot_free(&history->items[0]);
    for (size_t i = 1; i < history->count; ++i)
      history->items[i - 1] = history->items[i];
    --history->count;
  }
  history->items[history->count++] = snap;
  history->cursor = history->count;
  return MT_SUCCESS;
}

MtResult mt_editor_history_undo(MtEditorHistory *history, MtEditorScene *scene,
                                bool *out_applied) {
  if (history == NULL || scene == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  if (history->cursor < 2) {
    if (out_applied != NULL)
      *out_applied = false;
    return MT_SUCCESS;
  }
  const MtResult res =
      snapshot_apply(&history->items[history->cursor - 2], scene);
  if (res != MT_SUCCESS)
    return res;
  --history->cursor;
  if (out_applied != NULL)
    *out_applied = true;
  return MT_SUCCESS;
}

MtResult mt_editor_history_redo(MtEditorHistory *history, MtEditorScene *scene,
                                bool *out_applied) {
  if (history == NULL || scene == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  if (history->cursor >= history->count) {
    if (out_applied != NULL)
      *out_applied = false;
    return MT_SUCCESS;
  }
  const MtResult res = snapshot_apply(&history->items[history->cursor], scene);
  if (res != MT_SUCCESS)
    return res;
  ++history->cursor;
  if (out_applied != NULL)
    *out_applied = true;
  return MT_SUCCESS;
}
