#include <mathot/editor_runtime.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

MtResult mt_editor_preview_start(const MtEditorScene *authored,
                                 MtEditorPreview *preview) {
  if (!preview)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtResult valid = mt_editor_scene_validate(authored);
  if (valid != MT_SUCCESS)
    return valid;
  MtEditorScene copy = {.format_version = authored->format_version,
                        .capacity = authored->count,
                        .count = authored->count};
  if (copy.count) {
    copy.nodes = calloc(copy.count, sizeof *copy.nodes);
    if (!copy.nodes)
      return MT_ERROR_OUT_OF_MEMORY;
    for (size_t i = 0; i < copy.count; ++i)
      copy.nodes[i] = authored->nodes[i];
  }
  mt_editor_preview_stop(preview);
  preview->mode = MT_PREVIEW_PLAYING;
  preview->runtime = copy;
  preview->elapsed_ns = 0;
  preview->step_count = 0;
  return MT_SUCCESS;
}

MtResult mt_editor_preview_pause(MtEditorPreview *preview) {
  if (preview == NULL || preview->mode == MT_PREVIEW_STOPPED)
    return MT_ERROR_INVALID_ARGUMENT;
  preview->mode = MT_PREVIEW_PAUSED;
  return MT_SUCCESS;
}

MtResult mt_editor_preview_resume(MtEditorPreview *preview) {
  if (preview == NULL || preview->mode != MT_PREVIEW_PAUSED)
    return MT_ERROR_INVALID_ARGUMENT;
  preview->mode = MT_PREVIEW_PLAYING;
  return MT_SUCCESS;
}

