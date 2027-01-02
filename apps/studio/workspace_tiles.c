#include "workspace_internal.h"

static Uint32 dialog_event_type = 0;

void editor_register_dialog_event(void) {
  dialog_event_type = SDL_RegisterEvents(1);
}
Uint32 editor_dialog_event_type(void) { return dialog_event_type; }

static void SDLCALL on_dialog_path(void *userdata, const char *const *filelist,
                                   int filter) {
  (void)filter;
  if (!filelist || !filelist[0] || !dialog_event_type)
    return;
  char *copy = SDL_strdup(filelist[0]);
  if (!copy)
    return;
  SDL_Event e = {.user = {.type = dialog_event_type,
                          .code = (Sint32)(intptr_t)userdata,
                          .data1 = copy}};
  if (!SDL_PushEvent(&e))
    SDL_free(copy);
}

void editor_map_dialog(Studio *s) {
  static const SDL_DialogFileFilter types[] = {
      {"LDtk and Tiled maps", "ldtk;tmj;tsx"}};
  if (s->app.playing || !dialog_event_type)
    return;
  SDL_ShowOpenFileDialog(on_dialog_path, (void *)(intptr_t)3, s->window, types,
                         1, s->has_project ? s->project_dir : NULL, false);
}

void editor_tile_record(Studio *s) {
  if (s->edit->tile_hist_count == 0) {
    s->edit->tile_hist[0] = s->tiles;
    s->edit->tile_hist_count = 1;
    s->edit->tile_hist_cursor = 1;
    return;
  }
  if (s->edit->tile_hist_cursor < s->edit->tile_hist_count)
    s->edit->tile_hist_count = s->edit->tile_hist_cursor;
  if (s->edit->tile_hist_count >= 32) {
    for (int i = 1; i < 32; ++i)
      s->edit->tile_hist[i - 1] = s->edit->tile_hist[i];
    s->edit->tile_hist_count = 31;
  }
  s->edit->tile_hist[s->edit->tile_hist_count++] = s->tiles;
  s->edit->tile_hist_cursor = s->edit->tile_hist_count;
}

static bool tile_world_to_cell(MtVec2 world_pos, int *out_col, int *out_row) {
  const int col =
      (int)floorf(world_pos.x + ((float)MT_EDITOR_TILE_COLS * 0.5f));
  const int row =
      (int)floorf(world_pos.y + ((float)MT_EDITOR_TILE_ROWS * 0.5f));
  if (col < 0 || col >= MT_EDITOR_TILE_COLS || row < 0 ||
      row >= MT_EDITOR_TILE_ROWS)
    return false;
  *out_col = col;
  *out_row = row;
  return true;
}

static uint8_t *tile_active_layer(Studio *s) {
  return s->app.tool == MT_ETOOL_COLLIDER_PAINT ? s->tiles.col
         : s->tile_layer == 0                   ? s->tiles.bg
                                                : s->tiles.fg;
}

static uint8_t tile_active_value(const Studio *s) {
  if (s->tile_erase)
    return 0;
  if (s->app.tool == MT_ETOOL_COLLIDER_PAINT)
    return 1;
  return (s->tile_brush >= 1 && s->tile_brush <= STUDIO_TILE_PALETTE_COUNT)
             ? s->tile_brush
             : 1;
}

bool editor_tile_paint_cell(Studio *s, MtVec2 world_pos) {
  int col = 0, row = 0;
  if (!tile_world_to_cell(world_pos, &col, &row))
    return false;
  const int idx = row * MT_EDITOR_TILE_COLS + col;
  const uint8_t val = tile_active_value(s);
  uint8_t *layer = tile_active_layer(s);
  if (layer[idx] == val)
    return false;
  layer[idx] = val;
  studio_tiles_sync(s);
  if (s->nav_active || s->ai_bank.count > 0)
    studio_nav_recompute(s);
  return true;
}

