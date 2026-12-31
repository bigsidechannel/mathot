#include "editor_internal.h"

static bool can_edit(const Studio *s) {
  return s && s->edit && !s->app.playing && s->edit->pending == PENDING_NONE;
}

static void announce_map(Studio *s) {
  const MtMap2D *map = s->app.world_map;
  char text[160];
  if (!map) {
    studio_status(s, "Imported map removed. Restore it from Ctrl+K.");
    return;
  }
  const char *state = !mt_map_path(map)     ? "snapshot"
                      : s->edit->map_paused ? "paused"
                                            : "linked";
  SDL_snprintf(text, sizeof text,
               "Map %s. %u layers, %u entities, %u fields, %u colliders.",
               state, map->layer_count, map->entity_count, map->field_count,
               map->collider_count);
  studio_status(s, text);
}

static void replace(Studio *s, StudioMap *next) {
  studio_map_free(s->edit->previous_map);
  studio_map_swap(s, &next);
  s->edit->previous_map = next;
  s->edit->map_history = true;
  s->edit->map_failed = false;
  s->edit->map_paused = false;
  s->edit->next_map_poll = 0;
  studio_nav_recompute(s);
  announce_map(s);
}

static bool link_map(Studio *s, const char *path, bool reload) {
  MtMapError error = {0};
  MtMap2D *map = NULL;
  if (mt_map_load(path, &map, &error) != MT_SUCCESS) {
    char msg[224];
    SDL_snprintf(msg, sizeof msg, "Map unchanged. %s",
                 *error.message ? error.message
                                : "Choose an LDtk, TMJ or TSX file.");
    if (!reload || !s->edit->map_failed)
      studio_status(s, msg);
    return false;
  }
  StudioMap *next = NULL;
  const bool identical =
      s->app.world_map && s->app.world_map->digest == map->digest;
  if (!studio_map_build(s, map, &next)) {
    if (!reload || !s->edit->map_failed)
      studio_status(s, "Map unchanged. Could not load the tilesheet.");
    return false;
  }
  if (identical) {
    /* Refresh dependency stamps without evicting a useful undo snapshot. */
    studio_map_swap(s, &next);
    studio_map_free(next);
    s->edit->map_paused = false;
    if (!reload || s->edit->map_failed)
      announce_map(s);
    s->edit->map_failed = false;
  } else {
    replace(s, next);
  }
  return true;
}

bool editor_map_import(Studio *s, const char *path) {
  if (!can_edit(s))
    return false;
  if (!link_map(s, path, false))
    return false;
  s->hub_open = false;
  s->script_open = false;
  return true;
}

void editor_map_poll(Studio *s, uint64_t now_ms) {
  if (!can_edit(s) || !mt_map_path(s->app.world_map) || s->edit->map_paused ||
      s->palette_open || s->hub_open || s->edit->next_map_poll > now_ms)
    return;
  s->edit->next_map_poll = now_ms + 200;
  const MtMap2D *map = s->app.world_map;
  if (!mt_map_changed(map)) {
    if (s->edit->map_failed)
      announce_map(s);
    s->edit->map_failed = false;
    return;
  }
  if (!link_map(s, mt_map_path(map), true)) {
    /* An editor may briefly save a truncated file before an atomic rename. */
    s->edit->map_failed = true;
    s->edit->next_map_poll = now_ms + 500;
  }
}

void editor_map_restore(Studio *s) {
  if (!can_edit(s) || !s->edit->map_history)
    return;
  studio_map_swap(s, &s->edit->previous_map);
  s->edit->map_paused = mt_map_path(s->app.world_map) != NULL;
  s->edit->map_failed = false;
  studio_nav_recompute(s);
  announce_map(s);
}

void editor_map_remove(Studio *s) {
  if (can_edit(s) && s->world)
    replace(s, NULL);
}

void editor_map_toggle(Studio *s) {
  if (!can_edit(s) || !mt_map_path(s->app.world_map))
    return;
  s->edit->map_paused = !s->edit->map_paused;
  s->edit->map_failed = false;
  s->edit->next_map_poll = 0;
  announce_map(s);
}