MtResult mt_editor_preview_step(MtEditorPreview *preview, uint64_t step_ns,
                                MtVec2 velocity) {
  if (preview == NULL || preview->mode == MT_PREVIEW_STOPPED || step_ns == 0 ||
      !isfinite(velocity.x) || !isfinite(velocity.y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double dt = (double)step_ns * 1e-9;
  for (size_t i = 0; i < preview->runtime.count; ++i) {
    MtTransform2 *t = &preview->runtime.nodes[i].transform;
    t->translation.x =
        (float)((double)t->translation.x + (double)velocity.x * dt);
    t->translation.y =
        (float)((double)t->translation.y + (double)velocity.y * dt);
  }
  preview->elapsed_ns += step_ns;
  ++preview->step_count;
  return MT_SUCCESS;
}

void mt_editor_preview_stop(MtEditorPreview *preview) {
  if (preview == NULL)
    return;
  mt_editor_scene_free(&preview->runtime);
  *preview = (MtEditorPreview){.mode = MT_PREVIEW_STOPPED};
}

MtResult mt_editor_scene_diagnose(const MtEditorScene *scene,
                                  const char *project_dir,
                                  MtEditorDiagnostic *out_items,
                                  size_t max_items, size_t *out_count) {
  if (scene == NULL || project_dir == NULL || project_dir[0] == '\0' ||
      out_count == NULL || (max_items > 0 && out_items == NULL)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  size_t found = 0;
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    if (n->asset[0] == '\0')
      continue;
    MtEditorAssetInfo info = {0};
    const MtResult r = mt_editor_asset_inspect(
        (MtAssetInspectQuery){.project_dir = project_dir, .rel_path = n->asset},
        &info);
    if (r != MT_SUCCESS)
      return r;
    if (info.status != MT_EDITOR_ASSET_OK) {
      if (found < max_items) {
        MtEditorDiagnostic d = {.node_id = n->id, .status = info.status};
        const size_t len = strlen(n->asset);
        for (size_t k = 0; k <= len; ++k)
          d.asset[k] = n->asset[k];
        out_items[found] = d;
      }
      ++found;
    }
  }
  *out_count = found;
  return MT_SUCCESS;
}

MtResult mt_editor_timeline_add(MtEditorTimeline *tl, MtAnimFrame frame) {
  if (tl == NULL || frame.duration_ns == 0 ||
      tl->count >= MT_TIMELINE_MAX_FRAMES)
    return MT_ERROR_INVALID_ARGUMENT;
  tl->frames[tl->count++] = frame;
  return MT_SUCCESS;
}

MtResult mt_editor_timeline_clip(const MtEditorTimeline *tl, MtAnimClip *out) {
  if (tl == NULL || out == NULL || tl->count == 0)
    return MT_ERROR_INVALID_ARGUMENT;
  const MtAnimClip clip = {
      .frames = tl->frames, .frame_count = tl->count, .mode = tl->mode};
  const MtResult check = mt_anim_validate(clip, NULL);
  if (check != MT_SUCCESS)
    return check;
  *out = clip;
  return MT_SUCCESS;
}

MtResult mt_editor_tile_canvas_create(MtTilemap2 spec,
                                      MtEditorTileCanvas *out) {
  if (out == NULL || spec.columns == 0 || spec.rows == 0 ||
      !isfinite(spec.origin.x) || !isfinite(spec.origin.y) ||
      !isfinite(spec.tile_size.x) || !isfinite(spec.tile_size.y) ||
      spec.tile_size.x <= 0.0f || spec.tile_size.y <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if ((size_t)spec.columns > SIZE_MAX / (size_t)spec.rows)
    return MT_ERROR_OUT_OF_MEMORY;
  const size_t total = (size_t)spec.columns * (size_t)spec.rows;
  uint32_t *tiles = calloc(total, sizeof(uint32_t));
  if (tiles == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  if (spec.tiles != NULL) {
    for (size_t i = 0; i < total; ++i)
      tiles[i] = spec.tiles[i];
  }
  *out = (MtEditorTileCanvas){
      .tiles = tiles,
      .columns = spec.columns,
      .rows = spec.rows,
      .origin = spec.origin,
      .tile_size = spec.tile_size,
  };
  return MT_SUCCESS;
}

void mt_editor_tile_canvas_free(MtEditorTileCanvas *canvas) {
  if (canvas == NULL)
    return;
  free(canvas->tiles);
  *canvas = (MtEditorTileCanvas){0};
}

MtResult mt_editor_tile_canvas_paint(MtEditorTileCanvas *canvas,
                                     MtTileCoord cell, uint32_t tile_id) {
  if (canvas == NULL || canvas->tiles == NULL || cell.column < 0 ||
      cell.row < 0 || (uint32_t)cell.column >= canvas->columns ||
      (uint32_t)cell.row >= canvas->rows) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t idx = (size_t)(uint32_t)cell.row * (size_t)canvas->columns +
                     (size_t)(uint32_t)cell.column;
  canvas->tiles[idx] = tile_id;
  return MT_SUCCESS;
}

MtResult mt_editor_tile_canvas_colliders(const MtEditorTileCanvas *canvas,
                                         MtAabb2 *out_boxes, size_t max_boxes,
                                         size_t *out_count) {
  if (canvas == NULL || canvas->tiles == NULL || out_count == NULL ||
      (max_boxes > 0 && out_boxes == NULL)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtTilemap2 map = {
      .tiles = canvas->tiles,
      .columns = canvas->columns,
      .rows = canvas->rows,
      .origin = canvas->origin,
      .tile_size = canvas->tile_size,
  };
  size_t count = 0;
  for (uint32_t r = 0; r < canvas->rows; ++r) {
    for (uint32_t c = 0; c < canvas->columns; ++c) {
      if (canvas->tiles[(size_t)r * (size_t)canvas->columns + (size_t)c] == 0)
        continue;
      if (count < max_boxes) {
        const MtTileCoord coord = {.column = (int32_t)c, .row = (int32_t)r};
        const MtResult res =
            mt_tilemap_cell_bounds(map, coord, &out_boxes[count]);
        if (res != MT_SUCCESS)
          return res;
      }
      ++count;
    }
  }
  *out_count = count;
  return MT_SUCCESS;
}