bool editor_tile_flood_fill(Studio *s, MtVec2 world_pos) {
  int sc = 0, sr = 0;
  if (!tile_world_to_cell(world_pos, &sc, &sr))
    return false;
  uint8_t *layer = tile_active_layer(s);
  const int start = sr * MT_EDITOR_TILE_COLS + sc;
  const uint8_t target = layer[start];
  const uint8_t replacement = tile_active_value(s);
  if (target == replacement)
    return false;
  int queue[MT_EDITOR_TILE_CELLS];
  int head = 0, tail = 0;
  layer[start] = replacement;
  queue[tail++] = start;
  while (head < tail) {
    const int cur = queue[head++];
    const int cx = cur % MT_EDITOR_TILE_COLS;
    const int cy = cur / MT_EDITOR_TILE_COLS;
    const int dirs[4][2] = {{-1, 0}, {1, 0}, {0, -1}, {0, 1}};
    for (int d = 0; d < 4; ++d) {
      const int nx = cx + dirs[d][0];
      const int ny = cy + dirs[d][1];
      if (nx < 0 || nx >= MT_EDITOR_TILE_COLS || ny < 0 ||
          ny >= MT_EDITOR_TILE_ROWS)
        continue;
      const int nidx = ny * MT_EDITOR_TILE_COLS + nx;
      if (layer[nidx] == target) {
        layer[nidx] = replacement;
        queue[tail++] = nidx;
      }
    }
  }
  studio_tiles_sync(s);
  if (s->nav_active || s->ai_bank.count > 0)
    studio_nav_recompute(s);
  return true;
}

bool editor_tile_fill_rect(Studio *s, MtVec2 from_world, MtVec2 to_world) {
  int c0 = 0, r0 = 0, c1 = 0, r1 = 0;
  if (!tile_world_to_cell(from_world, &c0, &r0) ||
      !tile_world_to_cell(to_world, &c1, &r1))
    return false;
  if (c0 > c1) {
    const int t = c0;
    c0 = c1;
    c1 = t;
  }
  if (r0 > r1) {
    const int t = r0;
    r0 = r1;
    r1 = t;
  }
  uint8_t *layer = tile_active_layer(s);
  const uint8_t val = tile_active_value(s);
  bool changed = false;
  for (int r = r0; r <= r1; ++r) {
    for (int c = c0; c <= c1; ++c) {
      const int idx = r * MT_EDITOR_TILE_COLS + c;
      if (layer[idx] != val) {
        layer[idx] = val;
        changed = true;
      }
    }
  }
  if (changed) {
    studio_tiles_sync(s);
    if (s->nav_active || s->ai_bank.count > 0)
      studio_nav_recompute(s);
  }
  return changed;
}

bool editor_tile_pick_cell(Studio *s, MtVec2 world_pos) {
  int col = 0, row = 0;
  if (!tile_world_to_cell(world_pos, &col, &row))
    return false;
  const int idx = row * MT_EDITOR_TILE_COLS + col;
  uint8_t picked = s->tile_layer == 0 ? s->tiles.bg[idx] : s->tiles.fg[idx];
  if (picked == 0)
    picked = s->tile_layer == 0 ? s->tiles.fg[idx] : s->tiles.bg[idx];
  if (picked < 1 || picked > STUDIO_TILE_PALETTE_COUNT) {
    studio_status(s, "No tile at cursor to pick.");
    return false;
  }
  s->tile_brush = picked;
  s->tile_erase = false;
  s->tile_mode = STUDIO_TILE_MODE_BRUSH;
  char msg[96];
  SDL_snprintf(msg, sizeof msg, "Picked tile: %s (%u).",
               studio_tile_palette_name(picked), (unsigned)picked);
  studio_status(s, msg);
  return true;
}

bool editor_tile_clear_layer(Studio *s) {
  if (!s || s->app.playing)
    return false;
  uint8_t *layer = tile_active_layer(s);
  bool any = false;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (layer[i] != 0) {
      any = true;
      break;
    }
  }
  if (!any) {
    studio_status(s, "Active tile layer is already empty.");
    return false;
  }
  if (s->edit->tile_hist_count == 0)
    editor_tile_record(s);
  SDL_memset(layer, 0, MT_EDITOR_TILE_CELLS);
  studio_tiles_sync(s);
  if (s->nav_active || s->ai_bank.count > 0)
    studio_nav_recompute(s);
  editor_tile_record(s);
  studio_status(s, s->app.tool == MT_ETOOL_COLLIDER_PAINT
                       ? "Collider tile layer cleared."
                   : s->tile_layer == 0 ? "Back tile layer cleared."
                                        : "Front tile layer cleared.");
  return true;
}

void studio_nav_recompute(Studio *s) {
  if (!s)
    return;
  const MtEditorScene *sc =
      s->app.playing ? &s->app.preview.runtime : &s->app.scene;
  uint8_t blocked[MT_EDITOR_TILE_CELLS];
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i)
    blocked[i] = studio_nav_blocked(s, i) ? 1U : 0U;
  const int hw = MT_EDITOR_TILE_COLS / 2;
  const int hh = MT_EDITOR_TILE_ROWS / 2;
  if (s->nav_agent_id && s->nav_target_id) {
    const MtEditorNode *agent = NULL;
    const MtEditorNode *target = NULL;
    for (size_t i = 0; i < sc->count; ++i) {
      if (sc->nodes[i].id == s->nav_agent_id)
        agent = &sc->nodes[i];
      if (sc->nodes[i].id == s->nav_target_id)
        target = &sc->nodes[i];
    }
    if (agent && target) {
      const StudioGridCell start = {
          SDL_clamp((int)floorf(agent->transform.translation.x) + hw, 0,
                    MT_EDITOR_TILE_COLS - 1),
          SDL_clamp((int)floorf(agent->transform.translation.y) + hh, 0,
                    MT_EDITOR_TILE_ROWS - 1)};
      const StudioGridCell goal = {
          SDL_clamp((int)floorf(target->transform.translation.x) + hw, 0,
                    MT_EDITOR_TILE_COLS - 1),
          SDL_clamp((int)floorf(target->transform.translation.y) + hh, 0,
                    MT_EDITOR_TILE_ROWS - 1)};
      s->nav_path_len = studio_nav2d_find_path(blocked, MT_EDITOR_TILE_COLS,
                                               MT_EDITOR_TILE_ROWS, start, goal,
                                               s->nav_path, 64);
    } else {
      s->nav_path_len = 0;
    }
  } else {
    s->nav_path_len = 0;
  }
  s->nav_last_col_rev = s->tile_col_rev;

  if (s->ai_bank.count > 0) {
    for (int k = 0; k < s->ai_bank.count && k < STUDIO_AI_AGENTS_MAX; ++k) {
      StudioAiAgent *ai = &s->ai_bank.items[k];
      if (ai->mode != STUDIO_AI_CHASE) {
        ai->path_len = 0;
        continue;
      }
      const MtEditorNode *agent = NULL;
      const MtEditorNode *target = NULL;
      for (size_t i = 0; i < sc->count; ++i) {
        if (sc->nodes[i].id == ai->node_id)
          agent = &sc->nodes[i];
        if (ai->target_id != 0U && sc->nodes[i].id == ai->target_id)
          target = &sc->nodes[i];
      }
      if (!target) {
        for (size_t i = 0; i < sc->count; ++i) {
          if (sc->nodes[i].id != ai->node_id) {
            target = &sc->nodes[i];
            break;
          }
        }
      }
      if (!agent || !target) {
        ai->path_len = 0;
        continue;
      }
      const StudioGridCell start = {
          SDL_clamp((int)floorf(agent->transform.translation.x) + hw, 0,
                    MT_EDITOR_TILE_COLS - 1),
          SDL_clamp((int)floorf(agent->transform.translation.y) + hh, 0,
                    MT_EDITOR_TILE_ROWS - 1)};
      const StudioGridCell goal = {
          SDL_clamp((int)floorf(target->transform.translation.x) + hw, 0,
                    MT_EDITOR_TILE_COLS - 1),
          SDL_clamp((int)floorf(target->transform.translation.y) + hh, 0,
                    MT_EDITOR_TILE_ROWS - 1)};
      ai->path_len = studio_nav2d_find_path(blocked, MT_EDITOR_TILE_COLS,
                                            MT_EDITOR_TILE_ROWS, start, goal,
                                            ai->path, 64);
    }
    s->ai_last_col_rev = s->tile_col_rev;
  }
}

bool editor_tile_auto_collision(Studio *s) {
  if (!s || s->app.playing)
    return false;
  bool changed = false;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    const uint8_t next = (s->tiles.fg[i] != 0 && s->tiles.fg[i] != 5) ? 1U : 0U;
    if (s->tiles.col[i] != next) {
      changed = true;
      break;
    }
  }
  if (!changed) {
    studio_status(s, "Auto collision already up to date.");
    return false;
  }
  if (s->edit->tile_hist_count == 0)
    editor_tile_record(s);
  int solid_count = 0;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    const uint8_t next = (s->tiles.fg[i] != 0 && s->tiles.fg[i] != 5) ? 1U : 0U;
    s->tiles.col[i] = next;
    solid_count += (int)next;
  }
  studio_tiles_sync(s);
  if (s->nav_active || s->ai_bank.count > 0)
    studio_nav_recompute(s);
  editor_tile_record(s);
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Auto collision generated (%d solid tiles).",
               solid_count);
  studio_status(s, msg);
  return true;
}

bool editor_save_current(Studio *s) {
  const char *target = s->has_project ? s->scene_path : s->app.save_path;
  if (!s->has_project && !s->opened && SDL_GetPathInfo(target, NULL)) {
    studio_status(s, "Scene file already exists. Load it first or move it to "
                     "another folder.");
    return false;
  }
  const StudioSaveStatus st = studio_save_bundle(s, target);
  if (st == STUDIO_SAVE_ROLLBACK_FAILED) {
    studio_status(s, "Failed to save scene and rollback could not complete. "
                     "Recoverable backup (.bak) copies kept.");
    return false;
  }
  if (st != STUDIO_SAVE_OK) {
    studio_status(
        s, s->has_project
               ? "Failed to save project scene. Previous save and edits kept."
               : "Failed to save scene. Previous save and edits kept.");
    return false;
  }
  s->opened = true;
  workspace_mark_clean(s);
  if (s->has_project) {
    studio_autosave_discard(s);
    if (s->project_dir[0] && s->asset_registry.count > 0) {
      char meta_path[1100];
      if (SDL_snprintf(meta_path, sizeof meta_path, "%s/project.meta",
                       s->project_dir) < (int)sizeof meta_path)
        (void)studio_asset_reg_save(&s->asset_registry, meta_path);
    }
  }
  studio_status(s, s->has_project ? "Project scene saved." : "Scene saved.");
  return true;
}

bool editor_load_current(Studio *s) {
  if (s->app.playing)
    return false;
  studio_gizmo_cancel(s, false);
  if (s->has_project)
    return workspace_open_project_scene(s, s->scene_path);
  MtEditorTimeline timeline;
  SceneBanks *bank = (SceneBanks *)SDL_calloc(1, sizeof(*bank));
  SceneEffects fx;
  if (!bank ||
      !workspace_load_settings(s, s->app.save_path, &timeline, bank, &fx)) {
    workspace_free_bank_ptr(bank);
    return false;
  }
  TileSnap next_tiles = {0};
  if (studio_tiles_load(&next_tiles, s->app.save_path) < 0) {
    workspace_free_bank_ptr(bank);
    studio_status(s, "Failed to read tile file. Existing work kept.");
    return false;
  }
  StudioRule next_rules[STUDIO_RULES_MAX] = {0};
  int next_rule_count = 0;
  if (studio_rules_load(next_rules, STUDIO_RULES_MAX, s->app.save_path,
                        &next_rule_count) < 0) {
    workspace_free_bank_ptr(bank);
    studio_status(s, "Unsupported or corrupt rules file. Existing work kept.");
    return false;
  }
  if (mt_editor_app_command(&s->app, MT_ECMD_LOAD_SCENE) != MT_SUCCESS) {
    workspace_free_bank_ptr(bank);
    studio_status(s, "Operation failed. Check scene file and permissions.");
    return false;
  }
  studio_status(s, "Scene loaded from disk.");
  s->opened = true;
  studio_sel_clear(s);
  s->box_selecting = false;
  s->box_additive = false;
  s->picking_parent = false;
  s->row = 0;
  workspace_apply_settings(s, &timeline, bank, fx);
  workspace_free_bank_ptr(bank);
  s->tiles = next_tiles;
  s->edit->tile_hist_count = 0;
  s->edit->tile_hist_cursor = 0;
  studio_tiles_sync(s);
  s->studio_rule_count = next_rule_count;
  for (int i = 0; i < next_rule_count; ++i)
    s->studio_rules[i] = next_rules[i];
  workspace_mark_clean(s);
  studio_sys_hist_reset(s);
  for (size_t i = 0; i < s->app.scene.count; ++i)
    if (!studio_find(s, s->app.scene.nodes[i].asset))
      studio_status(s, "Missing sprite found. Select object and assign from "
                       "Content Drawer.");
  return true;
}

void editor_execute_pending(Studio *s) {
  const PendingAction act = s->edit->pending;
  char path[1024];
  char name[MT_PROJECT_NAME_MAX];
  SDL_strlcpy(path, s->edit->pending_path, sizeof(path));
  SDL_strlcpy(name, s->edit->pending_name, sizeof(name));
  s->edit->pending = PENDING_NONE;
  s->edit->pending_path[0] = '\0';
  s->edit->pending_name[0] = '\0';
  switch (act) {
  case PENDING_QUIT:
    s->quit_now = true;
    break;
  case PENDING_LOAD:
    editor_load_current(s);
    break;
  case PENDING_NEW_PROJECT:
    if (path[0])
      studio_new_project(s, path, name[0] ? name : NULL);
    else {
      SDL_ShowOpenFolderDialog(on_dialog_path, (void *)(intptr_t)1, s->window,
                               s->has_project ? s->project_dir : NULL, false);
      studio_status(s, "Select an empty folder for the new project.");
    }
    break;
  case PENDING_OPEN_PROJECT:
    if (path[0]) {
      if (!studio_open_project(s, path) && s->hub_open) {
        s->edit->hub_status_error = true;
        for (size_t i = 0; i < s->edit->hub_recent.count; ++i) {
          if (SDL_strcmp(s->edit->hub_recent.entries[i].path, path) == 0) {
            const uint64_t ts = s->edit->hub_recent.entries[i].last_opened_sec;
            MtHubRecentEntry refreshed = {0};
            if (mt_editor_hub_inspect_project(path, &refreshed) == MT_SUCCESS) {
              refreshed.last_opened_sec = ts;
              s->edit->hub_recent.entries[i] = refreshed;
            }
            break;
          }
        }
        studio_status(s, "Could not open project (missing or invalid).");
      }
    } else {
      static const SDL_DialogFileFilter filters[] = {
          {"mathot Project", "mtproj"}};
      SDL_ShowOpenFileDialog(on_dialog_path, (void *)(intptr_t)2, s->window,
                             filters, 1, s->has_project ? s->project_dir : NULL,
                             false);
      studio_status(s, "Select a project.mtproj file to open.");
    }
    break;
  case PENDING_CLOSE_PROJECT:
    (void)studio_close_project(s);
    break;
  case PENDING_NEW_SCENE:
    (void)editor_create_project_scene(s);
    break;
  case PENDING_SWITCH_SCENE:
    (void)editor_switch_next_scene(s);
    break;
  case PENDING_OPEN_SCENE:
    if (path[0])
      (void)editor_open_project_scene_name(s, path);
    break;
  case PENDING_DUPLICATE_SCENE:
    (void)editor_duplicate_project_scene(s);
    break;
  case PENDING_DELETE_SCENE:
    (void)editor_delete_project_scene(s, -1);
    break;
  default:
    break;
  }
}

void editor_request_guard(Studio *s, PendingAction act, const char *path,
                          const char *name) {
  if (s->app.playing && act != PENDING_QUIT)
    return;
  s->edit->pending = act;
  SDL_strlcpy(s->edit->pending_path, path ? path : "",
              sizeof(s->edit->pending_path));
  SDL_strlcpy(s->edit->pending_name, name ? name : "",
              sizeof(s->edit->pending_name));
  if (!studio_dirty(s)) {
    editor_execute_pending(s);
    return;
  }
  studio_status(s, "Unsaved changes. Choose Save, Discard, or Cancel.");
}
