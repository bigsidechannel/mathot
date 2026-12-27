#include "../src/platform/window.h"
#include "studio/studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static MtEditorNode *selection(Studio *s) {
  return s->app.selected < s->app.scene.count
             ? &s->app.scene.nodes[s->app.selected]
             : NULL;
}

static void frame_scene(Studio *s) {
  MtRect v = s->layout.viewport;
  s->home_zoom = fminf(v.width / 16, v.height / 9);
  s->app.camera = (MtCamera2){.zoom = s->home_zoom};
}

static void frame_selection(Studio *s) {
  float min_x = 0.0f, max_x = 0.0f, min_y = 0.0f, max_y = 0.0f;
  bool any = false;
  if (s->multi_sel_count > 0) {
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      const MtEditorNode *n = &s->app.scene.nodes[i];
      if (!studio_is_selected(s, n->id))
        continue;
      const float hx = fabsf(n->transform.scale.x) * 0.5f;
      const float hy = fabsf(n->transform.scale.y) * 0.5f;
      const float x0 = n->transform.translation.x - hx;
      const float x1 = n->transform.translation.x + hx;
      const float y0 = n->transform.translation.y - hy;
      const float y1 = n->transform.translation.y + hy;
      if (!any) {
        min_x = x0;
        max_x = x1;
        min_y = y0;
        max_y = y1;
        any = true;
      } else {
        if (x0 < min_x)
          min_x = x0;
        if (x1 > max_x)
          max_x = x1;
        if (y0 < min_y)
          min_y = y0;
        if (y1 > max_y)
          max_y = y1;
      }
    }
  }
  if (!any && s->app.selected < s->app.scene.count) {
    const MtEditorNode *n = &s->app.scene.nodes[s->app.selected];
    const float hx = fabsf(n->transform.scale.x) * 0.5f;
    const float hy = fabsf(n->transform.scale.y) * 0.5f;
    min_x = n->transform.translation.x - hx;
    max_x = n->transform.translation.x + hx;
    min_y = n->transform.translation.y - hy;
    max_y = n->transform.translation.y + hy;
    any = true;
  }
  if (!any) {
    frame_scene(s);
    return;
  }
  const MtRect v = s->layout.viewport;
  const float span_x = fmaxf(max_x - min_x, 2.0f);
  const float span_y = fmaxf(max_y - min_y, 2.0f);
  float zoom = fminf(v.width / (span_x * 2.5f), v.height / (span_y * 2.5f));
  const float min_z = fmaxf(s->home_zoom * 0.5f, 8.0f);
  const float max_z = fmaxf(s->home_zoom * 4.0f, min_z);
  if (zoom < min_z)
    zoom = min_z;
  if (zoom > max_z)
    zoom = max_z;
  s->app.camera.position =
      (MtVec2){(min_x + max_x) * 0.5f, (min_y + max_y) * 0.5f};
  s->app.camera.zoom = zoom;
  studio_status(s, "Camera framed on selection.");
}

static void load_prefab_refs_for_scene(Studio *s, const char *scene_full,
                                       bool reset_last) {
  if (reset_last)
    s->last_prefab_path[0] = '\0';
  s->prefab_ref_count = 0;
  int rc = 0;
  if (studio_prefab_refs_load(s->prefab_refs, STUDIO_PREFAB_REFS_MAX,
                              scene_full, &rc) > 0) {
    s->prefab_ref_count = rc;
    if (rc > 0)
      SDL_strlcpy(s->last_prefab_path, s->prefab_refs[rc - 1].prefab_path,
                  sizeof(s->last_prefab_path));
  }
}

static void mark_prefab_override(Studio *s, uint64_t node_id, unsigned mask) {
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == node_id)
      s->prefab_refs[i].override_mask |= mask;
  }
}

static void mark_clean(Studio *s) { s->saved_hash = studio_edit_hash(s); }

static bool initial_scene(Studio *s) {
  // Örnek içerik yalnız masaüstü uygulamasına aittir.
  studio_gizmo_cancel(s, false);
  MtEditorApp *a = &s->app;
  mt_editor_scene_free(&a->scene);
  mt_editor_scene_init(&a->scene);
  mt_editor_history_destroy(a->history);
  a->history = NULL;
  if (mt_editor_history_create(64, &a->history) != MT_SUCCESS)
    return false;
  static const struct {
    const char *name;
    int asset;
    float x, y, w, h;
  } nodes[] = {{"Pines", 1, -5.6f, .43f, 2.8f, 4.2f},
               {"Far Pine", 1, 5.55f, 1.58f, 1.7f, 2.7f},
               {"Main Island", 2, -3.75f, -2.58f, 7.7f, 2.9f},
               {"Overpass", 4, 4.65f, -.62f, 4.9f, 2.45f},
               {"Crate", 5, -4.48f, -.95f, 1.12f, 1.12f},
               {"Crystal", 3, 3.95f, 1.31f, 1.48f, 1.86f},
               {"Explorer", 0, -1.97f, -.61f, 1.56f, 1.64f}};
  for (size_t i = 0; i < SDL_arraysize(nodes); ++i) {
    MtEditorNode n = {.id = i + 1,
                      .visible = true,
                      .transform = {.scale = {nodes[i].w, nodes[i].h},
                                    .translation = {nodes[i].x, nodes[i].y}}};
    SDL_strlcpy(n.name, nodes[i].name, sizeof(n.name));
    SDL_strlcpy(n.asset, s->media[nodes[i].asset].path, sizeof(n.asset));
    if (mt_editor_scene_add(&a->scene, n) != MT_SUCCESS)
      return false;
  }
  a->next_id = a->scene.count + 1;
  a->selected = a->scene.count - 1;
  studio_sel_clear(s);
  s->box_selecting = false;
  s->box_additive = false;
  a->grid_snap = false;
  studio_anim_bank_clear(&s->anim_bank);
  studio_anim_runtime_stop(s);
  s->anim_preview_node_id = 0;
  s->selected_asset = -1;
  frame_scene(s);
  mark_clean(s);
  studio_status(
      s, "Sample scene  ·  Drag objects or drop sprites from Content Drawer.");
  return mt_editor_history_push(a->history, &a->scene, 0) == MT_SUCCESS;
}

static void record(Studio *s) {
  if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
    studio_status(s, "Failed to record action in history.");
  else if (s->has_project)
    (void)studio_autosave_write(s);
}

static void update_title(Studio *s) {
  if (!s->window)
    return;
  char title[256];
  if (s->has_project)
    SDL_snprintf(title, sizeof(title), "mathot   ·   %s", s->project.name);
  else
    SDL_strlcpy(title, "mathot   ·   2D Editor", sizeof(title));
  SDL_SetWindowTitle(s->window, title);
}

static const char *dir_basename(const char *path) {
  const char *base = path;
  for (const char *p = path; *p; ++p)
    if ((*p == '/' || *p == '\\') && p[1] != '\0')
      base = p + 1;
  return base[0] ? base : "New Project";
}

static bool ends_with_mtproj(const char *path) {
  const size_t n = SDL_strlen(path);
  return n >= 7 && SDL_strcasecmp(path + n - 7, ".mtproj") == 0;
}

static bool resolve_project_dir(const char *input, char *out_dir, size_t cap) {
  if (!input || !input[0])
    return false;
  SDL_PathInfo info;
  if (ends_with_mtproj(input)) {
    if (!SDL_GetPathInfo(input, &info) || info.type != SDL_PATHTYPE_FILE)
      return false;
    const char *slash = NULL;
    for (const char *p = input; *p; ++p)
      if (*p == '/' || *p == '\\')
        slash = p;
    const char *file = slash ? slash + 1 : input;
    if (SDL_strcmp(file, "project.mtproj") != 0)
      return false;
    const size_t len = slash ? (size_t)(slash - input) : 1;
    if (len == 0 || len >= cap)
      return false;
    if (slash) {
      SDL_memcpy(out_dir, input, len);
      out_dir[len] = '\0';
    } else {
      SDL_strlcpy(out_dir, ".", cap);
    }
    return true;
  }
  size_t len = SDL_strlen(input);
  while (len > 1 && (input[len - 1] == '/' || input[len - 1] == '\\'))
    --len;
  if (len >= cap)
    return false;
  SDL_memcpy(out_dir, input, len);
  out_dir[len] = '\0';
  return true;
}

static void apply_settings(Studio *s, const MtEditorTimeline *timeline,
                           const StudioAnimBank *bank, SceneEffects fx) {
  s->timeline = *timeline;
  if (bank)
    s->anim_bank = *bank;
  else
    studio_anim_bank_clear(&s->anim_bank);
  studio_anim_runtime_stop(s);
  s->anim_preview_node_id = 0;
  s->fx = fx;
  s->anim_selected = 0;
  s->anim_playing = false;
  s->anim_state = (MtAnimState){0};
  mt_particles2_clear(s->particles);
}

static bool load_settings(Studio *s, const char *path,
                          MtEditorTimeline *timeline, StudioAnimBank *bank,
                          SceneEffects *fx) {
  *timeline = (MtEditorTimeline){0};
  studio_anim_bank_clear(bank);
  *fx = studio_default_effects;
  if (studio_anim_bank_load(timeline, bank, path) < 0) {
    studio_status(s, "Failed to read animation file. Existing work kept.");
    return false;
  }
  if (studio_fx_load(fx, path) < 0) {
    studio_status(s, "Failed to read effects file. Existing work kept.");
    return false;
  }
  return true;
}

static void studio_refresh_scenes(Studio *s);

bool studio_new_project(Studio *s, const char *dir, const char *name) {
  if (!s || !dir || !dir[0] || s->app.playing)
    return false;
  const char *proj_name = (name && name[0]) ? name : dir_basename(dir);
  MtEditorProject proj = {0};
  const MtResult res = mt_editor_project_create(
      (MtProjectCreateSpec){.directory = dir, .name = proj_name}, &proj);
  if (res != MT_SUCCESS) {
    studio_status(s, "Failed to create project. Choose an empty folder; "
                     "existing work kept.");
    return false;
  }
  char scene_full[1024];
  if (SDL_snprintf(scene_full, sizeof(scene_full), "%s/%s", dir,
                   proj.main_scene) >= (int)sizeof(scene_full)) {
    studio_status(s, "Project path is too long; existing work kept.");
    return false;
  }
  MtEditorScene empty = {0};
  mt_editor_scene_init(&empty);
  MtEditorHistory *hist = NULL;
  if (mt_editor_scene_save(&empty, scene_full) != MT_SUCCESS ||
      mt_editor_history_create(64, &hist) != MT_SUCCESS ||
      mt_editor_history_push(hist, &empty, 0) != MT_SUCCESS) {
    mt_editor_history_destroy(hist);
    mt_editor_scene_free(&empty);
    studio_status(s, "Failed to write empty scene; existing work kept.");
    return false;
  }
  MtEditorApp *a = &s->app;
  studio_gizmo_cancel(s, false);
  mt_editor_scene_free(&a->scene);
  a->scene = empty;
  mt_editor_history_destroy(a->history);
  a->history = hist;
  s->tiles = (TileSnap){0};
  s->tile_hist_count = 0;
  s->tile_hist_cursor = 0;
  studio_tiles_sync(s);
  s->studio_rule_count = 0;
  apply_settings(s, &(MtEditorTimeline){0}, NULL, studio_default_effects);
  a->next_id = 1;
  a->selected = SIZE_MAX;
  studio_sel_clear(s);
  s->box_selecting = false;
  s->box_additive = false;
  a->dragging = false;
  s->row = 0;
  s->tree_collapsed_count = 0;
  s->inspector_scroll = 0.0f;
  s->editing = false;
  s->picking_parent = false;
  s->has_project = true;
  s->opened = true;
  s->project = proj;
  SDL_strlcpy(s->project_dir, dir, sizeof(s->project_dir));
  SDL_strlcpy(s->scene_path, scene_full, sizeof(s->scene_path));
  s->rule_hist_count = 0;
  s->layer_count = 0;
  s->locked_count = 0;
  s->tree_collapsed_count = 0;
  s->inspector_scroll = 0.0f;
  s->asset_folder[0] = '\0';
  s->folder_scroll = 0;
  s->anim_scroll = 0;
  load_prefab_refs_for_scene(s, scene_full, true);
  studio_refresh_scenes(s);
  studio_reload_assets(s);
  frame_scene(s);
  mark_clean(s);
  s->has_recovery = false;
  update_title(s);
  studio_status(s, "Empty project created.");
  return true;
}

static SDL_EnumerationResult SDLCALL collect_scene_cb(void *userdata,
                                                      const char *dirname,
                                                      const char *fname) {
  (void)dirname;
  Studio *s = (Studio *)userdata;
  const size_t len = SDL_strlen(fname);
  if (len <= 8 || SDL_strcmp(fname + len - 8, ".mtscene") != 0)
    return SDL_ENUM_CONTINUE;
  if (s->project_scene_count < 16)
    SDL_strlcpy(s->scene_list[s->project_scene_count++], fname,
                sizeof(s->scene_list[0]));
  return SDL_ENUM_CONTINUE;
}

static void studio_refresh_scenes(Studio *s) {
  s->project_scene_count = 0;
  s->scene_index = 0;
  if (!s->has_project || !s->project_dir[0])
    return;
  char scenes_dir[1100];
  SDL_snprintf(scenes_dir, sizeof(scenes_dir), "%s/scenes", s->project_dir);
  (void)SDL_EnumerateDirectory(scenes_dir, collect_scene_cb, s);
  for (int i = 0; i < s->project_scene_count; ++i) {
    for (int j = i + 1; j < s->project_scene_count; ++j) {
      if (SDL_strcmp(s->scene_list[i], s->scene_list[j]) > 0) {
        char tmp[64];
        SDL_strlcpy(tmp, s->scene_list[i], sizeof(tmp));
        SDL_strlcpy(s->scene_list[i], s->scene_list[j], sizeof(tmp));
        SDL_strlcpy(s->scene_list[j], tmp, sizeof(tmp));
      }
    }
  }
  const char *cur = SDL_strrchr(s->scene_path, '/');
  cur = cur ? cur + 1 : s->scene_path;
  for (int i = 0; i < s->project_scene_count; ++i)
    if (SDL_strcmp(s->scene_list[i], cur) == 0)
      s->scene_index = i;
}

static bool open_project_scene(Studio *s, const char *scene_full) {
  if (!s || !s->has_project || !scene_full || !scene_full[0] || s->app.playing)
    return false;
  MtEditorScene loaded = {0};
  mt_editor_scene_init(&loaded);
  if (SDL_GetPathInfo(scene_full, NULL)) {
    if (mt_editor_scene_load(scene_full, &loaded) != MT_SUCCESS) {
      mt_editor_scene_free(&loaded);
      studio_status(s, "Corrupt scene file. Existing work kept.");
      return false;
    }
  }
  MtEditorTimeline timeline;
  StudioAnimBank *bank = (StudioAnimBank *)SDL_calloc(1, sizeof(*bank));
  SceneEffects fx;
  if (!bank || !load_settings(s, scene_full, &timeline, bank, &fx)) {
    SDL_free(bank);
    mt_editor_scene_free(&loaded);
    return false;
  }
  TileSnap next_tiles = {0};
  if (studio_tiles_load(&next_tiles, scene_full) < 0) {
    SDL_free(bank);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Unsupported or corrupt tile file. Existing work kept.");
    return false;
  }
  StudioRule next_rules[STUDIO_RULES_MAX] = {0};
  int next_rule_count = 0;
  if (studio_rules_load(next_rules, STUDIO_RULES_MAX, scene_full,
                        &next_rule_count) < 0) {
    SDL_free(bank);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Unsupported or corrupt rules file. Existing work kept.");
    return false;
  }
  MtEditorHistory *hist = NULL;
  if (mt_editor_history_create(64, &hist) != MT_SUCCESS ||
      mt_editor_history_push(hist, &loaded, 0) != MT_SUCCESS) {
    SDL_free(bank);
    mt_editor_history_destroy(hist);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Failed to initialize history. Existing work kept.");
    return false;
  }
  MtEditorApp *a = &s->app;
  studio_gizmo_cancel(s, false);
  mt_editor_scene_free(&a->scene);
  a->scene = loaded;
  mt_editor_history_destroy(a->history);
  a->history = hist;
  s->tiles = next_tiles;
  s->tile_hist_count = 0;
  s->tile_hist_cursor = 0;
  studio_tiles_sync(s);
  s->studio_rule_count = next_rule_count;
  s->rule_hist_count = 0;
  for (int i = 0; i < next_rule_count; ++i)
    s->studio_rules[i] = next_rules[i];
  apply_settings(s, &timeline, bank, fx);
  SDL_free(bank);
  uint64_t max_id = 0;
  for (size_t i = 0; i < a->scene.count; ++i)
    if (a->scene.nodes[i].id > max_id)
      max_id = a->scene.nodes[i].id;
  a->next_id = max_id == UINT64_MAX ? 1 : max_id + 1;
  a->selected = a->scene.count > 0 ? 0 : SIZE_MAX;
  studio_sel_clear(s);
  s->box_selecting = false;
  s->box_additive = false;
  a->dragging = false;
  s->row = 0;
  s->tree_collapsed_count = 0;
  s->inspector_scroll = 0.0f;
  s->editing = false;
  s->picking_parent = false;
  SDL_strlcpy(s->scene_path, scene_full, sizeof(s->scene_path));
  load_prefab_refs_for_scene(s, scene_full, false);
  if (studio_layers_load(s, scene_full) < 0) {
    s->layer_count = 0;
    s->locked_count = 0;
  }
  studio_refresh_scenes(s);
  frame_scene(s);
  mark_clean(s);
  s->has_recovery = studio_autosave_exists(scene_full);
  update_title(s);
  studio_status(s, s->has_recovery
                       ? "Scene opened. Autosave recovery available."
                       : "Scene opened.");
  return true;
}

static bool create_project_scene(Studio *s) {
  if (!s || !s->has_project || s->app.playing)
    return false;
  char candidate[1100];
  bool found = false;
  for (int n = 2; n <= 32; ++n) {
    SDL_snprintf(candidate, sizeof(candidate), "%s/scenes/scene%d.mtscene",
                 s->project_dir, n);
    if (!SDL_GetPathInfo(candidate, NULL)) {
      found = true;
      break;
    }
  }
  if (!found) {
    studio_status(s, "Could not generate a new scene name.");
    return false;
  }
  MtEditorScene empty = {0};
  mt_editor_scene_init(&empty);
  const bool ok = mt_editor_scene_save(&empty, candidate) == MT_SUCCESS;
  mt_editor_scene_free(&empty);
  if (!ok || !open_project_scene(s, candidate)) {
    studio_status(s, "Failed to create new scene. Existing work kept.");
    return false;
  }
  studio_status(s, "New scene created.");
  return true;
}

static bool switch_next_scene(Studio *s) {
  if (!s || !s->has_project || s->app.playing)
    return false;
  studio_refresh_scenes(s);
  if (s->project_scene_count < 2)
    return false;
  const int next = (s->scene_index + 1) % s->project_scene_count;
  char full[1100];
  SDL_snprintf(full, sizeof(full), "%s/scenes/%s", s->project_dir,
               s->scene_list[next]);
  return open_project_scene(s, full);
}

bool studio_open_project(Studio *s, const char *path) {
  if (!s || !path || !path[0] || s->app.playing)
    return false;
  char dir[1024];
  if (!resolve_project_dir(path, dir, sizeof(dir))) {
    studio_status(s, "Failed to open project file. Existing work kept.");
    return false;
  }
  MtEditorProject proj = {0};
  if (mt_editor_project_open(dir, &proj) != MT_SUCCESS) {
    studio_status(s, "Invalid or missing project. Existing work kept.");
    return false;
  }
  char scene_full[1024];
  if (SDL_snprintf(scene_full, sizeof(scene_full), "%s/%s", dir,
                   proj.main_scene) >= (int)sizeof(scene_full)) {
    studio_status(s, "Scene path is too long. Existing work kept.");
    return false;
  }
  MtEditorScene loaded = {0};
  mt_editor_scene_init(&loaded);
  if (SDL_GetPathInfo(scene_full, NULL)) {
    if (mt_editor_scene_load(scene_full, &loaded) != MT_SUCCESS) {
      mt_editor_scene_free(&loaded);
      studio_status(s, "Corrupt scene file. Existing work kept.");
      return false;
    }
  }
  MtEditorTimeline timeline;
  StudioAnimBank *bank = (StudioAnimBank *)SDL_calloc(1, sizeof(*bank));
  SceneEffects fx;
  if (!bank || !load_settings(s, scene_full, &timeline, bank, &fx)) {
    SDL_free(bank);
    mt_editor_scene_free(&loaded);
    return false;
  }
  TileSnap next_tiles = {0};
  if (studio_tiles_load(&next_tiles, scene_full) < 0) {
    SDL_free(bank);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Unsupported or corrupt tile file. Existing work kept.");
    return false;
  }
  StudioRule next_rules[STUDIO_RULES_MAX] = {0};
  int next_rule_count = 0;
  if (studio_rules_load(next_rules, STUDIO_RULES_MAX, scene_full,
                        &next_rule_count) < 0) {
    SDL_free(bank);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Unsupported or corrupt rules file. Existing work kept.");
    return false;
  }
  MtEditorHistory *hist = NULL;
  if (mt_editor_history_create(64, &hist) != MT_SUCCESS ||
      mt_editor_history_push(hist, &loaded, 0) != MT_SUCCESS) {
    SDL_free(bank);
    mt_editor_history_destroy(hist);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Failed to initialize history. Existing work kept.");
    return false;
  }
  MtEditorApp *a = &s->app;
  studio_gizmo_cancel(s, false);
  mt_editor_scene_free(&a->scene);
  a->scene = loaded;
  mt_editor_history_destroy(a->history);
  a->history = hist;
  s->tiles = next_tiles;
  s->tile_hist_count = 0;
  s->tile_hist_cursor = 0;
  studio_tiles_sync(s);
  s->studio_rule_count = next_rule_count;
  for (int i = 0; i < next_rule_count; ++i)
    s->studio_rules[i] = next_rules[i];
  apply_settings(s, &timeline, bank, fx);
  SDL_free(bank);
  uint64_t max_id = 0;
  for (size_t i = 0; i < a->scene.count; ++i)
    if (a->scene.nodes[i].id > max_id)
      max_id = a->scene.nodes[i].id;
  a->next_id = max_id == UINT64_MAX ? 1 : max_id + 1;
  a->selected = a->scene.count > 0 ? 0 : SIZE_MAX;
  studio_sel_clear(s);
  s->box_selecting = false;
  s->box_additive = false;
  a->dragging = false;
  s->row = 0;
  s->tree_collapsed_count = 0;
  s->inspector_scroll = 0.0f;
  s->editing = false;
  s->picking_parent = false;
  s->has_project = true;
  s->opened = true;
  s->project = proj;
  SDL_strlcpy(s->project_dir, dir, sizeof(s->project_dir));
  SDL_strlcpy(s->scene_path, scene_full, sizeof(s->scene_path));
  s->rule_hist_count = 0;
  s->tree_collapsed_count = 0;
  s->inspector_scroll = 0.0f;
  s->asset_folder[0] = '\0';
  s->folder_scroll = 0;
  s->anim_scroll = 0;
  load_prefab_refs_for_scene(s, scene_full, true);
  if (studio_layers_load(s, scene_full) < 0) {
    s->layer_count = 0;
    s->locked_count = 0;
  }
  studio_refresh_scenes(s);
  studio_reload_assets(s);
  frame_scene(s);
  mark_clean(s);
  s->has_recovery = studio_autosave_exists(scene_full);
  update_title(s);
  studio_status(s, s->has_recovery
                       ? "Project opened. Autosave recovery available."
                       : "Project opened.");
  bool missing_visual = false;
  for (size_t i = 0; i < a->scene.count; ++i) {
    if (!studio_find(s, a->scene.nodes[i].asset)) {
      missing_visual = true;
      break;
    }
  }
  for (int c = 0; !missing_visual && c < s->anim_bank.count; ++c) {
    const StudioAnimClip *clip = &s->anim_bank.clips[c];
    for (size_t j = 0; j < clip->count; ++j) {
      if (clip->sources[j].kind == STUDIO_ANIM_SRC_PNG_PATH) {
        const Media *m = studio_find(s, clip->sources[j].data.png.path);
        if (!m || m->broken || m->audio || !m->texture.id) {
          missing_visual = true;
          break;
        }
      } else if (clip->sources[j].kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        if (!studio_atlas_find_frame(s, clip->sources[j].data.atlas.atlas_path,
                                     clip->sources[j].data.atlas.frame_id)) {
          missing_visual = true;
          break;
        }
      }
    }
  }
  if (!missing_visual) {
    for (int i = 0; i < s->atlas_count; ++i) {
      if (s->atlases[i].broken) {
        missing_visual = true;
        break;
      }
    }
  }
  if (missing_visual)
    studio_status(
        s,
        "Project opened with missing sprite(s). Assign from Content Drawer.");
  return true;
}

static Uint32 dialog_event_type = 0;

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

static void tile_record(Studio *s) {
  if (s->tile_hist_count == 0) {
    s->tile_hist[0] = s->tiles;
    s->tile_hist_count = 1;
    s->tile_hist_cursor = 1;
    return;
  }
  if (s->tile_hist_cursor < s->tile_hist_count)
    s->tile_hist_count = s->tile_hist_cursor;
  if (s->tile_hist_count >= 32) {
    for (int i = 1; i < 32; ++i)
      s->tile_hist[i - 1] = s->tile_hist[i];
    s->tile_hist_count = 31;
  }
  s->tile_hist[s->tile_hist_count++] = s->tiles;
  s->tile_hist_cursor = s->tile_hist_count;
}

static bool tile_paint_cell(Studio *s, MtVec2 world_pos) {
  const int col =
      (int)floorf(world_pos.x + ((float)MT_EDITOR_TILE_COLS * 0.5f));
  const int row =
      (int)floorf(world_pos.y + ((float)MT_EDITOR_TILE_ROWS * 0.5f));
  if (col < 0 || col >= MT_EDITOR_TILE_COLS || row < 0 ||
      row >= MT_EDITOR_TILE_ROWS)
    return false;
  const int idx = row * MT_EDITOR_TILE_COLS + col;
  const uint8_t val = s->tile_erase ? 0 : 1;
  uint8_t *layer = s->app.tool == MT_ETOOL_COLLIDER_PAINT ? s->tiles.col
                   : s->tile_layer == 0                   ? s->tiles.bg
                                                          : s->tiles.fg;
  if (layer[idx] == val)
    return false;
  layer[idx] = val;
  studio_tiles_sync(s);
  return true;
}

static bool save_current(Studio *s) {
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
  mark_clean(s);
  if (s->has_project)
    studio_autosave_discard(s);
  studio_status(s, s->has_project ? "Project scene saved." : "Scene saved.");
  return true;
}

static bool load_current(Studio *s) {
  if (s->app.playing)
    return false;
  studio_gizmo_cancel(s, false);
  if (s->has_project)
    return open_project_scene(s, s->scene_path);
  MtEditorTimeline timeline;
  StudioAnimBank *bank = (StudioAnimBank *)SDL_calloc(1, sizeof(*bank));
  SceneEffects fx;
  if (!bank || !load_settings(s, s->app.save_path, &timeline, bank, &fx)) {
    SDL_free(bank);
    return false;
  }
  TileSnap next_tiles = {0};
  if (studio_tiles_load(&next_tiles, s->app.save_path) < 0) {
    SDL_free(bank);
    studio_status(s, "Failed to read tile file. Existing work kept.");
    return false;
  }
  if (mt_editor_app_command(&s->app, MT_ECMD_LOAD_SCENE) != MT_SUCCESS) {
    SDL_free(bank);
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
  apply_settings(s, &timeline, bank, fx);
  SDL_free(bank);
  s->tiles = next_tiles;
  s->tile_hist_count = 0;
  s->tile_hist_cursor = 0;
  studio_tiles_sync(s);
  (void)studio_rules_load(s->studio_rules, STUDIO_RULES_MAX, s->app.save_path,
                          &s->studio_rule_count);
  mark_clean(s);
  for (size_t i = 0; i < s->app.scene.count; ++i)
    if (!studio_find(s, s->app.scene.nodes[i].asset))
      studio_status(s, "Missing sprite found. Select object and assign from "
                       "Content Drawer.");
  return true;
}

static void execute_pending(Studio *s) {
  const PendingAction act = s->pending;
  char path[1024];
  char name[MT_PROJECT_NAME_MAX];
  SDL_strlcpy(path, s->pending_path, sizeof(path));
  SDL_strlcpy(name, s->pending_name, sizeof(name));
  s->pending = PENDING_NONE;
  s->pending_path[0] = '\0';
  s->pending_name[0] = '\0';
  switch (act) {
  case PENDING_QUIT:
    s->quit_now = true;
    break;
  case PENDING_LOAD:
    load_current(s);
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
    if (path[0])
      studio_open_project(s, path);
    else {
      static const SDL_DialogFileFilter filters[] = {
          {"mathot Project", "mtproj"}};
      SDL_ShowOpenFileDialog(on_dialog_path, (void *)(intptr_t)2, s->window,
                             filters, 1, s->has_project ? s->project_dir : NULL,
                             false);
      studio_status(s, "Select a project.mtproj file to open.");
    }
    break;
  case PENDING_NEW_SCENE:
    (void)create_project_scene(s);
    break;
  case PENDING_SWITCH_SCENE:
    (void)switch_next_scene(s);
    break;
  default:
    break;
  }
}

static void request_guard(Studio *s, PendingAction act, const char *path,
                          const char *name) {
  if (s->app.playing && act != PENDING_QUIT)
    return;
  s->pending = act;
  SDL_strlcpy(s->pending_path, path ? path : "", sizeof(s->pending_path));
  SDL_strlcpy(s->pending_name, name ? name : "", sizeof(s->pending_name));
  if (!studio_dirty(s)) {
    execute_pending(s);
    return;
  }
  studio_status(s, "Unsaved changes. Choose Save, Discard, or Cancel.");
}

static bool preview_input(Studio *s, uint64_t elapsed_ns, bool test_right);

static void push_diag(Studio *s, uint64_t node_id, const char *text) {
  if (s->diag_count >= DIAG_MAX) {
    for (int i = 1; i < DIAG_MAX; ++i)
      s->diags[i - 1] = s->diags[i];
    s->diag_count = DIAG_MAX - 1;
  }
  DiagEntry *e = &s->diags[s->diag_count++];
  e->node_id = node_id;
  SDL_strlcpy(e->message, text, sizeof(e->message));
}

static MtEditorNode *find_node_by_id(MtEditorScene *scene, uint64_t id) {
  for (size_t i = 0; i < scene->count; ++i)
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  return NULL;
}

static void diagnose_rules(Studio *s) {
  for (int i = 0; i < s->studio_rule_count; ++i) {
    const StudioRule *r = &s->studio_rules[i];
    char msg[128];
    if (r->trigger < SR_TRIG_INPUT || r->trigger > SR_TRIG_TIMER ||
        r->effect < SR_ACT_MOVE || r->effect > SR_ACT_ADD_SCORE) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Invalid rule type", i + 1);
      push_diag(s, r->source_id, msg);
      continue;
    }
    if (r->source_id != 0 && !find_node_by_id(&s->app.scene, r->source_id)) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken source object #%llu",
                   i + 1, (unsigned long long)r->source_id);
      push_diag(s, 0, msg);
    }
    if (r->trigger == SR_TRIG_COLLIDE &&
        !find_node_by_id(&s->app.scene, r->target_id)) {
      SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken target object #%llu",
                   i + 1, (unsigned long long)r->target_id);
      push_diag(s, r->source_id, msg);
    }
    if (r->effect == SR_ACT_PLAY_AUDIO) {
      Media *m = studio_find(s, r->payload);
      if (!m || !m->audio || m->broken) {
        SDL_snprintf(msg, sizeof(msg), "Rule #%d · Broken audio asset: %s",
                     i + 1, r->payload);
        push_diag(s, r->source_id, msg);
      }
    }
    if (r->trigger == SR_TRIG_TIMER && r->interval_ms == 0) {
      SDL_snprintf(msg, sizeof(msg),
                   "Rule #%d · Zero-duration infinite loop rejected", i + 1);
      push_diag(s, r->source_id, msg);
    }
  }
}

static void diagnose_anim(Studio *s) {
  for (int c = 0; c < s->anim_bank.count; ++c) {
    const StudioAnimClip *clip = &s->anim_bank.clips[c];
    const MtEditorNode *node = find_node_by_id(&s->app.scene, clip->node_id);
    char msg[128];
    if (!node) {
      SDL_snprintf(msg, sizeof(msg), "Animation clip · Broken object #%llu",
                   (unsigned long long)clip->node_id);
      push_diag(s, 0, msg);
      continue;
    }
    if (clip->count == 0) {
      SDL_snprintf(msg, sizeof(msg), "#%llu %s · Empty animation clip",
                   (unsigned long long)node->id, node->name);
      push_diag(s, node->id, msg);
      continue;
    }
    for (size_t j = 0; j < clip->count; ++j) {
      const StudioAnimFrameSource *src = &clip->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
        Media *m = studio_find(s, src->data.png.path);
        if (!m) {
          SDL_snprintf(
              msg, sizeof(msg), "#%llu %s · Missing animation frame: %s",
              (unsigned long long)node->id, node->name, src->data.png.path);
          push_diag(s, node->id, msg);
        } else if (m->broken || m->audio || !m->texture.id) {
          SDL_snprintf(
              msg, sizeof(msg), "#%llu %s · Broken animation frame: %s",
              (unsigned long long)node->id, node->name, src->data.png.path);
          push_diag(s, node->id, msg);
        }
      } else if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        const StudioAtlas *at =
            studio_atlas_find(s, src->data.atlas.atlas_path);
        if (!at) {
          SDL_snprintf(msg, sizeof(msg), "#%llu %s · Missing atlas: %s",
                       (unsigned long long)node->id, node->name,
                       src->data.atlas.atlas_path);
          push_diag(s, node->id, msg);
        } else if (at->broken) {
          SDL_snprintf(msg, sizeof(msg), "#%llu %s · Broken atlas (%s): %s",
                       (unsigned long long)node->id, node->name, at->name,
                       at->error[0] ? at->error : "invalid format");
          push_diag(s, node->id, msg);
        } else if (!studio_atlas_find_frame(s, src->data.atlas.atlas_path,
                                            src->data.atlas.frame_id)) {
          SDL_snprintf(msg, sizeof(msg),
                       "#%llu %s · Missing atlas frame: %s#%s",
                       (unsigned long long)node->id, node->name, at->name,
                       src->data.atlas.frame_id);
          push_diag(s, node->id, msg);
        }
      }
    }
  }
  for (int i = 0; i < s->atlas_count; ++i) {
    if (!s->atlases[i].broken)
      continue;
    bool already = false;
    for (int d = 0; d < s->diag_count; ++d) {
      if (SDL_strstr(s->diags[d].message, s->atlases[i].name) != NULL) {
        already = true;
        break;
      }
    }
    if (!already) {
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Broken atlas (%s): %s",
                   s->atlases[i].name,
                   s->atlases[i].error[0] ? s->atlases[i].error : "invalid");
      push_diag(s, 0, msg);
    }
  }
}

static void diagnose_scene(Studio *s) {
  s->diag_count = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    char msg[128];
    if (n->asset[0] != '\0') {
      Media *m = studio_find(s, n->asset);
      if (!m) {
        SDL_snprintf(msg, sizeof(msg), "#%llu %s · Missing sprite: %s",
                     (unsigned long long)n->id, n->name, n->asset);
        push_diag(s, n->id, msg);
      } else if (m->broken) {
        SDL_snprintf(msg, sizeof(msg), "#%llu %s · Broken asset: %s",
                     (unsigned long long)n->id, n->name, n->asset);
        push_diag(s, n->id, msg);
      }
    }
    const MtTransform2 t = n->transform;
    if (!isfinite(t.translation.x) || !isfinite(t.translation.y) ||
        !isfinite(t.scale.x) || !isfinite(t.scale.y) || !isfinite(t.radians) ||
        fabsf(t.scale.x) < 0.05f || fabsf(t.scale.y) < 0.05f) {
      SDL_snprintf(msg, sizeof(msg), "#%llu %s · Invalid transform data",
                   (unsigned long long)n->id, n->name);
      push_diag(s, n->id, msg);
    }
  }
  diagnose_rules(s);
  diagnose_anim(s);
}

static void delete_selected_nodes(Studio *s);
static void reconcile_selection(Studio *s, uint64_t preferred_id);

static void command(Studio *s, MtEditorCmd cmd) {
  studio_gizmo_cancel(s, false);
  if (cmd == MT_ECMD_DELETE_NODE) {
    delete_selected_nodes(s);
    return;
  }
  if (cmd == MT_ECMD_UNDO || cmd == MT_ECMD_REDO) {
    if (s->app.playing) {
      studio_status(s, cmd == MT_ECMD_UNDO ? "Cannot undo while playing."
                                           : "Cannot redo while playing.");
      return;
    }
    if (cmd == MT_ECMD_UNDO && s->app.tool != MT_ETOOL_SELECT &&
        s->tile_hist_cursor >= 2) {
      --s->tile_hist_cursor;
      s->tiles = s->tile_hist[s->tile_hist_cursor - 1];
      studio_tiles_sync(s);
      studio_status(s, "Undid tile edit.");
      return;
    }
    if (cmd == MT_ECMD_REDO && s->app.tool != MT_ETOOL_SELECT &&
        s->tile_hist_cursor < s->tile_hist_count) {
      s->tiles = s->tile_hist[s->tile_hist_cursor++];
      studio_tiles_sync(s);
      studio_status(s, "Redid tile edit.");
      return;
    }
    const uint64_t prev_id = selection(s) ? selection(s)->id : 0U;
    bool applied = false;
    const MtResult res =
        cmd == MT_ECMD_UNDO
            ? mt_editor_history_undo(s->app.history, &s->app.scene, &applied)
            : mt_editor_history_redo(s->app.history, &s->app.scene, &applied);
    if (res != MT_SUCCESS) {
      studio_status(s, cmd == MT_ECMD_UNDO ? "Failed to undo action."
                                           : "Failed to redo action.");
      return;
    }
    if (!applied) {
      studio_status(s, cmd == MT_ECMD_UNDO ? "Nothing to undo."
                                           : "Nothing to redo.");
      return;
    }
    s->picking_parent = false;
    reconcile_selection(s, prev_id);
    if (s->has_project)
      (void)studio_autosave_write(s);
    studio_status(s,
                  cmd == MT_ECMD_UNDO ? "Undid last action." : "Redid action.");
    return;
  }
  if (cmd == MT_ECMD_SAVE_SCENE) {
    save_current(s);
    return;
  }
  if (cmd == MT_ECMD_LOAD_SCENE) {
    request_guard(s, PENDING_LOAD, NULL, NULL);
    return;
  }
  if (cmd == MT_ECMD_ADD_NODE && s->app.playing) {
    studio_status(s, "Cannot add objects while playing.");
    return;
  }
  if (cmd == MT_ECMD_ADD_RULE && s->app.playing) {
    studio_status(s, "Cannot add rules while playing.");
    return;
  }
  if (cmd == MT_ECMD_TOGGLE_PLAY) {
    SDL_DestroyAudioStream(s->sound);
    s->sound = NULL;
    s->pan = false;
    s->box_selecting = false;
    s->box_additive = false;
    s->drag_asset = -1;
    s->field = -1;
    s->picking_parent = false;
    s->tick_remainder_ns = 0;
    s->rule_trace_count = 0;
    s->rule_trace_total = 0;
    s->rule_trace_step = 0;
    if (!s->app.playing) {
      s->anim_playing = false;
      s->anim_preview_node_id = 0;
      s->rule_audio_fires = 0;
      s->rule_scene_switches = 0;
      s->switched_scene[0] = '\0';
      s->runtime_scene_switched = false;
      for (int k = 0; k < s->studio_rule_count; ++k) {
        s->studio_rules[k].elapsed_ns = 0;
        s->studio_rules[k].contact_latch = false;
      }
      diagnose_scene(s);
    } else {
      studio_anim_runtime_stop(s);
      if (s->runtime_scene_switched) {
        s->studio_rule_count = s->play_backup_rules.count;
        if (s->studio_rule_count > 0)
          SDL_memcpy(s->studio_rules, s->play_backup_rules.items,
                     (size_t)s->studio_rule_count * sizeof(StudioRule));
        s->tiles = s->play_backup_tiles;
        s->fx = s->play_backup_fx;
        s->timeline = s->play_backup_timeline;
        s->anim_bank = s->play_backup_anim_bank;
        studio_tiles_sync(s);
        s->runtime_scene_switched = false;
      }
    }
  }
  if (mt_editor_app_command(&s->app, cmd) != MT_SUCCESS) {
    studio_status(s, "Operation failed. Check scene file and permissions.");
    return;
  }
  switch (cmd) {
  case MT_ECMD_ADD_NODE:
    studio_status(s, "Object added.");
    break;
  case MT_ECMD_DELETE_NODE:
    studio_status(s, "Selected object deleted.");
    break;
  case MT_ECMD_UNDO:
    studio_status(s, "Undid last action.");
    break;
  case MT_ECMD_REDO:
    studio_status(s, "Redid action.");
    break;
  case MT_ECMD_TOGGLE_SNAP:
    studio_status(s, s->app.grid_snap ? "Grid snap enabled."
                                      : "Grid snap disabled.");
    break;
  case MT_ECMD_TOGGLE_PLAY:
    studio_status(s, s->app.playing ? "Preview started." : "Preview stopped.");
    break;
  case MT_ECMD_ADD_RULE:
    studio_status(s, "Score rule added.");
    break;
  case MT_ECMD_EXPORT_MANIFEST:
    studio_status(s, "Asset manifest exported.");
    break;
  case MT_ECMD_ZOOM_IN:
    studio_status(s, "Zoomed in.");
    break;
  case MT_ECMD_ZOOM_OUT:
    studio_status(s, "Zoomed out.");
    break;
  default:
    break;
  }
  if (cmd == MT_ECMD_TOGGLE_PLAY && s->app.playing)
    studio_anim_runtime_start(s);
  if (cmd == MT_ECMD_TOGGLE_PLAY && s->app.playing && s->diag_count > 0) {
    s->filter = 3;
    s->show_log = true;
    s->hide_bottom = false;
    s->offset = 0;
    studio_apply_layout(s);
    char note[128];
    SDL_snprintf(note, sizeof(note),
                 "Preview has %d diagnostic warning(s). Check Diagnostics.",
                 s->diag_count);
    studio_status(s, note);
  }
  if (cmd == MT_ECMD_ADD_NODE) {
    studio_sel_clear(s);
    s->picking_parent = false;
    s->row = SDL_max(0, (int)s->app.scene.count - 1);
    if (s->has_project)
      (void)studio_autosave_write(s);
  }
}

static MtVec2 world(Studio *s) {
  MtRect r = s->layout.viewport;
  MtVec2 point = {0};
  mt_camera2_screen_to_world(
      s->app.camera, (uint32_t)r.width, (uint32_t)r.height,
      (MtVec2){s->mouse.x - r.x, s->mouse.y - r.y}, &point);
  return point;
}

static float *property(MtEditorNode *n, int i) {
  switch (i) {
  case 0:
    return &n->transform.translation.x;
  case 1:
    return &n->transform.translation.y;
  case 2:
    return &n->transform.scale.x;
  case 3:
    return &n->transform.scale.y;
  default:
    return &n->transform.radians;
  }
}

static bool parse_number(const char *text, float *out) {
  while (*text == ' ' || *text == '\t')
    ++text;
  if (!*text)
    return false;
  const char *p = text;
  if (*p == '+' || *p == '-')
    ++p;
  bool digits = false;
  while (*p >= '0' && *p <= '9') {
    digits = true;
    ++p;
  }
  if (*p == '.') {
    ++p;
    while (*p >= '0' && *p <= '9') {
      digits = true;
      ++p;
    }
  }
  if (!digits)
    return false;
  while (*p == ' ' || *p == '\t')
    ++p;
  if (*p != '\0')
    return false;
  char *end = NULL;
  double value = strtod(text, &end);
  if (end == text || !isfinite(value) || fabs(value) > 100000.0)
    return false;
  *out = (float)value;
  return true;
}

static void finish_edit(Studio *s, bool commit) {
  if (!s->editing)
    return;
  MtEditorNode *n = selection(s);
  if (commit && n) {
    if (s->edit_field < 0) {
      if (s->input[0] && !SDL_strpbrk(s->input, "|\r\n")) {
        SDL_strlcpy(n->name, s->input, sizeof(n->name));
        mark_prefab_override(s, n->id, PREFAB_OVR_NAME);
        record(s);
        studio_status(s, "Object name updated.");
      } else {
        studio_status(s, "Invalid name. Previous name kept.");
      }
    } else {
      float value = 0.0f;
      if (!parse_number(s->input, &value)) {
        studio_status(s, "Invalid number. Previous value kept.");
      } else if ((s->edit_field == 2 || s->edit_field == 3) && value < 0.1f) {
        studio_status(s, "Scale must be at least 0.10. Previous value kept.");
      } else {
        if (s->edit_field == 4)
          value *= 0.017453293f;
        *property(n, s->edit_field) = value;
        if (s->edit_field == 2 || s->edit_field == 3)
          mark_prefab_override(s, n->id, PREFAB_OVR_SCALE);
        record(s);
        studio_status(s, "Property updated.");
      }
    }
  }
  SDL_StopTextInput(s->window);
  s->editing = false;
  s->edit_field = -1;
}

static void add_contact_rule(Studio *s, StudioEffect effect) {
  const MtEditorNode *source = selection(s);
  if (!source) {
    studio_status(s, "Select an object before adding a collide rule.");
    return;
  }
  if (s->studio_rule_count >= STUDIO_RULES_MAX) {
    studio_status(s, "Project rule limit reached.");
    return;
  }
  const MtEditorNode *target = NULL;
  for (size_t k = s->app.scene.count; k > 0; --k) {
    if (s->app.scene.nodes[k - 1].id != source->id) {
      target = &s->app.scene.nodes[k - 1];
      break;
    }
  }
  if (!target) {
    studio_status(s, "Add a second object to the scene as collide target.");
    return;
  }
  StudioRule rule = {.trigger = SR_TRIG_COLLIDE,
                     .effect = effect,
                     .source_id = source->id,
                     .target_id = target->id};
  if (effect == SR_ACT_PLAY_AUDIO) {
    for (int m = 0; m < s->count; ++m) {
      if (s->media[m].audio && !s->media[m].broken) {
        SDL_strlcpy(rule.payload, s->media[m].path, sizeof(rule.payload));
        break;
      }
    }
    if (!rule.payload[0]) {
      studio_status(s, "Add a WAV asset before creating a hit audio rule.");
      return;
    }
  }
  s->studio_rules[s->studio_rule_count++] = rule;
  s->offset = s->studio_rule_count;
  char msg[160];
  SDL_snprintf(msg, sizeof(msg), "%s · on collide with %s: %s", source->name,
               target->name,
               effect == SR_ACT_ADD_SCORE ? "+10 score" : "play audio");
  studio_status(s, msg);
}

static void rule_hist_push(Studio *s) {
  if (s->rule_hist_count >= 16) {
    for (int k = 0; k < 15; ++k)
      s->rule_hist[k] = s->rule_hist[k + 1];
    s->rule_hist_count = 15;
  }
  RuleSnap *snap = &s->rule_hist[s->rule_hist_count++];
  snap->count = s->studio_rule_count;
  for (int k = 0; k < s->studio_rule_count; ++k)
    snap->items[k] = s->studio_rules[k];
}

static void rule_undo(Studio *s) {
  if (s->rule_hist_count <= 0) {
    studio_status(s, "No rule changes to undo.");
    return;
  }
  const RuleSnap *snap = &s->rule_hist[--s->rule_hist_count];
  s->studio_rule_count = snap->count;
  for (int k = 0; k < snap->count; ++k)
    s->studio_rules[k] = snap->items[k];
  studio_status(s, "Undid rule change.");
}

static void adjust_rule(Studio *s, int index, bool increase) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->trigger == SR_TRIG_INPUT && rule->effect == SR_ACT_MOVE) {
    const float next = rule->speed + (increase ? 1.0f : -1.0f);
    if (!isfinite(next) || next <= 0 || next == rule->speed) {
      studio_status(s, "Cannot adjust speed by 1 u/s in this direction.");
      return;
    }
    rule_hist_push(s);
    rule->speed = next;
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "Move speed: %.1f u/s", (double)next);
    studio_status(s, msg);
  } else if (rule->trigger == SR_TRIG_TIMER &&
             rule->effect == SR_ACT_SWITCH_SCENE) {
    const uint32_t ms = rule->interval_ms;
    if (increase ? ms > UINT32_MAX - 100 : ms <= 100) {
      studio_status(s, "Cannot adjust interval by 100 ms in this direction.");
      return;
    }
    rule_hist_push(s);
    rule->interval_ms = increase ? ms + 100 : ms - 100;
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "Scene switch interval: %u ms",
                 rule->interval_ms);
    studio_status(s, msg);
  }
}

static void cycle_rule_source(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->trigger == SR_TRIG_TIMER)
    return;
  const MtEditorScene *sc = &s->app.scene;
  size_t cur = sc->count;
  for (size_t k = 0; k < sc->count; ++k)
    if (sc->nodes[k].id == rule->source_id)
      cur = k;
  for (size_t step = 1; step <= sc->count; ++step) {
    const size_t cand =
        (cur == sc->count ? step - 1 : (cur + step) % sc->count);
    const MtEditorNode *n = &sc->nodes[cand];
    if (n->id != rule->source_id &&
        (rule->trigger != SR_TRIG_COLLIDE || n->id != rule->target_id)) {
      rule_hist_push(s);
      rule->source_id = n->id;
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Rule source: %s", n->name);
      studio_status(s, msg);
      return;
    }
  }
  studio_status(s, "No other source object available.");
}

static void cycle_rule_target(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->trigger != SR_TRIG_COLLIDE)
    return;
  const MtEditorScene *sc = &s->app.scene;
  size_t cur = sc->count;
  for (size_t k = 0; k < sc->count; ++k)
    if (sc->nodes[k].id == rule->target_id)
      cur = k;
  for (size_t step = 1; step <= sc->count; ++step) {
    const size_t cand =
        (cur == sc->count ? step - 1 : (cur + step) % sc->count);
    const MtEditorNode *n = &sc->nodes[cand];
    if (n->id != rule->source_id && n->id != rule->target_id) {
      rule_hist_push(s);
      rule->target_id = n->id;
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Rule target: %s", n->name);
      studio_status(s, msg);
      return;
    }
  }
  studio_status(s, "No other target object available.");
}

static void cycle_rule_audio(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->effect != SR_ACT_PLAY_AUDIO)
    return;
  int cur = -1;
  for (int k = 0; k < s->count; ++k)
    if (s->media[k].audio && !s->media[k].broken &&
        SDL_strcmp(s->media[k].path, rule->payload) == 0)
      cur = k;
  for (int step = 1; step <= s->count; ++step) {
    const int cand = cur < 0 ? step - 1 : (cur + step) % s->count;
    if (s->media[cand].audio && !s->media[cand].broken &&
        SDL_strcmp(s->media[cand].path, rule->payload) != 0) {
      rule_hist_push(s);
      SDL_strlcpy(rule->payload, s->media[cand].path, sizeof(rule->payload));
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Rule audio: %s", s->media[cand].name);
      studio_status(s, msg);
      return;
    }
  }
  studio_status(s, "No other WAV asset available.");
}

static void cycle_rule_scene(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  StudioRule *rule = &s->studio_rules[index];
  if (rule->effect != SR_ACT_SWITCH_SCENE)
    return;
  if (!s->has_project || s->project_scene_count < 1) {
    studio_status(s, "No other scene available.");
    return;
  }
  char opts[17][MT_SCENE_ASSET_PATH_MAX];
  int opt_count = 0;
  SDL_strlcpy(opts[opt_count++], "restart", sizeof(opts[0]));
  for (int k = 0; k < s->project_scene_count && opt_count < 17; ++k) {
    SDL_snprintf(opts[opt_count], sizeof(opts[0]), "scenes/%s",
                 s->scene_list[k]);
    ++opt_count;
  }
  if (opt_count < 2) {
    studio_status(s, "No other scene available.");
    return;
  }
  int cur = -1;
  for (int k = 0; k < opt_count; ++k)
    if (SDL_strcmp(opts[k], rule->payload) == 0)
      cur = k;
  const int next = (cur + 1) % opt_count;
  rule_hist_push(s);
  SDL_strlcpy(rule->payload, opts[next], sizeof(rule->payload));
  char msg[160];
  SDL_snprintf(msg, sizeof(msg), "Target scene: %s",
               SDL_strcmp(rule->payload, "restart") == 0 ? "Restart"
                                                         : rule->payload);
  studio_status(s, msg);
}

static void delete_rule(Studio *s, int index) {
  if (index < 0 || index >= s->studio_rule_count)
    return;
  rule_hist_push(s);
  for (int j = index; j + 1 < s->studio_rule_count; ++j)
    s->studio_rules[j] = s->studio_rules[j + 1];
  --s->studio_rule_count;
  studio_status(s, "Rule deleted.");
}

/**
 * @brief Bir nesnenin düğüm veya katman kilidiyle kilitli olup olmadığını
 * döndürür.
 * @param s Aktif stüdyo durumu.
 * @param id Denetlenecek nesne kimliği.
 * @return Nesne kilitliyse true, aksi halde false.
 */
static bool node_locked(const Studio *s, uint64_t id) {
  return studio_is_locked(s, id) || studio_node_layer_locked(s, id);
}

/**
 * @brief Verilen başlangıç konumunu ızgaraya hizalayıp (dx, dy) yönünde
 * grid_size adımı kaydırır ve hedef hücreyi hizalar.
 * @param origin Başlangıç dünya konumu.
 * @param dx X yönü adım çarpanı (-1, 0 veya +1).
 * @param dy Y yönü adım çarpanı (-1, 0 veya +1).
 * @param grid_size Pozitif ızgara adım boyutu.
 * @param out Hesaplanan hizalı hedef konum.
 * @return Hesaplama geçerliyse true, aksi halde false.
 */
static bool snap_step_pos(MtVec2 origin, float dx, float dy, float grid_size,
                          MtVec2 *out) {
  if (!out || !isfinite(origin.x) || !isfinite(origin.y) ||
      !isfinite(grid_size) || grid_size <= 0.0f)
    return false;
  MtVec2 base = origin;
  if (mt_editor_snap_grid(origin, grid_size, &base) != MT_SUCCESS)
    return false;
  MtVec2 target = {base.x + dx * grid_size, base.y + dy * grid_size};
  if (mt_editor_snap_grid(target, grid_size, &target) != MT_SUCCESS)
    return false;
  if (dx != 0.0f && fabsf(target.x - base.x) < grid_size * 0.5f)
    target.x = base.x + dx * grid_size;
  if (dy != 0.0f && fabsf(target.y - base.y) < grid_size * 0.5f)
    target.y = base.y + dy * grid_size;
  if (target.x == 0.0f)
    target.x = 0.0f;
  if (target.y == 0.0f)
    target.y = 0.0f;
  *out = target;
  return true;
}

static void duplicate_selected(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot duplicate objects while playing.");
    return;
  }
  if (s->app.selected >= s->app.scene.count) {
    studio_status(s, "Select an object to duplicate.");
    return;
  }
  const MtEditorNode *src = &s->app.scene.nodes[s->app.selected];
  uint64_t new_id = s->app.next_id ? s->app.next_id : 1;
  size_t i = 0;
  while (i < s->app.scene.count) {
    if (s->app.scene.nodes[i++].id == new_id) {
      new_id = new_id == UINT64_MAX ? 1 : new_id + 1;
      i = 0;
    }
  }
  MtEditorNode copy = *src;
  copy.id = new_id;
  if (s->app.grid_snap) {
    if (!snap_step_pos(src->transform.translation, 1.0f, -1.0f,
                       s->app.grid_size, &copy.transform.translation)) {
      studio_status(s, "Failed to snap duplicated object to grid.");
      return;
    }
  } else {
    copy.transform.translation.x += 0.35f;
    copy.transform.translation.y -= 0.25f;
  }
  char base[MT_SCENE_NODE_NAME_MAX];
  SDL_strlcpy(base, copy.name, sizeof(base));
  const size_t max_base = sizeof(copy.name) - 6;
  if (SDL_strlen(base) > max_base) {
    size_t cut = max_base;
    while (cut > 0 && ((unsigned char)base[cut] & 0xc0U) == 0x80U)
      --cut;
    base[cut] = '\0';
  }
  SDL_snprintf(copy.name, sizeof(copy.name), "%s Copy", base);
  const size_t prev_count = s->app.scene.count;
  if (mt_editor_scene_add(&s->app.scene, copy) != MT_SUCCESS) {
    studio_status(s, "Failed to duplicate object.");
    return;
  }
  if (mt_editor_history_push(s->app.history, &s->app.scene, 0U) != MT_SUCCESS) {
    s->app.scene.count = prev_count;
    studio_status(s, "Failed to record duplicate in history.");
    return;
  }
  s->app.next_id = new_id == UINT64_MAX ? 1 : new_id + 1;
  studio_sel_clear(s);
  s->app.selected = s->app.scene.count - 1U;
  s->row = SDL_max(0, (int)s->app.scene.count - 1);
  s->picking_parent = false;
  if (s->has_project)
    (void)studio_autosave_write(s);
  studio_status(s, "Object duplicated.");
}

static void reorder_selected_cmd(Studio *s, StudioZOrderOp op) {
  studio_gizmo_cancel(s, false);
  if (s->app.playing) {
    studio_status(s, "Cannot reorder objects while playing.");
    return;
  }
  if (s->app.scene.count < 2) {
    studio_status(s, "Object is already at draw order limit.");
    return;
  }
  if (s->multi_sel_count <= 1) {
    const MtEditorNode *n = selection(s);
    if (!n)
      return;
    if (node_locked(s, n->id)) {
      studio_status(s, "Cannot reorder locked object.");
      return;
    }
  } else if (studio_selected_movable_count(s) == 0) {
    studio_status(s, "Cannot reorder locked object.");
    return;
  }
  if (!studio_can_reorder_selected(s, op)) {
    studio_status(s, "Object is already at draw order limit.");
    return;
  }
  const bool multi = s->multi_sel_count > 1;
  if (!studio_reorder_selected(s, op)) {
    studio_status(s, "Failed to reorder object.");
    return;
  }
  if (s->has_project)
    (void)studio_autosave_write(s);
  switch (op) {
  case STUDIO_ZORDER_BACK:
    studio_status(s, multi ? "Sent selected objects to back."
                           : "Sent object to back.");
    break;
  case STUDIO_ZORDER_BACKWARD:
    studio_status(s, multi ? "Moved selected objects backward."
                           : "Moved object backward.");
    break;
  case STUDIO_ZORDER_FORWARD:
    studio_status(s, multi ? "Moved selected objects forward."
                           : "Moved object forward.");
    break;
  case STUDIO_ZORDER_FRONT:
    studio_status(s, multi ? "Brought selected objects to front."
                           : "Brought object to front.");
    break;
  }
}

static void prune_multi_sel(Studio *s);

static void toggle_selected_visible(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot change visibility while playing.");
    return;
  }
  if (s->multi_sel_count > 1) {
    bool any_visible = false;
    int affected = 0;
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      const MtEditorNode *n = &s->app.scene.nodes[i];
      if (studio_is_selected(s, n->id) && !node_locked(s, n->id)) {
        if (n->visible)
          any_visible = true;
        ++affected;
      }
    }
    if (affected == 0)
      return;
    const bool next_vis = !any_visible;
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      MtEditorNode *n = &s->app.scene.nodes[i];
      if (studio_is_selected(s, n->id) && !node_locked(s, n->id))
        n->visible = next_vis;
    }
    record(s);
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "%d objects %s.", affected,
                 next_vis ? "shown" : "hidden");
    studio_status(s, msg);
    return;
  }
  MtEditorNode *n = selection(s);
  if (!n)
    return;
  n->visible = !n->visible;
  record(s);
  studio_status(s, n->visible ? "Object shown." : "Object hidden.");
}

static void rotate_selected_step(Studio *s, float deg) {
  if (s->app.playing) {
    studio_status(s, "Cannot rotate objects while playing.");
    return;
  }
  MtEditorNode *n = selection(s);
  if (!n)
    return;
  if (node_locked(s, n->id)) {
    studio_status(s, "Cannot rotate locked object.");
    return;
  }
  n->transform.radians += deg * (3.14159265f / 180.0f);
  (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Object rotated (%.0f°).",
               (double)(n->transform.radians * (180.0f / 3.14159265f)));
  studio_status(s, msg);
}

static void reset_selected_transform(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot reset transform while playing.");
    return;
  }
  MtEditorNode *n = selection(s);
  if (!n)
    return;
  if (node_locked(s, n->id)) {
    studio_status(s, "Cannot reset locked object.");
    return;
  }
  if (fabsf(n->transform.radians) < 1e-5f &&
      fabsf(n->transform.scale.x - 1.0f) < 1e-5f &&
      fabsf(n->transform.scale.y - 1.0f) < 1e-5f) {
    studio_status(s, "Rotation and scale are already default.");
    return;
  }
  n->transform.radians = 0.0f;
  n->transform.scale = (MtVec2){1.0f, 1.0f};
  mark_prefab_override(s, n->id, PREFAB_OVR_SCALE);
  (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
  studio_status(s, "Rotation and scale reset.");
}

static void rebind_selected_asset(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot rebind sprite while playing.");
    return;
  }
  MtEditorNode *n = selection(s);
  if (!n)
    return;
  const Media *pick = NULL;
  for (int i = s->builtin_count; i < s->count; ++i) {
    if (!s->media[i].audio && !s->media[i].broken) {
      pick = &s->media[i];
      break;
    }
  }
  if (!pick) {
    for (int i = 0; i < s->builtin_count; ++i) {
      if (!s->media[i].audio && !s->media[i].broken) {
        pick = &s->media[i];
        break;
      }
    }
  }
  if (!pick) {
    studio_status(s, "No valid sprite available to rebind.");
    return;
  }
  SDL_strlcpy(n->asset, pick->path, sizeof(n->asset));
  mark_prefab_override(s, n->id, PREFAB_OVR_ASSET);
  (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
  char msg[192];
  SDL_snprintf(msg, sizeof(msg), "Sprite rebound: %s", pick->path);
  studio_status(s, msg);
}

static void prune_multi_sel(Studio *s) {
  int dst = 0;
  for (int i = 0; i < s->multi_sel_count; ++i) {
    const uint64_t id = s->multi_sel[i];
    if (id == 0U)
      continue;
    bool dup = false;
    for (int k = 0; k < dst; ++k) {
      if (s->multi_sel[k] == id) {
        dup = true;
        break;
      }
    }
    if (dup)
      continue;
    bool found = false;
    for (size_t j = 0; j < s->app.scene.count; ++j) {
      if (s->app.scene.nodes[j].id == id && s->app.scene.nodes[j].visible &&
          !node_locked(s, id)) {
        found = true;
        break;
      }
    }
    if (found)
      s->multi_sel[dst++] = id;
  }
  s->multi_sel_count = dst;
}

/**
 * @brief Sahne değişikliği (ör. Undo/Redo) sonrasında birincil ve çoklu seçimi
 * güncel nesne kimlikleriyle eşleştirir; silinmiş kimlikleri temizler.
 * @param s Aktif stüdyo durumu.
 * @param preferred_id Önceki birincil seçili nesne kimliği (yoksa 0).
 */
static void reconcile_selection(Studio *s, uint64_t preferred_id) {
  prune_multi_sel(s);
  size_t next_selected = SIZE_MAX;
  if (preferred_id != 0U) {
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      if (s->app.scene.nodes[i].id == preferred_id) {
        next_selected = i;
        break;
      }
    }
  }
  if (next_selected == SIZE_MAX && s->multi_sel_count > 0) {
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      if (s->app.scene.nodes[i].id == s->multi_sel[0]) {
        next_selected = i;
        break;
      }
    }
  }
  s->app.selected = next_selected;
  if (s->app.scene.count == 0)
    s->row = 0;
  if (s->anim_preview_node_id != 0U &&
      !find_node_by_id(&s->app.scene, s->anim_preview_node_id)) {
    s->anim_playing = false;
    s->anim_preview_node_id = 0U;
  }
}

static bool node_is_descendant_of(const MtEditorScene *sc, uint64_t node_id,
                                  uint64_t ancestor_id) {
  if (!sc || node_id == 0U || ancestor_id == 0U || node_id == ancestor_id)
    return false;
  uint64_t cur_id = node_id;
  for (size_t hops = 0; hops < sc->count; ++hops) {
    const MtEditorNode *cur = NULL;
    for (size_t i = 0; i < sc->count; ++i) {
      if (sc->nodes[i].id == cur_id) {
        cur = &sc->nodes[i];
        break;
      }
    }
    if (!cur || cur->parent_id == 0U)
      return false;
    if (cur->parent_id == ancestor_id)
      return true;
    cur_id = cur->parent_id;
  }
  return false;
}

static bool node_has_selected_ancestor(const Studio *s, uint64_t node_id) {
  const MtEditorScene *sc = &s->app.scene;
  for (size_t i = 0; i < sc->count; ++i) {
    const MtEditorNode *anc = &sc->nodes[i];
    if (!anc->visible || node_locked(s, anc->id))
      continue;
    if (studio_is_selected(s, anc->id) &&
        node_is_descendant_of(sc, node_id, anc->id))
      return true;
  }
  return false;
}

static void toggle_select_index(Studio *s, size_t idx) {
  if (idx >= s->app.scene.count)
    return;
  const MtEditorNode *target = &s->app.scene.nodes[idx];
  const bool was_in_multi = studio_is_selected(s, target->id);
  if (!was_in_multi) {
    if (!target->visible) {
      studio_status(s, "Cannot add hidden object to selection.");
      return;
    }
    if (node_locked(s, target->id)) {
      studio_status(s, "Cannot add locked object to selection.");
      return;
    }
  }
  if (s->multi_sel_count == 0 && s->app.selected < s->app.scene.count) {
    if (s->app.selected == idx) {
      s->app.selected = SIZE_MAX;
      studio_sel_clear(s);
      studio_status(s, "Selection cleared.");
      return;
    }
    studio_sel_toggle(s, s->app.scene.nodes[s->app.selected].id);
  }
  studio_sel_toggle(s, target->id);
  if (studio_is_selected(s, target->id)) {
    s->app.selected = idx;
  } else if (s->multi_sel_count > 0) {
    s->app.selected = SIZE_MAX;
    for (size_t j = 0; j < s->app.scene.count; ++j) {
      if (s->app.scene.nodes[j].id == s->multi_sel[0]) {
        s->app.selected = j;
        break;
      }
    }
  } else {
    s->app.selected = SIZE_MAX;
    studio_status(s, "Selection cleared.");
    return;
  }
  if (s->multi_sel_count > 1) {
    char msg[64];
    SDL_snprintf(msg, sizeof(msg), "%d objects selected.", s->multi_sel_count);
    studio_status(s, msg);
  }
}

static void select_all_visible(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot select all objects while playing.");
    return;
  }
  studio_sel_clear(s);
  size_t first = SIZE_MAX;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->visible || node_locked(s, n->id))
      continue;
    if (s->multi_sel_count < STUDIO_SEL_MAX) {
      s->multi_sel[s->multi_sel_count++] = n->id;
      if (first == SIZE_MAX)
        first = i;
    }
  }
  if (first != SIZE_MAX &&
      (s->app.selected >= s->app.scene.count ||
       !studio_is_selected(s, s->app.scene.nodes[s->app.selected].id))) {
    s->app.selected = first;
  }
  char msg[64];
  SDL_snprintf(msg, sizeof(msg), "%d objects selected.", s->multi_sel_count);
  studio_status(s, msg);
}

static void nudge_selected(Studio *s, float dx, float dy) {
  if (s->app.playing) {
    studio_status(s, "Cannot move objects while playing.");
    return;
  }
  if (s->multi_sel_count > 1) {
    const MtEditorNode *anchor = selection(s);
    if (!anchor || !anchor->visible || node_locked(s, anchor->id) ||
        !studio_is_selected(s, anchor->id)) {
      anchor = NULL;
      for (size_t i = 0; i < s->app.scene.count; ++i) {
        const MtEditorNode *m = &s->app.scene.nodes[i];
        if (m->visible && !node_locked(s, m->id) &&
            studio_is_selected(s, m->id)) {
          anchor = m;
          break;
        }
      }
    }
    if (!anchor)
      return;
    MtVec2 delta = {dx * 0.25f, dy * 0.25f};
    if (s->app.grid_snap) {
      MtVec2 target = {0};
      if (!snap_step_pos(anchor->transform.translation, dx, dy,
                         s->app.grid_size, &target))
        return;
      delta = mt_vec2_sub(target, anchor->transform.translation);
    }
    if (studio_move_selected(s, delta)) {
      if (s->has_project)
        (void)studio_autosave_write(s);
      studio_status(s, "Selected objects moved.");
    } else {
      studio_status(s, "Failed to move selected objects.");
    }
    return;
  }
  MtEditorNode *n = selection(s);
  if (!n || !n->visible)
    return;
  if (node_locked(s, n->id)) {
    studio_status(s, "Cannot move locked object.");
    return;
  }
  const MtVec2 prev = n->transform.translation;
  MtVec2 next_pos = {prev.x + dx * 0.25f, prev.y + dy * 0.25f};
  if (s->app.grid_snap) {
    if (!snap_step_pos(prev, dx, dy, s->app.grid_size, &next_pos))
      return;
  }
  const MtVec2 shift = mt_vec2_sub(next_pos, prev);
  if (fabsf(shift.x) <= 1e-5f && fabsf(shift.y) <= 1e-5f)
    return;
  MtEditorScene next_sc = {0};
  mt_editor_scene_init(&next_sc);
  const uint64_t root_id = n->id;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    MtEditorNode node = s->app.scene.nodes[i];
    if (node.id == root_id) {
      node.transform.translation = next_pos;
    } else if (node.visible && !node_locked(s, node.id) &&
               node_is_descendant_of(&s->app.scene, node.id, root_id)) {
      node.transform.translation.x += shift.x;
      node.transform.translation.y += shift.y;
      if (fabsf(node.transform.translation.x) < 1e-7f)
        node.transform.translation.x = 0.0f;
      if (fabsf(node.transform.translation.y) < 1e-7f)
        node.transform.translation.y = 0.0f;
    }
    if (mt_editor_scene_add(&next_sc, node) != MT_SUCCESS) {
      mt_editor_scene_free(&next_sc);
      studio_status(s, "Failed to record move in history.");
      return;
    }
  }
  if (mt_editor_history_push(s->app.history, &next_sc, 0U) != MT_SUCCESS) {
    mt_editor_scene_free(&next_sc);
    studio_status(s, "Failed to record move in history.");
    return;
  }
  for (size_t i = 0; i < next_sc.count && i < s->app.scene.count; ++i) {
    const MtVec2 a = s->app.scene.nodes[i].transform.translation;
    const MtVec2 b = next_sc.nodes[i].transform.translation;
    if (fabsf(a.x - b.x) > 1e-5f || fabsf(a.y - b.y) > 1e-5f)
      mark_prefab_override(s, next_sc.nodes[i].id, PREFAB_OVR_POS);
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next_sc;
  if (s->has_project)
    (void)studio_autosave_write(s);
  studio_status(s, "Object moved.");
}

/**
 * @brief Verilen nesne kimliğinin etkin tekli veya çoklu silme hedefinde
 * olup olmadığını döndürür.
 * @param s Aktif stüdyo durumu.
 * @param id Denetlenecek nesne kimliği.
 * @return Nesne silme hedefindeyse true, aksi halde false.
 */
static bool node_targeted_for_delete(const Studio *s, uint64_t id) {
  if (id == 0U)
    return false;
  if (s->multi_sel_count > 1)
    return studio_is_selected(s, id);
  const MtEditorNode *sel = s->app.selected < s->app.scene.count
                                ? &s->app.scene.nodes[s->app.selected]
                                : NULL;
  if (sel)
    return sel->id == id;
  return s->multi_sel_count == 1 && studio_is_selected(s, id);
}

static void delete_selected_nodes(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot delete objects while playing.");
    return;
  }
  MtEditorScene *sc = &s->app.scene;
  int removed = 0;
  int locked_skipped = 0;
  for (size_t i = 0; i < sc->count; ++i) {
    const uint64_t id = sc->nodes[i].id;
    if (!node_targeted_for_delete(s, id))
      continue;
    if (node_locked(s, id))
      ++locked_skipped;
    else
      ++removed;
  }
  if (removed == 0) {
    if (locked_skipped > 0)
      studio_status(s, "Cannot delete locked object.");
    return;
  }
  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  for (size_t i = 0; i < sc->count; ++i) {
    MtEditorNode node = sc->nodes[i];
    if (node_targeted_for_delete(s, node.id) && !node_locked(s, node.id))
      continue;
    if (node.parent_id != 0U && node_targeted_for_delete(s, node.parent_id) &&
        !node_locked(s, node.parent_id))
      node.parent_id = 0U;
    if (mt_editor_scene_add(&next, node) != MT_SUCCESS) {
      mt_editor_scene_free(&next);
      studio_status(s, "Failed to delete object.");
      return;
    }
  }
  if (mt_editor_history_push(s->app.history, &next, 0U) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    studio_status(s, "Failed to record deletion in history.");
    return;
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next;
  s->picking_parent = false;
  studio_sel_clear(s);
  s->app.selected = SIZE_MAX;
  if (s->app.scene.count == 0)
    s->row = 0;
  if (s->anim_preview_node_id != 0U &&
      !find_node_by_id(&s->app.scene, s->anim_preview_node_id)) {
    s->anim_playing = false;
    s->anim_preview_node_id = 0U;
  }
  if (s->has_project)
    (void)studio_autosave_write(s);
  if (removed == 1) {
    studio_status(s, "Selected object deleted.");
  } else {
    char msg[64];
    SDL_snprintf(msg, sizeof(msg), "%d objects deleted.", removed);
    studio_status(s, msg);
  }
}

static void toggle_node_lock(Studio *s, size_t idx) {
  if (s->app.playing) {
    studio_status(s, "Cannot change lock while playing.");
    return;
  }
  if (idx >= s->app.scene.count)
    return;
  const uint64_t id = s->app.scene.nodes[idx].id;
  const bool next = !studio_is_locked(s, id);
  studio_set_locked(s, id, next);
  if (next) {
    prune_multi_sel(s);
    if (s->multi_sel_count > 0 && s->app.selected == idx) {
      for (size_t j = 0; j < s->app.scene.count; ++j) {
        if (s->app.scene.nodes[j].id == s->multi_sel[0]) {
          s->app.selected = j;
          break;
        }
      }
    }
  }
  studio_status(s, next ? "Object locked." : "Object unlocked.");
}

static void lock_selected_nodes(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot change lock while playing.");
    return;
  }
  if (s->multi_sel_count > 1) {
    int count = 0;
    for (int i = 0; i < s->multi_sel_count; ++i) {
      studio_set_locked(s, s->multi_sel[i], true);
      ++count;
    }
    prune_multi_sel(s);
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "%d objects locked.", count);
    studio_status(s, msg);
    return;
  }
  toggle_node_lock(s, s->app.selected);
}

static void save_selected_prefab(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot save prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0]) {
    studio_status(s, "Open a project before saving prefabs.");
    return;
  }
  const MtEditorNode *n = selection(s);
  if (!n) {
    studio_status(s, "Select an object to save as prefab.");
    return;
  }
  char pdir[1100];
  if (SDL_snprintf(pdir, sizeof(pdir), "%s/prefabs", s->project_dir) >=
      (int)sizeof(pdir))
    return;
  (void)SDL_CreateDirectory(pdir);
  char slug[48];
  size_t k = 0;
  for (size_t i = 0; n->name[i] && k + 1 < sizeof(slug); ++i) {
    const unsigned char c = (unsigned char)n->name[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' ||
        c == '-')
      slug[k++] = (char)c;
    else if (c >= 'A' && c <= 'Z')
      slug[k++] = (char)(c + 32);
    else if (c == ' ')
      slug[k++] = '_';
  }
  if (k == 0) {
    SDL_strlcpy(slug, "prefab", sizeof(slug));
  } else {
    slug[k] = '\0';
  }
  char rel[MT_SCENE_ASSET_PATH_MAX];
  char full[1200];
  if (SDL_snprintf(rel, sizeof(rel), "prefabs/%s.mtprefab", slug) >=
          (int)sizeof(rel) ||
      SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir, rel) >=
          (int)sizeof(full))
    return;
  StudioPrefab pf = {.scale = n->transform.scale};
  SDL_strlcpy(pf.name, n->name, sizeof(pf.name));
  SDL_strlcpy(pf.asset, n->asset, sizeof(pf.asset));
  if (!studio_prefab_save(&pf, full)) {
    studio_status(s, "Failed to save prefab.");
    return;
  }
  SDL_strlcpy(s->last_prefab_path, rel, sizeof(s->last_prefab_path));
  char msg[192];
  SDL_snprintf(msg, sizeof(msg), "Prefab saved: %s", rel);
  studio_status(s, msg);
}

static void place_last_prefab(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot place prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0] || !s->last_prefab_path[0]) {
    studio_status(s, "Save an object as a Prefab first.");
    return;
  }
  char full[1200];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                   s->last_prefab_path) >= (int)sizeof(full))
    return;
  StudioPrefab pf = {0};
  if (!studio_prefab_load(&pf, full)) {
    studio_status(s, "Failed to read prefab file.");
    return;
  }
  MtEditorNode node = {
      .id = s->app.next_id,
      .parent_id = 0,
      .visible = true,
      .transform = {.translation = {0.5f, 0.0f}, .scale = pf.scale}};
  SDL_strlcpy(node.name, pf.name, sizeof(node.name));
  SDL_strlcpy(node.asset, pf.asset, sizeof(node.asset));
  if (mt_editor_scene_add(&s->app.scene, node) != MT_SUCCESS) {
    studio_status(s, "Failed to place prefab object.");
    return;
  }
  ++s->app.next_id;
  s->app.selected = s->app.scene.count - 1;
  studio_sel_clear(s);
  if (s->prefab_ref_count < STUDIO_PREFAB_REFS_MAX) {
    StudioPrefabRef *ref = &s->prefab_refs[s->prefab_ref_count++];
    ref->node_id = node.id;
    ref->override_mask = 0;
    SDL_strlcpy(ref->prefab_path, s->last_prefab_path,
                sizeof(ref->prefab_path));
  }
  (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
  char msg[160];
  SDL_snprintf(msg, sizeof(msg), "Prefab placed: %s", pf.name);
  studio_status(s, msg);
}

static void sync_prefabs_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot sync prefabs while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0]) {
    studio_status(s, "Open a project before syncing prefabs.");
    return;
  }
  if (s->prefab_ref_count <= 0) {
    studio_status(s, "No linked prefab instances in scene.");
    return;
  }
  const uint64_t before = studio_edit_hash(s);
  const int errs = studio_prefab_sync(s);
  if (studio_edit_hash(s) != before)
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
  if (errs > 0) {
    s->filter = 3;
    s->show_log = true;
    s->hide_bottom = false;
    s->offset = 0;
    studio_apply_layout(s);
    char msg[128];
    SDL_snprintf(msg, sizeof(msg),
                 "Prefab sync found %d error(s). Check Diagnostics.", errs);
    studio_status(s, msg);
  } else {
    studio_status(s, "Prefab changes synced to scene.");
  }
}

static void reset_prefab_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot reset prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0])
    return;
  MtEditorNode *n = selection(s);
  if (!n)
    return;
  StudioPrefabRef *ref = NULL;
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == n->id) {
      ref = &s->prefab_refs[i];
      break;
    }
  }
  if (!ref) {
    studio_status(s, "Selected object is not linked to a Prefab.");
    return;
  }
  char full[1200];
  StudioPrefab pf = {0};
  if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                   ref->prefab_path) >= (int)sizeof(full) ||
      !studio_prefab_load(&pf, full)) {
    char msg[128];
    SDL_snprintf(msg, sizeof(msg), "Broken prefab: %s", ref->prefab_path);
    push_diag(s, n->id, msg);
    s->filter = 3;
    s->show_log = true;
    s->hide_bottom = false;
    s->offset = 0;
    studio_apply_layout(s);
    studio_status(s, "Failed to read source prefab; object kept.");
    return;
  }
  SDL_strlcpy(n->name, pf.name, sizeof(n->name));
  SDL_strlcpy(n->asset, pf.asset, sizeof(n->asset));
  n->transform.scale = pf.scale;
  ref->override_mask = 0;
  record(s);
  studio_status(s, "Object reset to source Prefab values.");
}

static void detach_prefab_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot detach prefab while playing.");
    return;
  }
  MtEditorNode *n = selection(s);
  if (!n)
    return;
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == n->id) {
      for (int j = i + 1; j < s->prefab_ref_count; ++j)
        s->prefab_refs[j - 1] = s->prefab_refs[j];
      --s->prefab_ref_count;
      studio_status(s, "Object detached from Prefab.");
      return;
    }
  }
  studio_status(s, "Selected object is not linked to a Prefab.");
}

static void step_grid_size(Studio *s, int dir) {
  static const float kGridSizes[4] = {0.25f, 0.5f, 1.0f, 2.0f};
  int best = 1;
  float best_diff = fabsf(s->app.grid_size - kGridSizes[1]);
  for (int i = 0; i < 4; ++i) {
    const float d = fabsf(s->app.grid_size - kGridSizes[i]);
    if (d < best_diff) {
      best_diff = d;
      best = i;
    }
  }
  const int next = best + dir < 0 ? 0 : (best + dir > 3 ? 3 : best + dir);
  s->app.grid_size = kGridSizes[next];
  char msg[96];
  SDL_snprintf(msg, sizeof(msg), "Grid step: %.2f units.",
               (double)s->app.grid_size);
  studio_status(s, msg);
}

static void align_selected_cmd(Studio *s, int mode) {
  studio_gizmo_cancel(s, false);
  if (s->app.playing) {
    studio_status(s, "Cannot align objects while playing.");
    return;
  }
  if (studio_selected_movable_count(s) < 2) {
    studio_status(s, "Select at least 2 unlocked objects to align.");
    return;
  }
  if (studio_align_selected(s, mode)) {
    static const char *const kAlignMsgs[6] = {
        "Aligned selected objects left.",
        "Aligned selected objects top.",
        "Aligned selected objects right.",
        "Aligned selected objects bottom.",
        "Aligned selected objects horizontally.",
        "Aligned selected objects vertically."};
    if (s->has_project)
      (void)studio_autosave_write(s);
    if (mode >= 0 && mode < 6)
      studio_status(s, kAlignMsgs[mode]);
  } else {
    studio_status(s, "Objects are already aligned.");
  }
}

static void move_rule_up(Studio *s, int index) {
  if (index <= 0 || index >= s->studio_rule_count)
    return;
  rule_hist_push(s);
  const StudioRule tmp = s->studio_rules[index - 1];
  s->studio_rules[index - 1] = s->studio_rules[index];
  s->studio_rules[index] = tmp;
  studio_status(s, "Moved rule up.");
}

static void move_rule_down(Studio *s, int index) {
  if (index < 0 || index + 1 >= s->studio_rule_count)
    return;
  rule_hist_push(s);
  const StudioRule tmp = s->studio_rules[index + 1];
  s->studio_rules[index + 1] = s->studio_rules[index];
  s->studio_rules[index] = tmp;
  studio_status(s, "Moved rule down.");
}

static void init_cursors(Studio *s) {
  if (!s)
    return;
  s->cursor_default = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
  s->cursor_ew = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
  s->cursor_ns = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
  s->active_cursor = 0;
}

static void free_cursors(Studio *s) {
  if (!s)
    return;
  if (s->cursor_default) {
    (void)SDL_SetCursor(s->cursor_default);
    SDL_DestroyCursor(s->cursor_default);
    s->cursor_default = NULL;
  }
  if (s->cursor_ew) {
    SDL_DestroyCursor(s->cursor_ew);
    s->cursor_ew = NULL;
  }
  if (s->cursor_ns) {
    SDL_DestroyCursor(s->cursor_ns);
    s->cursor_ns = NULL;
  }
  s->active_cursor = 0;
}

static void update_cursor(Studio *s) {
  if (!s || !s->window)
    return;
  int split = s->drag_split;
  if (!split && s->shell_menu == 0 && s->pending == PENDING_NONE &&
      !s->gizmo.active && !s->pan && s->drag_asset < 0 && s->field < 0 &&
      !s->box_selecting && !s->app.dragging) {
    split = studio_splitter_hit(s, s->mouse);
  }
  const int want = (split == 1 || split == 2) ? 1 : (split == 3 ? 2 : 0);
  if (want == s->active_cursor)
    return;
  SDL_Cursor *cur = want == 1   ? s->cursor_ew
                    : want == 2 ? s->cursor_ns
                                : s->cursor_default;
  if (cur) {
    (void)SDL_SetCursor(cur);
    s->active_cursor = want;
  }
}

static bool save_layout_cfg(Studio *s) {
  if (!s || !s->layout_cfg_path[0])
    return true;
  if (studio_layout_save(s, s->layout_cfg_path))
    return true;
  studio_status(s, "Failed to save layout. Previous layout file kept.");
  return false;
}

static void toggle_shell_panel(Studio *s, int which) {
  switch (which) {
  case 1:
    s->show_perf_hud = !s->show_perf_hud;
    studio_status(s, s->show_perf_hud ? "Performance HUD shown."
                                      : "Performance HUD hidden.");
    break;
  case 8:
    studio_layout_reset(s);
    s->show_log = false;
    if (save_layout_cfg(s))
      studio_status(s, "Layout reset to default.");
    update_cursor(s);
    break;
  case 9:
    s->hide_left = !s->hide_left;
    studio_apply_layout(s);
    if (save_layout_cfg(s))
      studio_status(s, s->hide_left ? "Outliner hidden." : "Outliner shown.");
    update_cursor(s);
    break;
  case 10:
    s->hide_right = !s->hide_right;
    studio_apply_layout(s);
    if (save_layout_cfg(s))
      studio_status(s,
                    s->hide_right ? "Inspector hidden." : "Inspector shown.");
    update_cursor(s);
    break;
  case 11:
    if (s->show_log && !s->hide_bottom) {
      s->show_log = false;
      if (s->filter == 3)
        s->filter = 0;
      if (save_layout_cfg(s))
        studio_status(s, "Switched bottom panel to Content Drawer.");
      break;
    }
    s->hide_bottom = !s->hide_bottom;
    if (!s->hide_bottom) {
      s->show_log = false;
      if (s->filter == 3)
        s->filter = 0;
    }
    studio_apply_layout(s);
    if (save_layout_cfg(s))
      studio_status(s, s->hide_bottom ? "Content Drawer hidden."
                                      : "Content Drawer shown.");
    update_cursor(s);
    break;
  case 12:
    s->swap_sides = !s->swap_sides;
    studio_apply_layout(s);
    if (save_layout_cfg(s))
      studio_status(s, s->swap_sides ? "Swapped Outliner and Inspector sides."
                                     : "Restored default panel sides.");
    update_cursor(s);
    break;
  default:
    break;
  }
}

static void toggle_shell_log(Studio *s) {
  if (s->hide_bottom) {
    s->hide_bottom = false;
    s->show_log = true;
    studio_apply_layout(s);
  } else {
    s->show_log = !s->show_log;
    if (!s->show_log && s->filter == 3)
      s->filter = 0;
  }
  if (save_layout_cfg(s))
    studio_status(s, s->show_log ? "Console opened." : "Console closed.");
  update_cursor(s);
}

static void set_studio_tool(Studio *s, MtEditorTool tool) {
  studio_gizmo_cancel(s, false);
  mt_editor_app_set_tool(&s->app, tool);
  static const char *const kToolMsgs[3] = {
      "Tool: Select / Move.", "Tool: Tile Brush.", "Tool: Collision Brush."};
  if ((int)tool >= 0 && (int)tool < 3)
    studio_status(s, kToolMsgs[(int)tool]);
}

static void set_gizmo_mode(Studio *s, StudioGizmoMode mode) {
  if (s->app.playing) {
    studio_status(s, "Cannot change gizmo mode while playing.");
    return;
  }
  studio_gizmo_cancel(s, false);
  s->gizmo_mode = mode;
  if (s->app.tool != MT_ETOOL_SELECT)
    mt_editor_app_set_tool(&s->app, MT_ETOOL_SELECT);
  static const char *const kModeMsgs[3] = {
      "Gizmo: Move (W).", "Gizmo: Rotate (E).", "Gizmo: Scale (R)."};
  if ((int)mode >= 0 && (int)mode < 3)
    studio_status(s, kModeMsgs[(int)mode]);
}

static void activate(Studio *s, Hit h) {
  MtEditorApp *a = &s->app;
  const int i = h.index;
  if (a->playing && h.action != COMMAND && h.action != GRID &&
      h.action != CENTER && h.action != BACKDROP && h.action != PREVIEW_PAUSE &&
      h.action != PREVIEW_STEP && h.action != FILTER &&
      h.action != BROWSER_PREV && h.action != BROWSER_NEXT &&
      h.action != DIAG_JUMP && h.action != PROMPT_SAVE &&
      h.action != PROMPT_DISCARD && h.action != PROMPT_CANCEL &&
      h.action != SHELL_MENU && h.action != SHELL_PANEL &&
      h.action != SHELL_LOG && h.action != SHELL_SPEED &&
      h.action != SHELL_GIZMO && h.action != SHELL_HELP &&
      h.action != TREE_TOGGLE && h.action != INSPECTOR_CARD &&
      h.action != INSPECTOR_SCROLL && h.action != INSPECTOR_ANIM_EDIT &&
      h.action != BOTTOM_TAB && h.action != CONSOLE_VIEW &&
      h.action != FOLDER_SELECT && h.action != FOLDER_TOGGLE &&
      h.action != FOLDER_SCROLL && h.action != ANIM_SCROLL &&
      h.action != CAMERA_BOUNDS)
    return;
  switch (h.action) {
  case COMMAND:
    command(s, (MtEditorCmd)i);
    break;
  case TOOL:
    set_studio_tool(s, (MtEditorTool)i);
    break;
  case CENTER:
    frame_scene(s);
    break;
  case GRID:
    s->grid = !s->grid;
    studio_status(s, s->grid ? "Grid shown." : "Grid hidden.");
    break;
  case BACKDROP:
    s->sky = !s->sky;
    studio_status(s, s->sky ? "Backdrop shown." : "Backdrop hidden.");
    break;
  case FILTER:
    s->filter = i;
    s->offset = 0;
    s->anim_scroll = 0;
    if (i == 3) {
      s->show_log = true;
      if (s->hide_bottom) {
        s->hide_bottom = false;
        studio_apply_layout(s);
      }
    } else if (s->hide_bottom || s->show_log) {
      s->hide_bottom = false;
      s->show_log = false;
      studio_apply_layout(s);
    }
    break;
  case BROWSER_PREV: {
    const int step =
        (!s->show_log && s->filter < 3) ? SDL_max(1, s->drawer_grid_cols) : 1;
    s->offset = SDL_max(0, s->offset - step);
    break;
  }
  case BROWSER_NEXT: {
    const int step =
        (!s->show_log && s->filter < 3) ? SDL_max(1, s->drawer_grid_cols) : 1;
    s->offset += step;
    break;
  }
  case SELECT:
    if ((size_t)i < a->scene.count) {
      if (s->picking_parent && selection(s)) {
        MtEditorNode *n = selection(s);
        const MtReparentSpec spec = {.node_id = n->id,
                                     .new_parent_id = a->scene.nodes[i].id};
        s->picking_parent = false;
        if (mt_editor_scene_reparent(&a->scene, spec) == MT_SUCCESS) {
          record(s);
          studio_status(s, "Parent updated.");
        } else {
          studio_status(s, "Parent rejected: cycle or invalid selection.");
        }
      } else if (SDL_GetModState() & SDL_KMOD_SHIFT) {
        toggle_select_index(s, (size_t)i);
      } else {
        studio_sel_clear(s);
        a->selected = (size_t)i;
      }
    }
    break;
  case VISIBLE:
    if ((size_t)i < a->scene.count) {
      a->scene.nodes[i].visible = !a->scene.nodes[i].visible;
      record(s);
    }
    break;
  case LOCK_NODE:
    toggle_node_lock(s, (size_t)i);
    break;
  case PREFAB_SAVE:
    save_selected_prefab(s);
    break;
  case PREFAB_PLACE:
    place_last_prefab(s);
    break;
  case PREFAB_SYNC:
    sync_prefabs_cmd(s);
    break;
  case PREFAB_RESET:
    reset_prefab_cmd(s);
    break;
  case PREFAB_DETACH:
    detach_prefab_cmd(s);
    break;
  case RENAME:
    if (selection(s)) {
      s->picking_parent = false;
      SDL_strlcpy(s->input, selection(s)->name, sizeof(s->input));
      s->edit_field = -1;
      s->editing = SDL_StartTextInput(s->window);
      studio_status(s, "Edit name. Press Enter to confirm or Esc to cancel.");
    }
    break;
  case PARENT_PICK:
    if (selection(s)) {
      s->picking_parent = !s->picking_parent;
      studio_status(s, s->picking_parent
                           ? "Pick parent object in Outliner. Esc to cancel."
                           : "Parent selection cancelled.");
    }
    break;
  case PARENT_CLEAR:
    if (selection(s) && selection(s)->parent_id != 0) {
      s->picking_parent = false;
      const MtReparentSpec spec = {.node_id = selection(s)->id,
                                   .new_parent_id = 0};
      if (mt_editor_scene_reparent(&a->scene, spec) == MT_SUCCESS) {
        record(s);
        studio_status(s, "Parent set to Root.");
      }
    }
    break;
  case PROPERTY:
    if (selection(s)) {
      s->picking_parent = false;
      s->field = i;
      s->dragged_field = false;
      s->start_x = s->mouse.x;
      s->start_value = *property(selection(s), i);
      studio_status(s, "Release to type or drag horizontally to scrub.");
    }
    break;
  case PROJECT_NEW:
    request_guard(s, PENDING_NEW_PROJECT, NULL, NULL);
    break;
  case PROJECT_OPEN:
    request_guard(s, PENDING_OPEN_PROJECT, NULL, NULL);
    break;
  case PROMPT_SAVE:
    if (s->pending != PENDING_NONE) {
      if (save_current(s)) {
        execute_pending(s);
      } else {
        s->pending = PENDING_NONE;
        s->pending_path[0] = '\0';
        s->pending_name[0] = '\0';
      }
    }
    break;
  case PROMPT_DISCARD:
    if (s->pending != PENDING_NONE)
      execute_pending(s);
    break;
  case PROMPT_CANCEL:
    s->pending = PENDING_NONE;
    s->pending_path[0] = '\0';
    s->pending_name[0] = '\0';
    studio_status(s, "Action cancelled. Editing remains open.");
    break;
  case RECOVERY_APPLY:
    if (!a->playing && s->has_recovery) {
      if (studio_autosave_apply(s)) {
        studio_sel_clear(s);
        s->editing = false;
        s->picking_parent = false;
        if (mt_editor_history_push(a->history, &a->scene, 0) != MT_SUCCESS)
          studio_status(
              s, "Autosave recovered but could not be added to history.");
        else
          studio_status(s, "Autosave recovered. Save scene to persist.");
      } else {
        s->has_recovery = false;
        studio_status(s, "Autosave is corrupt or unreadable; scene kept.");
      }
    }
    break;
  case RECOVERY_DISCARD:
    if (!a->playing && s->has_recovery) {
      studio_autosave_discard(s);
      studio_status(s, "Autosave discarded.");
    }
    break;
  case PREVIEW_PAUSE:
    if (a->playing) {
      if (a->preview.mode == MT_PREVIEW_PAUSED) {
        mt_editor_preview_resume(&a->preview);
        studio_status(s, "Preview resumed.");
      } else {
        mt_editor_preview_pause(&a->preview);
        studio_status(s, "Preview paused.");
      }
    }
    break;
  case PREVIEW_STEP:
    if (a->playing) {
      if (a->preview.mode == MT_PREVIEW_PLAYING)
        mt_editor_preview_pause(&a->preview);
      preview_input(s, STUDIO_TICK_NS, false);
      studio_status(s, "Advanced preview by one fixed step.");
    }
    break;
  case DIAG_JUMP:
    if (i >= 0 && i < s->diag_count) {
      const uint64_t target_id = s->diags[i].node_id;
      if (a->playing)
        command(s, MT_ECMD_TOGGLE_PLAY);
      for (size_t k = 0; k < a->scene.count; ++k) {
        if (a->scene.nodes[k].id == target_id) {
          studio_sel_clear(s);
          a->selected = k;
          s->row = (int)k;
          a->camera.position = a->scene.nodes[k].transform.translation;
          char note[128];
          SDL_snprintf(note, sizeof(note),
                       "Jumped to object from Diagnostics: %s",
                       a->scene.nodes[k].name);
          studio_status(s, note);
          break;
        }
      }
    }
    break;
  case ANIM_ADD: {
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (clip->count > 0 &&
          clip->sources[clip->count - 1].kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        const int ai = studio_active_atlas_index(s);
        const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
        if (ai >= 0 && fi >= 0 &&
            studio_anim_clip_add_atlas(clip, s->atlases[ai].path,
                                       s->atlases[ai].frames[fi].id,
                                       UINT64_C(100000000))) {
          s->anim_selected = (int)clip->count - 1;
          s->anim_playing = false;
          studio_status(s, "Atlas animation frame added to object clip.");
          break;
        }
      }
      const int pi = studio_active_png_index(s);
      const char *png = pi >= 0 ? s->media[pi].path : sel->asset;
      if (studio_anim_clip_add_png(clip, png, UINT64_C(100000000))) {
        s->anim_selected = (int)clip->count - 1;
        s->anim_playing = false;
        studio_status(s, "Animation frame added to object clip.");
      } else {
        studio_status(s, "Failed to add animation frame.");
      }
      break;
    }
    const MtAnimFrame f = {.frame_index = (uint32_t)s->timeline.count,
                           .duration_ns = UINT64_C(100000000)};
    if (mt_editor_timeline_add(&s->timeline, f) == MT_SUCCESS) {
      s->anim_selected = (int)s->timeline.count - 1;
      studio_status(s, "Animation frame added.");
    }
    break;
  }
  case ANIM_ADD_PNG: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = selection(s);
    if (!sel) {
      studio_status(s, "Select an object before adding a PNG frame.");
      break;
    }
    const int pi = studio_active_png_index(s);
    if (pi < 0) {
      studio_status(s, "No valid PNG asset available to bind.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    if (studio_anim_clip_add_png(clip, s->media[pi].path,
                                 UINT64_C(100000000))) {
      s->anim_selected = (int)clip->count - 1;
      s->anim_playing = false;
      char msg[160];
      SDL_snprintf(msg, sizeof(msg), "Added PNG frame to object: %s",
                   s->media[pi].name);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to add PNG frame to clip.");
    }
    break;
  }
  case ANIM_BIND_PNG: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = selection(s);
    if (!sel) {
      studio_status(s, "Select an object before binding a PNG.");
      break;
    }
    const int pi = studio_active_png_index(s);
    if (pi < 0) {
      studio_status(s, "No valid PNG asset available to bind.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    bool bound = false;
    if (clip->count == 0) {
      bound = studio_anim_clip_add_png(clip, s->media[pi].path,
                                       UINT64_C(100000000));
      if (bound)
        s->anim_selected = 0;
    } else {
      const size_t idx =
          (size_t)SDL_clamp(s->anim_selected, 0, (int)clip->count - 1);
      bound = studio_anim_clip_set_png(clip, idx, s->media[pi].path);
    }
    if (bound) {
      s->anim_playing = false;
      char msg[160];
      SDL_snprintf(msg, sizeof(msg), "Bound PNG to frame: %s",
                   s->media[pi].name);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to bind PNG to frame.");
    }
    break;
  }
  case ANIM_NEXT_PNG: {
    if (s->count <= 0)
      break;
    const int cur = studio_active_png_index(s);
    for (int step = 1; step <= s->count; ++step) {
      const int cand = (cur < 0 ? step - 1 : (cur + step) % s->count);
      if (!s->media[cand].audio && !s->media[cand].broken) {
        s->selected_asset = cand;
        char msg[160];
        SDL_snprintf(msg, sizeof(msg), "Selected PNG: %s (%s)",
                     s->media[cand].name, s->media[cand].path);
        studio_status(s, msg);
        break;
      }
    }
    break;
  }
  case ANIM_ADD_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = selection(s);
    if (!sel) {
      studio_status(s, "Select an object before adding an atlas frame.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    if (ai < 0 || fi < 0) {
      studio_status(s, "No valid mathot-atlas-v1 frame in project.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const StudioAtlasFrame *af = &at->frames[fi];
    if (studio_anim_clip_add_atlas(clip, at->path, af->id,
                                   UINT64_C(100000000))) {
      s->anim_selected = (int)clip->count - 1;
      s->anim_playing = false;
      char msg[192];
      SDL_snprintf(msg, sizeof(msg),
                   "Added atlas frame to object: %s#%s (%dx%d)", at->name,
                   af->id, af->w, af->h);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to add atlas frame to clip.");
    }
    break;
  }
  case ANIM_BIND_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = selection(s);
    if (!sel) {
      studio_status(s, "Select an object before binding an atlas.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    if (ai < 0 || fi < 0) {
      studio_status(s, "No valid mathot-atlas-v1 frame in project.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const StudioAtlasFrame *af = &at->frames[fi];
    bool bound = false;
    if (clip->count == 0) {
      bound = studio_anim_clip_add_atlas(clip, at->path, af->id,
                                         UINT64_C(100000000));
      if (bound)
        s->anim_selected = 0;
    } else {
      const size_t idx =
          (size_t)SDL_clamp(s->anim_selected, 0, (int)clip->count - 1);
      bound = studio_anim_clip_set_atlas(clip, idx, at->path, af->id);
    }
    if (bound) {
      s->anim_playing = false;
      char msg[192];
      SDL_snprintf(msg, sizeof(msg), "Bound atlas frame: %s#%s (%dx%d)",
                   at->name, af->id, af->w, af->h);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to bind atlas frame.");
    }
    break;
  }
  case ANIM_NEXT_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    if (s->atlas_count <= 0) {
      studio_status(s, "No atlases loaded in project.");
      break;
    }
    const int cur = studio_active_atlas_index(s);
    bool switched = false;
    for (int step = 1; step <= s->atlas_count; ++step) {
      const int cand = (cur < 0 ? step - 1 : (cur + step) % s->atlas_count);
      if (!s->atlases[cand].broken && s->atlases[cand].frame_count > 0) {
        s->selected_atlas = cand;
        s->selected_atlas_frame = 0;
        char msg[192];
        SDL_snprintf(msg, sizeof(msg), "Selected atlas: %s (%d frames, #%s)",
                     s->atlases[cand].name, s->atlases[cand].frame_count,
                     s->atlases[cand].frames[0].id);
        studio_status(s, msg);
        switched = true;
        break;
      }
    }
    if (!switched)
      studio_status(s, "No valid atlas found.");
    break;
  }
  case ANIM_NEXT_ATLAS_FRAME: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    if (ai < 0) {
      studio_status(s, "No valid atlas selected.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const int cur = studio_active_atlas_frame_index(s, ai);
    const int next = cur < 0 ? 0 : (cur + 1) % at->frame_count;
    s->selected_atlas = ai;
    s->selected_atlas_frame = next;
    const StudioAtlasFrame *af = &at->frames[next];
    char msg[192];
    SDL_snprintf(msg, sizeof(msg), "Selected atlas frame: %s#%s (%d,%d %dx%d)",
                 at->name, af->id, af->x, af->y, af->w, af->h);
    studio_status(s, msg);
    break;
  }
  case ANIM_RELOAD_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot reload atlases while playing.");
      break;
    }
    studio_atlases_reload(s);
    diagnose_scene(s);
    int missing_refs = 0;
    for (int c = 0; c < s->anim_bank.count; ++c) {
      const StudioAnimClip *clip = &s->anim_bank.clips[c];
      for (size_t j = 0; j < clip->count; ++j) {
        if (clip->sources[j].kind == STUDIO_ANIM_SRC_ATLAS_ID &&
            !studio_atlas_find_frame(s, clip->sources[j].data.atlas.atlas_path,
                                     clip->sources[j].data.atlas.frame_id))
          ++missing_refs;
      }
    }
    int broken_cnt = 0;
    for (int k = 0; k < s->atlas_count; ++k)
      if (s->atlases[k].broken)
        ++broken_cnt;
    char msg[192];
    if (missing_refs > 0 || broken_cnt > 0) {
      SDL_snprintf(
          msg, sizeof(msg),
          "Atlases reloaded: %d broken, %d missing frames (Diagnostics).",
          broken_cnt, missing_refs);
    } else {
      SDL_snprintf(msg, sizeof(msg), "Atlases reloaded (%d loaded).",
                   s->atlas_count);
    }
    studio_status(s, msg);
    break;
  }
  case ANIM_DELETE: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count &&
          studio_anim_clip_delete(clip, (size_t)s->anim_selected)) {
        s->anim_playing = false;
        if (clip->count == 0)
          s->anim_selected = 0;
        else if ((size_t)s->anim_selected >= clip->count)
          s->anim_selected = (int)clip->count - 1;
        studio_status(s, "Animation frame deleted.");
      }
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count) {
      for (size_t k = (size_t)s->anim_selected; k + 1 < s->timeline.count; ++k)
        s->timeline.frames[k] = s->timeline.frames[k + 1];
      --s->timeline.count;
      s->anim_playing = false;
      if (s->timeline.count == 0)
        s->anim_selected = 0;
      else if ((size_t)s->anim_selected >= s->timeline.count)
        s->anim_selected = (int)s->timeline.count - 1;
      studio_status(s, "Animation frame deleted.");
    }
    break;
  }
  case ANIM_SELECT: {
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    const size_t nframes = clip ? clip->count : s->timeline.count;
    if (i >= 0 && (size_t)i < nframes)
      s->anim_selected = i;
    break;
  }
  case ANIM_MOVE_LEFT: {
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected > 0 && (size_t)s->anim_selected < clip->count &&
          studio_anim_clip_move(clip, (size_t)s->anim_selected, -1))
        --s->anim_selected;
      break;
    }
    if (s->anim_selected > 0 && (size_t)s->anim_selected < s->timeline.count) {
      const MtAnimFrame tmp = s->timeline.frames[s->anim_selected - 1];
      s->timeline.frames[s->anim_selected - 1] =
          s->timeline.frames[s->anim_selected];
      s->timeline.frames[s->anim_selected] = tmp;
      --s->anim_selected;
    }
    break;
  }
  case ANIM_MOVE_RIGHT: {
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 &&
          (size_t)(s->anim_selected + 1) < clip->count &&
          studio_anim_clip_move(clip, (size_t)s->anim_selected, 1))
        ++s->anim_selected;
      break;
    }
    if (s->anim_selected >= 0 &&
        (size_t)(s->anim_selected + 1) < s->timeline.count) {
      const MtAnimFrame tmp = s->timeline.frames[s->anim_selected + 1];
      s->timeline.frames[s->anim_selected + 1] =
          s->timeline.frames[s->anim_selected];
      s->timeline.frames[s->anim_selected] = tmp;
      ++s->anim_selected;
    }
    break;
  }
  case ANIM_DEC_MS: {
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count) {
        uint64_t *d = &clip->frames[s->anim_selected].duration_ns;
        if (*d > UINT64_C(50000000))
          *d -= UINT64_C(50000000);
      }
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count) {
      uint64_t *d = &s->timeline.frames[s->anim_selected].duration_ns;
      if (*d > UINT64_C(50000000))
        *d -= UINT64_C(50000000);
    }
    break;
  }
  case ANIM_INC_MS: {
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count)
        clip->frames[s->anim_selected].duration_ns += UINT64_C(50000000);
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count)
      s->timeline.frames[s->anim_selected].duration_ns += UINT64_C(50000000);
    break;
  }
  case ANIM_MODE: {
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      clip->mode = clip->mode == MT_ANIM_LOOP ? MT_ANIM_ONCE : MT_ANIM_LOOP;
      s->anim_playing = false;
      break;
    }
    s->timeline.mode =
        s->timeline.mode == MT_ANIM_LOOP ? MT_ANIM_ONCE : MT_ANIM_LOOP;
    s->anim_playing = false;
    break;
  }
  case ANIM_PLAY: {
    if (s->anim_playing) {
      s->anim_playing = false;
      s->anim_preview_node_id = 0;
      break;
    }
    MtEditorNode *sel = selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (clip->count == 0) {
        studio_status(s, "Empty clip has no frames to play.");
        break;
      }
      const MtAnimClip mc = {.frames = clip->frames,
                             .frame_count = clip->count,
                             .mode = clip->mode};
      if (mt_anim_init(mc, &s->anim_state) == MT_SUCCESS) {
        s->anim_playing = true;
        s->anim_preview_node_id = clip->node_id;
      }
      break;
    }
    if (s->timeline.count > 0) {
      MtAnimClip mc = {0};
      if (mt_editor_timeline_clip(&s->timeline, &mc) == MT_SUCCESS &&
          mt_anim_init(mc, &s->anim_state) == MT_SUCCESS) {
        s->anim_playing = true;
        s->anim_preview_node_id = 0;
      }
    }
    break;
  }
  case TILE_LAYER:
    s->tile_layer = s->tile_layer ? 0 : 1;
    studio_status(s,
                  s->tile_layer ? "Tile layer: Front." : "Tile layer: Back.");
    break;
  case TILE_ERASE:
    s->tile_erase = !s->tile_erase;
    studio_status(s,
                  s->tile_erase ? "Tile tool: Eraser." : "Tile tool: Brush.");
    break;
  case FX_LIFE_DEC:
    s->fx.particle_life_ms = SDL_max(s->fx.particle_life_ms - 100, 100u);
    break;
  case FX_LIFE_INC:
    s->fx.particle_life_ms = SDL_min(s->fx.particle_life_ms + 100, 5000u);
    break;
  case FX_VOL_DEC:
    s->fx.audio_volume =
        fmaxf(0.0f, roundf((s->fx.audio_volume - 0.1f) * 10.0f) / 10.0f);
    break;
  case FX_VOL_INC:
    s->fx.audio_volume =
        fminf(1.0f, roundf((s->fx.audio_volume + 0.1f) * 10.0f) / 10.0f);
    break;
  case FX_HUD_H:
    s->fx.hud_h = (MtAlign)((s->fx.hud_h + 1) % 3);
    break;
  case FX_HUD_V:
    s->fx.hud_v = (MtAlign)((s->fx.hud_v + 1) % 3);
    break;
  case FX_BURST:
    if (s->particles) {
      const uint64_t life =
          (uint64_t)s->fx.particle_life_ms * UINT64_C(1000000);
      const MtEmitter2 em = {.origin = {0, 0},
                             .velocity_min = {-1, 1},
                             .velocity_max = {1, 2},
                             .acceleration = {0, -2},
                             .lifetime_min_ns = life,
                             .lifetime_max_ns = life,
                             .size = 0.2f};
      mt_particles2_burst(s->particles, em, 8, NULL);
    }
    break;
  case FX_RESET:
    s->fx = studio_default_effects;
    studio_status(s, "Effects reset to defaults.");
    break;
  case RULE_DECREASE:
  case RULE_INCREASE:
    adjust_rule(s, i, h.action == RULE_INCREASE);
    break;
  case RULE_NEXT_SOURCE:
    cycle_rule_source(s, i);
    break;
  case RULE_NEXT_TARGET:
    cycle_rule_target(s, i);
    break;
  case RULE_NEXT_AUDIO:
    cycle_rule_audio(s, i);
    break;
  case RULE_NEXT_SCENE:
    cycle_rule_scene(s, i);
    break;
  case RULE_DELETE:
    delete_rule(s, i);
    break;
  case RULE_MOVE_UP:
    move_rule_up(s, i);
    break;
  case RULE_MOVE_DOWN:
    move_rule_down(s, i);
    break;
  case RULE_UNDO:
    rule_undo(s);
    break;
  case RULE_TRACE_TOGGLE:
    s->rule_trace_enabled = !s->rule_trace_enabled;
    studio_status(s, s->rule_trace_enabled ? "Rule Trace enabled."
                                           : "Rule Trace disabled.");
    break;
  case RULE_ADD_MOVE:
    if (!selection(s))
      studio_status(s, "Select an object before adding a move rule.");
    else if (s->studio_rule_count >= STUDIO_RULES_MAX)
      studio_status(s, "Project rule limit reached.");
    else {
      s->studio_rules[s->studio_rule_count++] =
          (StudioRule){.trigger = SR_TRIG_INPUT,
                       .effect = SR_ACT_MOVE,
                       .source_id = selection(s)->id,
                       .speed = 3.0f};
      s->offset = s->studio_rule_count;
      studio_status(s, "Input move rule added.");
    }
    break;
  case RULE_ADD_COLLIDE_AUDIO:
    add_contact_rule(s, SR_ACT_PLAY_AUDIO);
    break;
  case RULE_ADD_COLLIDE_SCORE:
    add_contact_rule(s, SR_ACT_ADD_SCORE);
    break;
  case RULE_ADD_TIMER_SCENE:
    if (s->studio_rule_count >= STUDIO_RULES_MAX)
      studio_status(s, "Project rule limit reached.");
    else {
      StudioRule r = {.trigger = SR_TRIG_TIMER,
                      .effect = SR_ACT_SWITCH_SCENE,
                      .source_id = selection(s) ? selection(s)->id : 0,
                      .interval_ms = 200};
      SDL_strlcpy(r.payload, "restart", sizeof(r.payload));
      s->studio_rules[s->studio_rule_count++] = r;
      s->offset = s->studio_rule_count;
      studio_status(s, "Timer scene switch rule added.");
    }
    break;
  case RULE_CLEAR:
    if (s->studio_rule_count > 0)
      rule_hist_push(s);
    s->studio_rule_count = 0;
    studio_status(s, "Rules cleared.");
    break;
  case EXPORT_GAME:
    (void)studio_export_game(s, s->export_out_dir);
    break;
  case TREE_SEARCH:
    finish_edit(s, true);
    s->searching_assets = false;
    s->searching_tree = true;
    (void)SDL_StartTextInput(s->window);
    studio_status(s, "Search Outliner. Press Esc to clear or Enter to select.");
    break;
  case TREE_SEARCH_CLEAR:
    s->tree_filter[0] = '\0';
    s->searching_tree = false;
    if (!s->editing && !s->searching_assets)
      (void)SDL_StopTextInput(s->window);
    s->row = 0;
    studio_status(s, "Outliner filter cleared.");
    break;
  case ASSET_SEARCH:
    finish_edit(s, true);
    s->searching_tree = false;
    s->searching_assets = true;
    (void)SDL_StartTextInput(s->window);
    studio_status(s, "Search assets. Press Esc to clear or Enter to confirm.");
    break;
  case ASSET_SEARCH_CLEAR:
    s->asset_filter[0] = '\0';
    s->searching_assets = false;
    if (!s->editing && !s->searching_tree)
      (void)SDL_StopTextInput(s->window);
    s->offset = 0;
    studio_status(s, "Asset filter cleared.");
    break;
  case SCENE_NEW:
    request_guard(s, PENDING_NEW_SCENE, NULL, NULL);
    break;
  case SCENE_NEXT:
    request_guard(s, PENDING_SWITCH_SCENE, NULL, NULL);
    break;
  case DUPLICATE_NODE:
    duplicate_selected(s);
    break;
  case REBIND_ASSET:
    rebind_selected_asset(s);
    break;
  case ASSET:
    if (s->media[i].broken)
      studio_status(s, "Failed to decode asset file.");
    else if (s->media[i].audio)
      studio_status(s, studio_listen(s, &s->media[i])
                           ? "Playing WAV preview."
                           : "Failed to open audio device or WAV file.");
    else {
      s->selected_asset = i;
      s->drag_asset = i;
    }
    break;
  case SHELL_MENU:
    if (i <= 0 || i > 5 || s->shell_menu == i)
      s->shell_menu = 0;
    else
      s->shell_menu = i;
    break;
  case SHELL_PANEL:
    toggle_shell_panel(s, i);
    break;
  case SHELL_LOG:
    toggle_shell_log(s);
    break;
  case SHELL_SPEED: {
    s->pan_speed = (s->pan_speed + 1) % 3;
    static const char *const kPanMsgs[3] = {"Camera speed: 1x (normal).",
                                            "Camera speed: 2x (fast).",
                                            "Camera speed: 0.5x (slow)."};
    studio_status(s, kPanMsgs[s->pan_speed]);
    break;
  }
  case SHELL_GIZMO:
    s->hide_gizmo = !s->hide_gizmo;
    if (s->hide_gizmo)
      studio_gizmo_cancel(s, false);
    studio_status(s, s->hide_gizmo ? "Selection gizmo hidden."
                                   : "Selection gizmo shown.");
    break;
  case GIZMO_MODE:
    if (i >= 0 && i <= 2)
      set_gizmo_mode(s, (StudioGizmoMode)i);
    break;
  case CAMERA_BOUNDS:
    s->show_camera_bounds = !s->show_camera_bounds;
    studio_status(s, s->show_camera_bounds ? "Camera bounds shown (960x600)."
                                           : "Camera bounds hidden.");
    break;
  case ROTATE_STEP:
    rotate_selected_step(s, i == 0 ? 15.0f : -15.0f);
    break;
  case ALIGN_NODES:
    align_selected_cmd(s, i);
    break;
  case ZORDER_NODE:
  case ZORDER_OUTLINER:
    if (i >= STUDIO_ZORDER_BACK && i <= STUDIO_ZORDER_FRONT)
      reorder_selected_cmd(s, (StudioZOrderOp)i);
    break;
  case SHELL_HELP:
    if (i == 1) {
      studio_status(s, "Shortcuts: W/E/R Gizmo, Ctrl+E Export, Ctrl+R/Shift+R "
                       "Rotate, Space Play, S Save, Z/Y Undo/Redo.");
    } else {
      char ver[128];
      SDL_snprintf(ver, sizeof(ver), "mathot 2D Editor · v%s · Obsidian Dark",
                   mt_version());
      studio_status(s, ver);
    }
    break;
  case TREE_TOGGLE:
    if ((size_t)i < a->scene.count) {
      const uint64_t id = a->scene.nodes[i].id;
      studio_tree_toggle_collapse(s, id);
      studio_status(s, studio_tree_is_collapsed(s, id)
                           ? "Hierarchy branch collapsed."
                           : "Hierarchy branch expanded.");
    }
    break;
  case INSPECTOR_CARD:
    if (i >= 0 && i < 4) {
      s->inspector_collapsed[i] = !s->inspector_collapsed[i];
      static const char *const kCards[4] = {"Transform", "Sprite", "Animation",
                                            "Rules"};
      char msg[64];
      SDL_snprintf(msg, sizeof(msg), "%s card %s.", kCards[i],
                   s->inspector_collapsed[i] ? "collapsed" : "expanded");
      studio_status(s, msg);
    }
    break;
  case INSPECTOR_SCROLL:
    s->inspector_scroll = SDL_clamp(s->inspector_scroll + (float)i * 48.0f,
                                    0.0f, s->inspector_max_scroll);
    break;
  case INSPECTOR_ANIM_EDIT:
    s->filter = 4;
    s->offset = 0;
    s->anim_scroll = 0;
    if (s->hide_bottom || s->show_log) {
      s->hide_bottom = false;
      s->show_log = false;
      studio_apply_layout(s);
    }
    studio_status(s, "Opened Animations in Content Drawer.");
    break;
  case BOTTOM_TAB:
    if (i == 0) {
      s->show_log = false;
      if (s->filter == 3)
        s->filter = 0;
      if (s->hide_bottom) {
        s->hide_bottom = false;
        studio_apply_layout(s);
      }
      if (save_layout_cfg(s))
        studio_status(s, "Switched to Content Drawer.");
    } else if (i == 1) {
      s->show_log = true;
      if (s->hide_bottom) {
        s->hide_bottom = false;
        studio_apply_layout(s);
      }
      if (save_layout_cfg(s))
        studio_status(s, "Switched to Console.");
    }
    break;
  case CONSOLE_VIEW:
    s->show_log = true;
    if (s->filter == 3)
      s->filter = 0;
    s->offset = 0;
    if (s->hide_bottom) {
      s->hide_bottom = false;
      studio_apply_layout(s);
    }
    if (save_layout_cfg(s))
      studio_status(s, "Showing Console Output.");
    break;
  case FOLDER_SELECT:
    if (i < 0) {
      s->asset_folder[0] = '\0';
      studio_status(s, "Showing assets from all folders.");
    } else if (i < s->folder_count) {
      if (SDL_strcmp(s->asset_folder, s->folders[i].path) == 0) {
        s->asset_folder[0] = '\0';
        studio_status(s, "Showing assets from all folders.");
      } else {
        SDL_strlcpy(s->asset_folder, s->folders[i].path,
                    sizeof(s->asset_folder));
        char msg[192];
        SDL_snprintf(msg, sizeof(msg), "Folder selected: %s", s->asset_folder);
        studio_status(s, msg);
      }
    }
    if (s->filter >= 3)
      s->filter = 0;
    s->show_log = false;
    s->offset = 0;
    break;
  case FOLDER_TOGGLE:
    if (i >= 0 && i < s->folder_count) {
      s->folders[i].collapsed = !s->folders[i].collapsed;
      studio_status(s, s->folders[i].collapsed ? "Folder collapsed."
                                               : "Folder expanded.");
    }
    break;
  case FOLDER_SCROLL:
    s->folder_scroll = SDL_max(0, s->folder_scroll + i);
    break;
  case ANIM_SCROLL:
    s->anim_scroll = SDL_max(0, s->anim_scroll + i);
    break;
  }
}

/** Etkin stüdyo viewport sınırlarına göre tuvalde nesne seçer. */
static void viewport_pick(Studio *s, MtVec2 pointer) {
  MtEditorApp *app = &s->app;
  if (app->playing || !studio_inside(s->layout.viewport, pointer))
    return;
  const MtRect v = s->layout.viewport;
  const MtEditorPickQuery q = {
      .camera = app->camera,
      .width = (uint32_t)v.width,
      .height = (uint32_t)v.height,
      .screen = {pointer.x - v.x, pointer.y - v.y},
      .half_size = 0.5f,
  };
  uint64_t picked_id = 0U;
  if (mt_editor_scene_pick(&app->scene, q, &picked_id) == MT_SUCCESS &&
      picked_id != 0U) {
    for (size_t i = 0; i < app->scene.count; ++i) {
      if (app->scene.nodes[i].id == picked_id) {
        app->selected = i;
        app->dragging = true;
        studio_status(s, "Object selected in viewport.");
        return;
      }
    }
  }
  app->selected = SIZE_MAX;
  app->dragging = false;
}

static void press(Studio *s) {
  if (s->shell_menu != 0) {
    finish_edit(s, true);
    if (s->searching_tree || s->searching_assets) {
      s->searching_tree = false;
      s->searching_assets = false;
      (void)SDL_StopTextInput(s->window);
    }
    for (int i = s->hit_count - 1; i >= 0; --i) {
      if (studio_inside(s->hits[i].area, s->mouse)) {
        const Hit h = s->hits[i];
        if (h.action != SHELL_MENU)
          s->shell_menu = 0;
        activate(s, h);
        update_cursor(s);
        return;
      }
    }
    s->shell_menu = 0;
    update_cursor(s);
    return;
  }
  /* Ayırıcı sürüklemesi seçim, odak, metin düzenleme, gizmo ve sahneyi
   * değiştirmeden öncelikli olarak yakalanır. */
  if (s->pending == PENDING_NONE) {
    const int split = studio_splitter_hit(s, s->mouse);
    if (split != 0) {
      if (!s->layout_custom) {
        MtEditorLayout def_l = {0};
        (void)mt_editor_app_layout(s->app.width, s->app.height, &def_l);
        const float def_bh =
            def_l.statusbar.y - (def_l.viewport.y + def_l.viewport.height);
        s->panel_left_w =
            s->hide_left ? def_l.hierarchy.width : s->layout.hierarchy.width;
        s->panel_right_w =
            s->hide_right ? def_l.inspector.width : s->layout.inspector.width;
        s->panel_bottom_h =
            s->hide_bottom
                ? def_bh
                : (s->layout.statusbar.y -
                   (s->layout.viewport.y + s->layout.viewport.height));
        s->layout_custom = true;
      }
      s->drag_split = split;
      s->gizmo.hover = STUDIO_GIZMO_HANDLE_NONE;
      update_cursor(s);
      return;
    }
  }
  finish_edit(s, true);
  if (s->searching_tree || s->searching_assets) {
    s->searching_tree = false;
    s->searching_assets = false;
    (void)SDL_StopTextInput(s->window);
  }
  for (int i = s->hit_count - 1; i >= 0; --i)
    if (studio_inside(s->hits[i].area, s->mouse)) {
      activate(s, s->hits[i]);
      return;
    }
  if (s->pending != PENDING_NONE)
    return;
  s->picking_parent = false;
  if (!studio_inside(s->layout.viewport, s->mouse))
    return;
  if (s->app.tool != MT_ETOOL_SELECT && !s->app.playing) {
    if (s->tile_hist_count == 0)
      tile_record(s);
    s->app.dragging = true;
    if (tile_paint_cell(s, world(s)))
      s->gesture = 2;
    return;
  }
  if ((SDL_GetModState() & SDL_KMOD_SHIFT) && !s->app.playing) {
    const size_t prev = s->app.selected;
    viewport_pick(s, s->mouse);
    s->app.dragging = false;
    if (s->app.selected < s->app.scene.count) {
      const size_t picked = s->app.selected;
      s->app.selected = prev;
      toggle_select_index(s, picked);
    } else {
      s->app.selected = prev;
      s->box_selecting = true;
      s->box_additive = true;
      s->box_start = s->mouse;
    }
    return;
  }
  if ((SDL_GetModState() & SDL_KMOD_ALT) && !s->app.playing) {
    const uint64_t picked_id = studio_pick_overlap_next(s, world(s));
    s->app.dragging = false;
    studio_sel_clear(s);
    if (picked_id != 0) {
      for (size_t k = 0; k < s->app.scene.count; ++k) {
        if (s->app.scene.nodes[k].id == picked_id) {
          s->app.selected = k;
          if (!node_locked(s, picked_id))
            studio_sel_toggle(s, picked_id);
          char msg[128];
          SDL_snprintf(msg, sizeof(msg), "Overlap object selected: %s",
                       s->app.scene.nodes[k].name);
          studio_status(s, msg);
          break;
        }
      }
    } else {
      s->app.selected = SIZE_MAX;
    }
    return;
  }
  if (!s->app.playing && !s->hide_gizmo) {
    const StudioGizmoHandle gh = studio_gizmo_hit(s, s->mouse);
    if (gh != STUDIO_GIZMO_HANDLE_NONE) {
      (void)studio_gizmo_begin(s, gh, s->mouse);
      return;
    }
  }
  if (s->multi_sel_count > 1 && !s->app.playing) {
    viewport_pick(s, s->mouse);
    if (s->hide_gizmo)
      s->app.dragging = false;
    if (selection(s) && studio_is_selected(s, selection(s)->id)) {
      s->grab = mt_vec2_sub(selection(s)->transform.translation, world(s));
      s->drag_start_hash = studio_edit_hash(s);
      return;
    }
    studio_sel_clear(s);
    if (!selection(s)) {
      s->box_selecting = true;
      s->box_additive = false;
      s->box_start = s->mouse;
      s->app.dragging = false;
      return;
    }
    s->grab = mt_vec2_sub(selection(s)->transform.translation, world(s));
    s->drag_start_hash = studio_edit_hash(s);
    return;
  }
  studio_sel_clear(s);
  viewport_pick(s, s->mouse);
  if (s->hide_gizmo)
    s->app.dragging = false;
  if (selection(s)) {
    s->grab = mt_vec2_sub(selection(s)->transform.translation, world(s));
    s->drag_start_hash = studio_edit_hash(s);
  } else if (!s->app.playing) {
    s->box_selecting = true;
    s->box_additive = false;
    s->box_start = s->mouse;
    s->app.dragging = false;
  }
}

static void move(Studio *s, MtVec2 delta) {
  if (s->drag_split != 0) {
    const float w = (float)s->app.width;
    float min_v = 0.0f, max_v = 0.0f;
    studio_layout_drag_bounds(s, s->drag_split, &min_v, &max_v);
    if (s->drag_split == 1) {
      const float raw_lw = s->swap_sides ? (w - s->mouse.x) : s->mouse.x;
      s->panel_left_w = fminf(fmaxf(raw_lw, min_v), max_v);
    } else if (s->drag_split == 2) {
      const float raw_rw = s->swap_sides ? s->mouse.x : (w - s->mouse.x);
      s->panel_right_w = fminf(fmaxf(raw_rw, min_v), max_v);
    } else if (s->drag_split == 3) {
      const float raw_bh = s->layout.statusbar.y - s->mouse.y;
      s->panel_bottom_h = fminf(fmaxf(raw_bh, min_v), max_v);
    }
    studio_apply_layout(s);
    update_cursor(s);
    return;
  }
  MtEditorNode *n = selection(s);
  MtEditorApp *a = &s->app;
  if (s->pan) {
    const float mult = s->pan_speed == 1   ? 2.0f
                       : s->pan_speed == 2 ? 0.5f
                                           : 1.0f;
    mt_editor_app_pan(a, (MtVec2){delta.x * mult, delta.y * mult});
    return;
  }
  if (a->playing)
    return;
  if (s->gizmo.active) {
    studio_gizmo_update(s, s->mouse);
    return;
  }
  if (s->field >= 0 && n) {
    if (!s->dragged_field && fabsf(s->mouse.x - s->start_x) >= 3.0f)
      s->dragged_field = true;
    if (!s->dragged_field)
      return;
    float speed = s->field == 4 ? .017453293f : .025f;
    if (SDL_GetModState() & SDL_KMOD_SHIFT)
      speed *= .1f;
    float value = s->start_value + (s->mouse.x - s->start_x) * speed;
    if (s->field == 2 || s->field == 3) {
      value = fmaxf(.1f, value);
      mark_prefab_override(s, n->id, PREFAB_OVR_SCALE);
    }
    *property(n, s->field) = value;
    s->gesture = 1;
  } else if (a->dragging && studio_inside(s->layout.viewport, s->mouse)) {
    if (a->tool != MT_ETOOL_SELECT) {
      if (tile_paint_cell(s, world(s)))
        s->gesture = 2;
    } else if (!s->hide_gizmo && n && !node_locked(s, n->id)) {
      MtVec2 raw_pos = mt_vec2_add(world(s), s->grab);
      MtVec2 raw_shift = mt_vec2_sub(raw_pos, n->transform.translation);
      if (hypotf(raw_shift.x, raw_shift.y) <= 1e-5f)
        return;
      MtVec2 pos = raw_pos;
      if (a->grid_snap)
        mt_editor_snap_grid(pos, a->grid_size, &pos);
      const MtVec2 shift = mt_vec2_sub(pos, n->transform.translation);
      if (hypotf(shift.x, shift.y) <= 1e-5f)
        return;
      if (s->multi_sel_count > 1 && studio_is_selected(s, n->id)) {
        for (size_t k = 0; k < a->scene.count; ++k) {
          MtEditorNode *m = &a->scene.nodes[k];
          if (!m->visible || node_locked(s, m->id))
            continue;
          if (!studio_is_selected(s, m->id) &&
              !node_has_selected_ancestor(s, m->id))
            continue;
          m->transform.translation =
              mt_vec2_add(m->transform.translation, shift);
          mark_prefab_override(s, m->id, PREFAB_OVR_POS);
        }
      } else {
        const uint64_t root_id = n->id;
        n->transform.translation = pos;
        mark_prefab_override(s, n->id, PREFAB_OVR_POS);
        for (size_t k = 0; k < a->scene.count; ++k) {
          MtEditorNode *m = &a->scene.nodes[k];
          if (m->id == root_id || !m->visible || node_locked(s, m->id))
            continue;
          if (!node_is_descendant_of(&a->scene, m->id, root_id))
            continue;
          m->transform.translation =
              mt_vec2_add(m->transform.translation, shift);
          mark_prefab_override(s, m->id, PREFAB_OVR_POS);
        }
      }
      s->gesture = 1;
    }
  } else {
    studio_gizmo_update_hover(s);
  }
  update_cursor(s);
}

static void release(Studio *s) {
  if (s->gizmo.active) {
    (void)studio_gizmo_end(s);
    studio_gizmo_update_hover(s);
    return;
  }
  if (s->box_selecting) {
    const bool additive = s->box_additive;
    s->box_selecting = false;
    s->box_additive = false;
    const MtRect vp = s->layout.viewport;
    const float sx0 = fminf(fmaxf(s->box_start.x, vp.x), vp.x + vp.width);
    const float sy0 = fminf(fmaxf(s->box_start.y, vp.y), vp.y + vp.height);
    const float sx1 = fminf(fmaxf(s->mouse.x, vp.x), vp.x + vp.width);
    const float sy1 = fminf(fmaxf(s->mouse.y, vp.y), vp.y + vp.height);
    if (fabsf(sx1 - sx0) >= 4.0f || fabsf(sy1 - sy0) >= 4.0f) {
      if (additive && s->multi_sel_count == 0 &&
          s->app.selected < s->app.scene.count) {
        studio_sel_toggle(s, s->app.scene.nodes[s->app.selected].id);
      }
      const MtRect box = {sx0, sy0, sx1 - sx0, sy1 - sy0};
      const int cnt = studio_sel_box(s, box, additive);
      if (cnt > 0) {
        if (s->app.selected >= s->app.scene.count ||
            !studio_is_selected(s, s->app.scene.nodes[s->app.selected].id)) {
          s->app.selected = SIZE_MAX;
          for (size_t j = 0; j < s->app.scene.count; ++j) {
            if (s->app.scene.nodes[j].id == s->multi_sel[0]) {
              s->app.selected = j;
              break;
            }
          }
        }
        char msg[64];
        if (cnt == 1)
          SDL_strlcpy(msg, "1 object box-selected.", sizeof(msg));
        else
          SDL_snprintf(msg, sizeof(msg), "%d objects box-selected.", cnt);
        studio_status(s, msg);
      } else if (!additive) {
        s->app.selected = SIZE_MAX;
      }
    }
    return;
  }
  if (s->drag_split != 0) {
    s->drag_split = 0;
    update_cursor(s);
    if (save_layout_cfg(s))
      studio_status(s, "Panel size updated.");
    return;
  }
  MtEditorApp *a = &s->app;
  if (s->field >= 0 && !s->dragged_field && !a->playing && selection(s)) {
    const int f = s->field;
    float v = *property(selection(s), f);
    if (f == 4)
      v *= 57.29578f;
    SDL_snprintf(s->input, sizeof(s->input), "%.2f", (double)v);
    s->edit_field = f;
    s->editing = SDL_StartTextInput(s->window);
    s->field = -1;
    s->gesture = 0;
    studio_status(s, "Type value. Press Enter to confirm or Esc to cancel.");
    return;
  }
  if (s->gesture == 2)
    tile_record(s);
  else if (s->gesture &&
           (s->field >= 0 || studio_edit_hash(s) != s->drag_start_hash))
    record(s);
  s->gesture = 0;
  s->field = -1;
  s->dragged_field = false;
  a->dragging = false;
  if (s->drag_asset < 0)
    return;
  Media *m = &s->media[s->drag_asset];
  s->drag_asset = -1;
  if (a->playing)
    return;
  if (studio_inside(s->layout.viewport, s->mouse)) {
    MtEditorNode n = {
        .id = a->next_id,
        .visible = true,
        .transform = {.translation = world(s), .scale = {m->aspect, 1}}};
    if (a->grid_snap)
      mt_editor_snap_grid(n.transform.translation, a->grid_size,
                          &n.transform.translation);
    SDL_strlcpy(n.name, m->name, sizeof(n.name));
    SDL_strlcpy(n.asset, m->path, sizeof(n.asset));
    for (size_t j = 0; j < a->scene.count;) {
      if (a->scene.nodes[j++].id == n.id) {
        n.id = n.id == UINT64_MAX ? 1 : n.id + 1;
        j = 0;
      }
    }
    if (mt_editor_scene_add(&a->scene, n) != MT_SUCCESS) {
      studio_status(s, "Failed to add object.");
      return;
    }
    a->next_id = n.id == UINT64_MAX ? 1 : n.id + 1;
    studio_sel_clear(s);
    a->selected = a->scene.count - 1;
    s->row = (int)a->selected;
    record(s);
    studio_status(s, "Object added to scene.");
  } else if (selection(s) && studio_inside(s->layout.inspector, s->mouse)) {
    MtEditorNode *n = selection(s);
    SDL_strlcpy(n->asset, m->path, sizeof(n->asset));
    mark_prefab_override(s, n->id, PREFAB_OVR_ASSET);
    record(s);
    studio_status(s, "Selected object sprite updated.");
  } else {
    char msg[160];
    SDL_snprintf(
        msg, sizeof(msg),
        "PNG selected: %s. Drag to viewport or click + PNG in Animation.",
        m->name);
    studio_status(s, msg);
  }
}

static bool key(Studio *s, SDL_Keycode code, SDL_Keymod mod) {
  const SDL_Keymod mods = mod | SDL_GetModState();
  if (s->pending != PENDING_NONE) {
    if (code == SDLK_ESCAPE) {
      s->pending = PENDING_NONE;
      s->pending_path[0] = '\0';
      s->pending_name[0] = '\0';
      studio_status(s, "Action cancelled. Editing remains open.");
    }
    return true;
  }
  if (s->searching_tree) {
    if (code == SDLK_ESCAPE) {
      s->tree_filter[0] = '\0';
      s->searching_tree = false;
      (void)SDL_StopTextInput(s->window);
      s->row = 0;
    } else if (code == SDLK_RETURN || code == SDLK_KP_ENTER) {
      s->searching_tree = false;
      (void)SDL_StopTextInput(s->window);
      for (size_t i = 0; i < s->app.scene.count; ++i) {
        if (SDL_strcasestr(s->app.scene.nodes[i].name, s->tree_filter)) {
          s->app.selected = i;
          break;
        }
      }
    } else if (code == SDLK_BACKSPACE) {
      size_t n = SDL_strlen(s->tree_filter);
      if (n) {
        do {
          --n;
        } while (n && ((unsigned char)s->tree_filter[n] & 0xc0) == 0x80);
        s->tree_filter[n] = '\0';
        s->row = 0;
      }
    }
    return true;
  }
  if (s->searching_assets) {
    if (code == SDLK_ESCAPE) {
      s->asset_filter[0] = '\0';
      s->searching_assets = false;
      (void)SDL_StopTextInput(s->window);
      s->offset = 0;
    } else if (code == SDLK_RETURN || code == SDLK_KP_ENTER) {
      s->searching_assets = false;
      (void)SDL_StopTextInput(s->window);
    } else if (code == SDLK_BACKSPACE) {
      size_t n = SDL_strlen(s->asset_filter);
      if (n) {
        do {
          --n;
        } while (n && ((unsigned char)s->asset_filter[n] & 0xc0) == 0x80);
        s->asset_filter[n] = '\0';
        s->offset = 0;
      }
    }
    return true;
  }
  if (s->editing) {
    if (code == SDLK_RETURN || code == SDLK_KP_ENTER || code == SDLK_ESCAPE)
      finish_edit(s, code != SDLK_ESCAPE);
    else if (code == SDLK_DELETE)
      s->input[0] = 0;
    else if (code == SDLK_BACKSPACE) {
      size_t n = SDL_strlen(s->input);
      if (n) {
        do {
          --n;
        } while (n && ((unsigned char)s->input[n] & 0xc0) == 0x80);
        s->input[n] = 0;
      }
    }
    return true;
  }
  if (s->picking_parent && code == SDLK_ESCAPE) {
    s->picking_parent = false;
    studio_status(s, "Parent selection cancelled.");
    return true;
  }
  if (s->shell_menu != 0 && code == SDLK_ESCAPE) {
    s->shell_menu = 0;
    return true;
  }
  if (s->gizmo.active) {
    if (code == SDLK_ESCAPE)
      studio_gizmo_cancel(s, true);
    return true;
  }
  if (s->box_selecting) {
    if (code == SDLK_ESCAPE) {
      s->box_selecting = false;
      s->box_additive = false;
      studio_status(s, "Selection cancelled.");
    }
    return true;
  }
  if (s->field >= 0 || s->app.dragging || s->drag_asset >= 0)
    return true;
  switch (code) {
  case SDLK_ESCAPE:
    request_guard(s, PENDING_QUIT, NULL, NULL);
    return !s->quit_now;
  case SDLK_N:
    command(s, MT_ECMD_ADD_NODE);
    break;
  case SDLK_A:
    if (mods & SDL_KMOD_CTRL)
      select_all_visible(s);
    break;
  case SDLK_D:
    if (mods & SDL_KMOD_CTRL)
      duplicate_selected(s);
    break;
  case SDLK_H:
    if (mods & SDL_KMOD_ALT)
      align_selected_cmd(s, 4);
    else
      toggle_selected_visible(s);
    break;
  case SDLK_W:
    if (!(mods & (SDL_KMOD_CTRL | SDL_KMOD_ALT | SDL_KMOD_SHIFT)))
      set_gizmo_mode(s, STUDIO_GIZMO_MOVE);
    break;
  case SDLK_R:
    if ((mods & SDL_KMOD_CTRL) && (mods & SDL_KMOD_SHIFT))
      reset_prefab_cmd(s);
    else if (mods & SDL_KMOD_ALT)
      align_selected_cmd(s, 2);
    else if (mods & SDL_KMOD_SHIFT)
      rotate_selected_step(s, -15.0f);
    else if (mods & SDL_KMOD_CTRL)
      rotate_selected_step(s, 15.0f);
    else
      set_gizmo_mode(s, STUDIO_GIZMO_SCALE);
    break;
  case SDLK_V:
    if (mods & SDL_KMOD_ALT)
      align_selected_cmd(s, 5);
    break;
  case SDLK_0:
    reset_selected_transform(s);
    break;
  case SDLK_DELETE:
    delete_selected_nodes(s);
    break;
  case SDLK_Z:
    command(s, MT_ECMD_UNDO);
    break;
  case SDLK_Y:
    command(s, MT_ECMD_REDO);
    break;
  case SDLK_SPACE:
    command(s, MT_ECMD_TOGGLE_PLAY);
    break;
  case SDLK_P:
    if (mods & SDL_KMOD_CTRL) {
      if (mods & SDL_KMOD_SHIFT)
        place_last_prefab(s);
      else
        save_selected_prefab(s);
    } else if (s->app.playing) {
      activate(s, (Hit){.action = PREVIEW_PAUSE});
    }
    break;
  case SDLK_U:
    if ((mods & SDL_KMOD_CTRL) && (mods & SDL_KMOD_SHIFT))
      sync_prefabs_cmd(s);
    break;
  case SDLK_PERIOD:
    if (s->app.playing)
      activate(s, (Hit){.action = PREVIEW_STEP});
    break;
  case SDLK_G:
    command(s, MT_ECMD_TOGGLE_SNAP);
    break;
  case SDLK_LEFTBRACKET:
    step_grid_size(s, -1);
    break;
  case SDLK_RIGHTBRACKET:
    step_grid_size(s, 1);
    break;
  case SDLK_S:
    command(s, MT_ECMD_SAVE_SCENE);
    break;
  case SDLK_L:
    if (mods & SDL_KMOD_CTRL)
      lock_selected_nodes(s);
    else if (mods & SDL_KMOD_ALT)
      align_selected_cmd(s, 0);
    else
      command(s, MT_ECMD_LOAD_SCENE);
    break;
  case SDLK_T:
    if (mods & SDL_KMOD_ALT)
      align_selected_cmd(s, 1);
    break;
  case SDLK_E:
    if (mods & SDL_KMOD_CTRL)
      command(s, MT_ECMD_EXPORT_MANIFEST);
    else if (!(mods & (SDL_KMOD_ALT | SDL_KMOD_SHIFT)))
      set_gizmo_mode(s, STUDIO_GIZMO_ROTATE);
    break;
  case SDLK_B:
    if (mods & SDL_KMOD_ALT)
      align_selected_cmd(s, 3);
    else
      command(s, MT_ECMD_ADD_RULE);
    break;
  case SDLK_F:
    if (mods & SDL_KMOD_CTRL) {
      s->searching_tree = true;
      (void)SDL_StartTextInput(s->window);
      studio_status(s,
                    "Search Outliner. Press Esc to clear or Enter to select.");
    } else if (mods & SDL_KMOD_SHIFT) {
      frame_selection(s);
    } else {
      frame_scene(s);
    }
    break;
  case SDLK_LEFT:
    if (mods & SDL_KMOD_SHIFT)
      nudge_selected(s, -1.0f, 0.0f);
    break;
  case SDLK_RIGHT:
    if (mods & SDL_KMOD_SHIFT)
      nudge_selected(s, 1.0f, 0.0f);
    break;
  case SDLK_DOWN:
    if (mods & SDL_KMOD_ALT) {
      reorder_selected_cmd(s, STUDIO_ZORDER_FORWARD);
      break;
    }
    if (mods & SDL_KMOD_SHIFT) {
      nudge_selected(s, 0.0f, -1.0f);
      break;
    }
    if (!s->app.playing && s->app.scene.count > 0) {
      studio_sel_clear(s);
      s->app.selected = s->app.selected < s->app.scene.count
                            ? (s->app.selected + 1) % s->app.scene.count
                            : 0;
    }
    break;
  case SDLK_TAB:
    if (!s->app.playing && s->app.scene.count > 0) {
      studio_sel_clear(s);
      s->app.selected = s->app.selected < s->app.scene.count
                            ? (s->app.selected + 1) % s->app.scene.count
                            : 0;
    }
    break;
  case SDLK_UP:
    if (mods & SDL_KMOD_ALT) {
      reorder_selected_cmd(s, STUDIO_ZORDER_BACKWARD);
      break;
    }
    if (mods & SDL_KMOD_SHIFT) {
      nudge_selected(s, 0.0f, 1.0f);
      break;
    }
    if (!s->app.playing && s->app.scene.count > 0) {
      studio_sel_clear(s);
      s->app.selected =
          s->app.selected < s->app.scene.count && s->app.selected > 0
              ? s->app.selected - 1
              : s->app.scene.count - 1;
    }
    break;
  case SDLK_F1:
    toggle_shell_panel(s, 1);
    break;
  case SDLK_F2:
    if (!s->app.playing && selection(s)) {
      s->picking_parent = false;
      s->input[0] = '\0';
      s->edit_field = -1;
      s->editing = true;
      (void)SDL_StartTextInput(s->window);
    }
    break;
  case SDLK_F3:
    if (!s->app.playing && selection(s)) {
      s->picking_parent = false;
      s->input[0] = '\0';
      s->edit_field = 0;
      s->editing = true;
      (void)SDL_StartTextInput(s->window);
    }
    break;
  case SDLK_F4:
    activate(s, (Hit){.action = RULE_TRACE_TOGGLE});
    break;
  case SDLK_F7:
    toggle_shell_log(s);
    break;
  case SDLK_F8:
    toggle_shell_panel(s, 8);
    break;
  case SDLK_F9:
    toggle_shell_panel(s, 9);
    break;
  case SDLK_F10:
    toggle_shell_panel(s, 10);
    break;
  case SDLK_F11:
    toggle_shell_panel(s, 11);
    break;
  case SDLK_F12:
    toggle_shell_panel(s, 12);
    break;
  case SDLK_1:
  case SDLK_2:
  case SDLK_3:
    set_studio_tool(s, (MtEditorTool)(code - SDLK_1));
    break;
  case PENDING_NEW_SCENE:
    (void)create_project_scene(s);
    break;
  case PENDING_SWITCH_SCENE:
    (void)switch_next_scene(s);
    break;
  default:
    break;
  }
  return true;
}

static bool event(Studio *s, SDL_Event ev) {
  float ratio = SDL_GetWindowPixelDensity(s->window);
  switch (ev.type) {
  case SDL_EVENT_QUIT:
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    request_guard(s, PENDING_QUIT, NULL, NULL);
    return !s->quit_now;
  case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    if (ev.window.data1 >= 960 && ev.window.data2 >= 660) {
      s->drag_split = 0;
      s->app.width = (uint32_t)ev.window.data1;
      s->app.height = (uint32_t)ev.window.data2;
      studio_apply_layout(s);
      if (s->app.camera.zoom == s->home_zoom && !s->app.camera.position.x &&
          !s->app.camera.position.y)
        frame_scene(s);
      s->hit_count = 0;
      update_cursor(s);
    }
    break;
  case SDL_EVENT_WINDOW_MINIMIZED:
    s->drag_split = 0;
    update_cursor(s);
    break;
  case SDL_EVENT_WINDOW_RESTORED: {
    int pw = 0, ph = 0;
    if (s->window && SDL_GetWindowSizeInPixels(s->window, &pw, &ph) &&
        pw >= 960 && ph >= 660) {
      s->drag_split = 0;
      s->app.width = (uint32_t)pw;
      s->app.height = (uint32_t)ph;
      studio_apply_layout(s);
      if (s->app.camera.zoom == s->home_zoom && !s->app.camera.position.x &&
          !s->app.camera.position.y)
        frame_scene(s);
      s->hit_count = 0;
      update_cursor(s);
    }
    break;
  }
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP:
    s->mouse = (MtVec2){ev.button.x * ratio, ev.button.y * ratio};
    if (ev.button.button == SDL_BUTTON_LEFT) {
      s->mouse_down = (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN);
      if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        press(s);
      else
        release(s);
    }
    if (ev.button.button == SDL_BUTTON_RIGHT) {
      if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && s->gizmo.active) {
        studio_gizmo_cancel(s, true);
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && s->box_selecting) {
        s->box_selecting = false;
        s->box_additive = false;
        studio_status(s, "Selection cancelled.");
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && s->shell_menu != 0) {
        s->shell_menu = 0;
      } else {
        s->pan = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                 studio_inside(s->layout.viewport, s->mouse);
      }
    }
    break;
  case SDL_EVENT_MOUSE_MOTION:
    s->mouse = (MtVec2){ev.motion.x * ratio, ev.motion.y * ratio};
    move(s, (MtVec2){ev.motion.xrel * ratio, ev.motion.yrel * ratio});
    break;
  case SDL_EVENT_MOUSE_WHEEL:
    if (studio_inside(s->layout.viewport, s->mouse)) {
      const MtVec2 anchor = world(s);
      command(s, ev.wheel.y > 0 ? MT_ECMD_ZOOM_IN : MT_ECMD_ZOOM_OUT);
      s->app.camera.position =
          mt_vec2_add(s->app.camera.position, mt_vec2_sub(anchor, world(s)));
    } else if (studio_inside(s->layout.hierarchy, s->mouse))
      s->row += ev.wheel.y < 0 ? 1 : -1;
    else if (studio_inside(s->layout.inspector, s->mouse))
      s->inspector_scroll =
          SDL_clamp(s->inspector_scroll + (ev.wheel.y < 0 ? 36.0f : -36.0f),
                    0.0f, s->inspector_max_scroll);
    else if (!s->hide_bottom &&
             s->mouse.y >= s->layout.viewport.y + s->layout.viewport.height &&
             s->mouse.y < s->layout.statusbar.y) {
      const float bw =
          s->swap_sides ? s->layout.hierarchy.x : s->layout.inspector.x;
      const float nav_w = studio_drawer_nav_width(bw);
      const int dir = ev.wheel.y < 0 ? 1 : -1;
      if (!s->show_log && s->mouse.x < nav_w) {
        s->folder_scroll = SDL_max(0, s->folder_scroll + dir);
      } else if (!s->show_log && s->filter == 4) {
        s->anim_scroll = SDL_max(0, s->anim_scroll + dir);
      } else if (!s->show_log && s->filter < 3) {
        const int step = SDL_max(1, s->drawer_grid_cols);
        s->offset = SDL_max(0, s->offset + dir * step);
      } else {
        s->offset = SDL_max(0, s->offset + dir);
      }
    }
    break;
  case SDL_EVENT_KEY_DOWN:
    if (!ev.key.repeat || s->editing)
      return key(s, ev.key.key, ev.key.mod);
    break;
  case SDL_EVENT_TEXT_INPUT:
    if (s->searching_tree &&
        SDL_strlen(s->tree_filter) + SDL_strlen(ev.text.text) <
            sizeof(s->tree_filter)) {
      SDL_strlcat(s->tree_filter, ev.text.text, sizeof(s->tree_filter));
      s->row = 0;
    } else if (s->searching_assets &&
               SDL_strlen(s->asset_filter) + SDL_strlen(ev.text.text) <
                   sizeof(s->asset_filter)) {
      SDL_strlcat(s->asset_filter, ev.text.text, sizeof(s->asset_filter));
      s->offset = 0;
    } else if (s->editing && SDL_strlen(s->input) + SDL_strlen(ev.text.text) <
                                 sizeof(s->input))
      SDL_strlcat(s->input, ev.text.text, sizeof(s->input));
    break;
  case SDL_EVENT_DROP_FILE:
    if (ev.drop.data) {
      SDL_PathInfo info;
      if (ends_with_mtproj(ev.drop.data) ||
          (SDL_GetPathInfo(ev.drop.data, &info) &&
           info.type == SDL_PATHTYPE_DIRECTORY))
        request_guard(s, PENDING_OPEN_PROJECT, ev.drop.data, NULL);
      else
        studio_import(s, ev.drop.data);
    }
    break;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    s->pan = false;
    s->box_selecting = false;
    s->box_additive = false;
    s->shell_menu = 0;
    s->drag_asset = -1;
    s->drag_split = 0;
    s->picking_parent = false;
    studio_gizmo_cancel(s, false);
    release(s);
    finish_edit(s, false);
    update_cursor(s);
    break;
  default:
    if (dialog_event_type && ev.type == dialog_event_type && ev.user.data1) {
      char *chosen = (char *)ev.user.data1;
      if (ev.user.code == 1)
        studio_new_project(s, chosen, NULL);
      else if (ev.user.code == 2)
        studio_open_project(s, chosen);
      SDL_free(chosen);
    }
    break;
  }
  return true;
}

static bool preview_input(Studio *s, uint64_t elapsed_ns, bool test_right) {
  const bool *keys = SDL_GetKeyboardState(NULL);
  const int dx = (int)keys[SDL_SCANCODE_RIGHT] - (int)keys[SDL_SCANCODE_LEFT];
  const int dy = (int)keys[SDL_SCANCODE_UP] - (int)keys[SDL_SCANCODE_DOWN];
  if (s->app.preview.mode == MT_PREVIEW_PAUSED)
    return studio_project_step(s, STUDIO_TICK_NS, dx, dy);
  return studio_project_advance(s, elapsed_ns, test_right ? 1 : dx,
                                test_right ? 0 : dy);
}

static bool exercise(Studio *s) {
  MtRect r = s->layout.viewport;
  MtVec2 p = s->app.scene.nodes[6].transform.translation;
  s->app.selected = SIZE_MAX;
  s->mouse = (MtVec2){r.x + r.width / 2 + p.x * s->home_zoom,
                      r.y + r.height / 2 - p.y * s->home_zoom};
  press(s);
  if (!s->app.dragging || s->app.selected != 6)
    return false;
  s->mouse.x += 30;
  move(s, (MtVec2){30, 0});
  release(s);
  if (s->app.scene.nodes[6].transform.translation.x <= p.x)
    return false;
  key(s, SDLK_Z, 0);
  if (s->app.scene.nodes[6].transform.translation.x != p.x)
    return false;
  key(s, SDLK_N, 0);
  return s->app.scene.count == 8;
}

static bool filter_visible(Studio *s, int filter, int index) {
  activate(s, (Hit){.action = FILTER, .index = filter});
  if (!studio_draw(s) ||
      mt_renderer_present(s->renderer, (MtColor){0, 0, 0, 1}) != MT_SUCCESS)
    return false;
  bool present = false;
  for (int i = 0; i < s->hit_count; i++) {
    Hit h = s->hits[i];
    if (h.action != ASSET)
      continue;
    if (s->media[h.index].audio != (filter == 2))
      return false;
    if (h.index == index)
      present = true;
  }
  return present;
}

static bool check_media(Studio *s, char **files) {
  Media *bad = studio_find(s, "assets/bad.png");
  if (!bad || !bad->broken || SDL_GetPathInfo(s->app.save_path, NULL))
    return false;
  MtEditorNode *node = selection(s);
  SDL_strlcpy(node->asset, "assets/missing.png", sizeof(node->asset));
  record(s);
  command(s, MT_ECMD_SAVE_SCENE);
  command(s, MT_ECMD_LOAD_SCENE);
  if (!s->opened || !SDL_strstr(s->app.status, "Missing"))
    return false;
  s->app.selected = 6;
  int i = s->count;
  studio_import(s, files[0]);
  studio_import(s, files[1]);
  if (s->count != i + 2 || !s->media[i].texture.id || !s->media[i + 1].audio)
    return false;
  if (!filter_visible(s, 2, i + 1))
    return false;
  activate(s, (Hit){.action = ASSET, .index = i + 1});
  if (!s->sound || s->filter != 2)
    return false;
  if (!filter_visible(s, 1, i))
    return false;
  activate(s, (Hit){.action = ASSET, .index = i});
  s->mouse = (MtVec2){s->layout.inspector.x + 10, s->layout.inspector.y + 100};
  release(s);
  command(s, MT_ECMD_SAVE_SCENE);
  key(s, SDLK_Z, 0);
  if (SDL_strcmp(s->app.scene.nodes[6].asset, "assets/missing.png") != 0)
    return false;
  load_current(s);
  return s->app.scene.count == 7 &&
         studio_find(s, s->app.scene.nodes[6].asset) == &s->media[i];
}

static bool run_parity_input(Studio *s, const char *scene_out,
                             const char *input_path, const char *state_path) {
  if (mt_editor_scene_save(&s->app.scene, scene_out) != MT_SUCCESS)
    return false;
  command(s, MT_ECMD_ADD_RULE);
  command(s, MT_ECMD_TOGGLE_PLAY);
  if (!s->app.playing)
    return false;
  mt_editor_preview_pause(&s->app.preview);
  FILE *fp = fopen(input_path, "r");
  if (!fp)
    return false;
  unsigned long long step_ns = 0;
  int dx = 0, dy = 0;
  while (fscanf(fp, "%llu %d %d", &step_ns, &dx, &dy) == 3) {
    if (!studio_sim_step(&s->app, (uint64_t)step_ns, dx, dy)) {
      fclose(fp);
      return false;
    }
  }
  fclose(fp);
  FILE *out = fopen(state_path, "w");
  if (!out)
    return false;
  const MtRect v = s->layout.viewport;
  fprintf(out, "viewport %d %d %d %d\n", (int)v.x, (int)v.y, (int)v.width,
          (int)v.height);
  fprintf(out, "score %lld\n", (long long)s->app.preview_score);
  fprintf(out, "steps %llu\n", (unsigned long long)s->app.preview.step_count);
  for (size_t i = 0; i < s->app.preview.runtime.count; ++i) {
    const MtEditorNode *n = &s->app.preview.runtime.nodes[i];
    fprintf(out, "node %llu %.6f %.6f %.6f %.6f %.6f\n",
            (unsigned long long)n->id, (double)n->transform.translation.x,
            (double)n->transform.translation.y, (double)n->transform.scale.x,
            (double)n->transform.scale.y, (double)n->transform.radians);
  }
  fclose(out);
  return true;
}

static bool shell_capsule_single_row(const Studio *s) {
  const MtRect v = s->layout.viewport;
  MtRect rs[4] = {0};
  const Action acts[4] = {SHELL_SPEED, CENTER, SHELL_GIZMO, GRID};
  const int idxs[4] = {0, 1, 0, 1};
  for (int k = 0; k < 4; ++k) {
    bool found = false;
    for (int i = 0; i < s->hit_count; ++i) {
      if (s->hits[i].action == acts[k] && s->hits[i].index == idxs[k]) {
        rs[k] = s->hits[i].area;
        found = true;
        break;
      }
    }
    if (!found || rs[k].x < v.x || rs[k].y < v.y ||
        rs[k].x + rs[k].width > v.x + v.width + 1.0f ||
        rs[k].y + rs[k].height > v.y + v.height + 1.0f)
      return false;
    if (k > 0 && (fabsf(rs[k].y - rs[0].y) > 1.0f ||
                  rs[k].x < rs[k - 1].x + rs[k - 1].width - 0.5f))
      return false;
  }
  return true;
}

bool studio_check_shell(Studio *s, int step, bool compact) {
  static bool initial_snap = false;
  static MtVec2 snap_pt = {0};
  const float toolbar_bottom = s->layout.toolbar.y + s->layout.toolbar.height;
  if (!studio_theme_validate(studio_theme_current()))
    return false;
  /* Adım 2 (#149): İkinci üst şerit yok; viewport doğrudan toolbar altında. */
  if (fabsf(s->layout.viewport.y - toolbar_bottom) > 1.0f)
    return false;
  if (s->ui_clipped_count > 0)
    return false;
  switch (step) {
  case 0:
    if (s->shell_menu != 0 || s->hide_left || s->hide_right || s->hide_bottom ||
        s->swap_sides || s->show_log || s->pan_speed != 0 || s->hide_gizmo ||
        s->app.playing)
      return false;
    initial_snap = s->app.grid_snap;
    /* Tek araç çubuğu + yüzer kapsül + 4 Inspector kartı + Export yok. */
    if (!studio_test_hit(s, COMMAND, MT_ECMD_TOGGLE_SNAP, &snap_pt) ||
        !studio_test_hit(s, GRID, 0, NULL) ||
        !studio_test_hit(s, PROJECT_NEW, 0, NULL) ||
        !studio_test_hit(s, PROJECT_OPEN, 0, NULL) ||
        !studio_test_hit(s, SHELL_MENU, 4, NULL) ||
        !studio_test_hit(s, SHELL_MENU, 5, NULL) ||
        !shell_capsule_single_row(s) ||
        !studio_test_hit(s, INSPECTOR_CARD, 0, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 1, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 2, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 3, NULL) ||
        !studio_test_hit(s, BOTTOM_TAB, 0, NULL) ||
        !studio_test_hit(s, BOTTOM_TAB, 1, NULL) ||
        studio_test_hit(s, EXPORT_GAME, 0, NULL) ||
        studio_test_hit(s, COMMAND, MT_ECMD_EXPORT_MANIFEST, NULL))
      return false;
    return studio_test_click(s, SHELL_MENU, 1);
  case 1:
    if (s->shell_menu != 1 ||
        !studio_test_hit(s, COMMAND, MT_ECMD_EXPORT_MANIFEST, NULL))
      return false;
    return studio_test_click_at(snap_pt);
  case 2:
    if (s->shell_menu != 0 || s->app.grid_snap != initial_snap)
      return false;
    return studio_test_click(s, SHELL_MENU, 3);
  case 3:
    if (s->shell_menu != 3)
      return false;
    return studio_test_click(s, SHELL_PANEL, 9);
  case 4:
    if (!s->hide_left || s->shell_menu != 0)
      return false;
    return studio_test_key(SDLK_F9);
  case 5:
    if (s->hide_left)
      return false;
    return studio_test_key(SDLK_F11);
  case 6:
    if (!s->hide_bottom)
      return false;
    return studio_test_key(SDLK_F11);
  case 7:
    if (s->hide_bottom)
      return false;
    return studio_test_key(SDLK_F10);
  case 8:
    if (!s->hide_right)
      return false;
    return studio_test_key(SDLK_F10);
  case 9:
    if (s->hide_right)
      return false;
    /* Inspector Transform kartını daralt ve takaslı düzende kaydırmayı sına. */
    return studio_test_click(s, INSPECTOR_CARD, 0);
  case 10:
    if (!s->inspector_collapsed[0] || studio_test_hit(s, PROPERTY, 0, NULL))
      return false;
    return studio_test_click(s, INSPECTOR_CARD, 0) && studio_test_key(SDLK_F12);
  case 11:
    if (s->inspector_collapsed[0] || !studio_test_hit(s, PROPERTY, 0, NULL) ||
        !s->swap_sides)
      return false;
    if (compact && (!studio_test_hit(s, INSPECTOR_SCROLL, 1, NULL) ||
                    !studio_test_click(s, INSPECTOR_SCROLL, 1)))
      return false;
    /* Dar özel panel genişliğinde taşma ve kırpma olmadığını sına. */
    s->layout_custom = true;
    s->panel_left_w = 152.0f;
    s->panel_right_w = 204.0f;
    s->panel_bottom_h = 172.0f;
    studio_apply_layout(s);
    return true;
  case 12:
    if (s->ui_clipped_count > 0 ||
        !studio_test_hit(s, INSPECTOR_CARD, 0, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 1, NULL) ||
        !studio_test_hit(s, INSPECTOR_CARD, 2, NULL))
      return false;
    return studio_test_key(SDLK_F8);
  case 13:
    if (s->swap_sides || s->layout_custom)
      return false;
    /* Outliner ağaç daraltma/genişletme kontrolü (node 6 -> parent node 2). */
    return studio_test_click(s, PARENT_PICK, 0) &&
           studio_test_click(s, SELECT, 2);
  case 14:
    if (s->app.scene.nodes[6].parent_id != s->app.scene.nodes[2].id ||
        !studio_test_hit(s, TREE_TOGGLE, 2, NULL) ||
        !studio_test_hit(s, SELECT, 6, NULL))
      return false;
    return studio_test_click(s, TREE_TOGGLE, 2);
  case 15:
    if (studio_test_hit(s, SELECT, 6, NULL))
      return false;
    return studio_test_click(s, TREE_TOGGLE, 2);
  case 16:
    if (!studio_test_hit(s, SELECT, 6, NULL))
      return false;
    return studio_test_key(SDLK_Z) && studio_test_key(SDLK_F7);
  case 17:
    if (!s->show_log || s->hide_bottom || s->log_count <= 0)
      return false;
    return studio_test_key(SDLK_F11);
  case 18:
    if (s->show_log || s->hide_bottom)
      return false;
    return studio_test_click(s, SHELL_SPEED, 0);
  case 19:
    if (s->pan_speed != 1)
      return false;
    return studio_test_click(s, SHELL_GIZMO, 0);
  case 20:
    if (!s->hide_gizmo)
      return false;
    return studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  case 21:
    if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PLAYING)
      return false;
    return studio_test_click(s, PREVIEW_PAUSE, 0);
  case 22:
    if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PAUSED)
      return false;
    return studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  case 23:
    if (s->app.playing)
      return false;
    printf("SHELL_TEST_OK compact=%d nodes=%zu log_count=%d speed=%d "
           "gizmo=%d theme_ok=1 clipped=%d cards=4 capsule=1 single_bar=1 "
           "tree_toggle=1 narrow_ok=1\n",
           compact ? 1 : 0, s->app.scene.count, s->log_count, s->pan_speed,
           s->hide_gizmo ? 0 : 1, s->ui_clipped_count);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

int main(int argc, char **argv) {
  const bool placement = argc >= 2 && strcmp(argv[1], "--test-placement") == 0;
  int scale = 0;
  if (placement) {
    if (argc != 3 || (strcmp(argv[2], "1") && strcmp(argv[2], "2")))
      return EXIT_FAILURE;
    scale = argv[2][0] - '0';
  }
  const bool inspect_save =
      argc == 2 && strcmp(argv[1], "--test-inspector-save") == 0;
  const bool inspect_reload =
      argc == 2 && strcmp(argv[1], "--test-inspector-reload") == 0;
  const bool inspect = inspect_save || inspect_reload;
  const bool history = argc == 2 && strcmp(argv[1], "--test-history") == 0;
  const bool proj_flow =
      argc == 7 && strcmp(argv[1], "--test-project-flow") == 0;
  const bool proj_reopen =
      argc == 4 && strcmp(argv[1], "--test-project-reopen") == 0;
  const bool guard_reopen =
      argc == 3 && strcmp(argv[1], "--test-guard-reopen") == 0;
  const bool guard_compact =
      argc == 4 && strcmp(argv[1], "--test-guard-compact") == 0;
  const bool guard = guard_reopen || guard_compact ||
                     (argc == 4 && strcmp(argv[1], "--test-guard") == 0);
  const int guard_steps = guard_reopen ? 1 : STUDIO_GUARD_STEPS;
  const bool preview_test = argc == 3 && strcmp(argv[1], "--test-preview") == 0;
  const bool diag_test = argc == 3 && strcmp(argv[1], "--test-diag") == 0;
  const bool anim_save_compact =
      (argc == 2 || argc == 4) &&
      strcmp(argv[1], "--test-anim-save-compact") == 0;
  const bool anim_save =
      anim_save_compact ||
      ((argc == 2 || argc == 4) && strcmp(argv[1], "--test-anim-save") == 0);
  const bool anim_reload =
      argc == 2 && strcmp(argv[1], "--test-anim-reload") == 0;
  const bool anim_test = anim_save || anim_reload;
  const char *anim_before_png = (anim_save && argc == 4) ? argv[2] : NULL;
  const char *anim_after_png = (anim_save && argc == 4) ? argv[3] : NULL;
  const int anim_limit = anim_reload ? 2 : STUDIO_ANIM_SAVE_STEPS;
  const bool sprite_anim_save_compact =
      argc == 7 && strcmp(argv[1], "--test-sprite-anim-save-compact") == 0;
  const bool sprite_anim_save =
      sprite_anim_save_compact ||
      (argc == 7 && strcmp(argv[1], "--test-sprite-anim-save") == 0);
  const bool sprite_anim_reopen =
      argc == 3 && strcmp(argv[1], "--test-sprite-anim-reopen") == 0;
  const bool sprite_anim_switch =
      argc == 5 && strcmp(argv[1], "--test-sprite-anim-switch") == 0;
  const bool sprite_anim_missing =
      argc == 3 && strcmp(argv[1], "--test-sprite-anim-missing") == 0;
  const bool sprite_anim_empty =
      argc == 3 && strcmp(argv[1], "--test-sprite-anim-empty") == 0;
  const bool sprite_anim_format =
      argc == 3 && strcmp(argv[1], "--test-sprite-anim-format") == 0;
  const bool sprite_anim_parity =
      argc == 6 && strcmp(argv[1], "--test-sprite-anim-parity") == 0;
  const bool sprite_anim_test = sprite_anim_save || sprite_anim_reopen ||
                                sprite_anim_switch || sprite_anim_missing ||
                                sprite_anim_empty || sprite_anim_format ||
                                sprite_anim_parity;
  const int sprite_anim_mode = sprite_anim_save      ? 0
                               : sprite_anim_reopen  ? 1
                               : sprite_anim_switch  ? 2
                               : sprite_anim_missing ? 3
                               : sprite_anim_empty   ? 4
                               : sprite_anim_format  ? 5
                                                     : 6;
  const int sprite_anim_limit = sprite_anim_save      ? 18
                                : sprite_anim_reopen  ? 2
                                : sprite_anim_switch  ? 3
                                : sprite_anim_missing ? 3
                                : sprite_anim_empty   ? 9
                                                      : 1;
  const bool tiles_save =
      argc == 2 && strcmp(argv[1], "--test-tiles-save") == 0;
  const bool tiles_reload =
      argc == 2 && strcmp(argv[1], "--test-tiles-reload") == 0;
  const bool tiles_test = tiles_save || tiles_reload;
  const bool fx_save_compact =
      argc == 2 && strcmp(argv[1], "--test-fx-save-compact") == 0;
  const bool fx_save =
      fx_save_compact || (argc == 2 && strcmp(argv[1], "--test-fx-save") == 0);
  const bool fx_reload = argc == 2 && strcmp(argv[1], "--test-fx-reload") == 0;
  const bool fx_test = fx_save || fx_reload;
  const int fx_limit = fx_reload ? 4 : 15;
  const bool rules_compact =
      (argc == 3 || argc == 4) && strcmp(argv[1], "--test-rules-compact") == 0;
  const bool rules_test =
      rules_compact ||
      ((argc == 3 || argc == 4) && strcmp(argv[1], "--test-rules") == 0);
  const int rules_limit = 26;
  const bool persist_save =
      argc == 5 && strcmp(argv[1], "--test-persist-save") == 0;
  const bool persist_reload =
      argc == 5 && strcmp(argv[1], "--test-persist-reload") == 0;
  const bool persist_test = persist_save || persist_reload;
  const bool slow = argc > 2 && strcmp(argv[argc - 1], "--slow") == 0;
  const int nocode_args = slow ? argc - 1 : argc;
  const bool nocode_compact =
      nocode_args == 6 && strcmp(argv[1], "--test-nocode-build-compact") == 0;
  const bool nocode_build =
      nocode_compact ||
      (nocode_args == 6 && strcmp(argv[1], "--test-nocode-build") == 0);
  const bool paced =
      nocode_args == 3 && strcmp(argv[1], "--test-nocode-paced") == 0;
  const bool nocode_play =
      paced || (nocode_args == 3 && strcmp(argv[1], "--test-nocode-play") == 0);
  const bool nocode_test = nocode_build || nocode_play;
  NocodeTest nocode = {.play_only = nocode_play,
                       .slow = slow,
                       .paced = paced,
                       .frame_count =
                           paced ? NOCODE_PACED_FRAMES : NOCODE_FRAMES,
                       .first_frame = nocode_play ? 1 : 12,
                       .max_x = -INFINITY};
  const int nocode_steps = nocode.first_frame + nocode.frame_count + 1;
  int recovery_mode = 0;
  bool recovery_compact = false;
  if (argc == 3 && strcmp(argv[1], "--test-recovery-prep") == 0)
    recovery_mode = 1;
  else if (argc == 3 && strcmp(argv[1], "--test-recovery-discard") == 0)
    recovery_mode = 2;
  else if (argc == 3 &&
           strcmp(argv[1], "--test-recovery-discard-compact") == 0) {
    recovery_mode = 2;
    recovery_compact = true;
  } else if (argc == 3 && strcmp(argv[1], "--test-recovery-apply") == 0)
    recovery_mode = 3;
  else if (argc == 3 && strcmp(argv[1], "--test-recovery-migrate") == 0)
    recovery_mode = 4;
  else if (argc == 3 && strcmp(argv[1], "--test-recovery-verify") == 0)
    recovery_mode = 5;
  else if (argc == 3 && strcmp(argv[1], "--test-recovery-corrupt") == 0)
    recovery_mode = 6;
  const bool perf_test = argc == 4 && strcmp(argv[1], "--test-perf") == 0;
  const int perf_count = perf_test ? atoi(argv[3]) : 0;
  const bool frame_perf_compact =
      (argc == 4 || argc == 5) &&
      strcmp(argv[1], "--test-frame-perf-compact") == 0;
  const bool frame_perf_test =
      frame_perf_compact ||
      ((argc == 4 || argc == 5) && strcmp(argv[1], "--test-frame-perf") == 0);
  const bool frame_perf_build =
      frame_perf_test && strcmp(argv[3], "build") == 0;
  const bool frame_perf_play = frame_perf_test && strcmp(argv[3], "play") == 0;
  const bool frame_perf_edit = frame_perf_test && strcmp(argv[3], "edit") == 0;
  if (frame_perf_test && !frame_perf_build && !frame_perf_play &&
      !frame_perf_edit)
    return EXIT_FAILURE;
  int layout_mode = 0;
  if (argc == 3 && strcmp(argv[1], "--test-layout-save") == 0)
    layout_mode = 1;
  else if (argc == 3 && strcmp(argv[1], "--test-layout-reload") == 0)
    layout_mode = 2;
  else if (argc == 3 && strcmp(argv[1], "--test-layout-corrupt") == 0)
    layout_mode = 3;
  const bool a11y_test = argc == 4 && strcmp(argv[1], "--test-a11y") == 0;
  const bool shelf_compact =
      argc == 6 && strcmp(argv[1], "--test-shelf-compact") == 0;
  const bool shelf_test =
      shelf_compact || (argc == 6 && strcmp(argv[1], "--test-shelf") == 0);
  if (a11y_test || shelf_test) {
    if (strcmp(argv[2], "1") && strcmp(argv[2], "2"))
      return EXIT_FAILURE;
    scale = argv[2][0] - '0';
  }
  const bool multi_save =
      argc == 3 && strcmp(argv[1], "--test-multi-save") == 0;
  const bool multi_reload =
      argc == 3 && strcmp(argv[1], "--test-multi-reload") == 0;
  const bool multi_test = multi_save || multi_reload;
  const bool prefab_build =
      argc == 3 && strcmp(argv[1], "--test-prefab-build") == 0;
  const bool prefab_verify =
      argc == 3 && strcmp(argv[1], "--test-prefab-verify") == 0;
  const bool prefab_test = prefab_build || prefab_verify;
  const bool layers_save =
      argc == 3 && strcmp(argv[1], "--test-layers-save") == 0;
  const bool layers_reload =
      argc == 3 && strcmp(argv[1], "--test-layers-reload") == 0;
  const bool layers_test = layers_save || layers_reload;
  const bool camera_test = argc == 2 && strcmp(argv[1], "--test-camera") == 0;
  const bool rule_dbg_test =
      argc == 2 && strcmp(argv[1], "--test-rule-debug") == 0;
  const bool audio_grp_test =
      argc == 3 && strcmp(argv[1], "--test-audio-groups") == 0;
  const bool i18n_ui_test = argc == 2 && strcmp(argv[1], "--test-i18n-ui") == 0;
  const bool map_perf_test =
      argc == 2 && strcmp(argv[1], "--test-map-perf") == 0;
  const bool export_game_test =
      argc == 4 && strcmp(argv[1], "--test-export-game") == 0;
  const bool tree_search_test =
      argc == 2 && strcmp(argv[1], "--test-tree-search") == 0;
  const bool multi_scene_reopen =
      argc == 3 && strcmp(argv[1], "--test-multi-scene-reopen") == 0;
  const bool multi_scene_test =
      multi_scene_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-multi-scene") == 0);
  const bool asset_search_test =
      argc == 4 && strcmp(argv[1], "--test-asset-search") == 0;
  const bool duplicate_reopen =
      argc == 3 && strcmp(argv[1], "--test-duplicate-reopen") == 0;
  const bool duplicate_test =
      duplicate_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-duplicate") == 0);
  const bool reorder_reopen =
      argc == 3 && strcmp(argv[1], "--test-reorder-reopen") == 0;
  const bool reorder_test =
      reorder_reopen || (argc == 3 && strcmp(argv[1], "--test-reorder") == 0);
  const bool quick_keys_reopen =
      argc == 3 && strcmp(argv[1], "--test-quick-keys-reopen") == 0;
  const bool quick_keys_test =
      quick_keys_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-quick-keys") == 0);
  const bool rebind_reopen =
      argc == 3 && strcmp(argv[1], "--test-rebind-reopen") == 0;
  const bool rebind_test =
      rebind_reopen || (argc == 4 && strcmp(argv[1], "--test-rebind") == 0);
  const bool multi_ops_reopen =
      argc == 3 && strcmp(argv[1], "--test-multi-ops-reopen") == 0;
  const bool multi_ops_test =
      multi_ops_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-multi-ops") == 0);
  const bool marquee_align_reopen =
      argc == 3 && strcmp(argv[1], "--test-marquee-align-reopen") == 0;
  const bool marquee_align_test =
      marquee_align_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-marquee-align") == 0);
  const bool lock_node_reopen =
      argc == 3 && strcmp(argv[1], "--test-lock-node-reopen") == 0;
  const bool lock_node_test =
      lock_node_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-lock-node") == 0);
  const bool perf_hud_test =
      argc == 2 && strcmp(argv[1], "--test-perf-hud") == 0;
  const bool rule_trace_ui_test =
      argc == 2 && strcmp(argv[1], "--test-rule-trace-ui") == 0;
  const bool prefab_ui_reopen =
      argc == 3 && strcmp(argv[1], "--test-prefab-ui-reopen") == 0;
  const bool prefab_ui_test =
      prefab_ui_reopen ||
      (argc == 3 && strcmp(argv[1], "--test-prefab-ui") == 0);
  const bool overlap_pick_test =
      argc == 2 && strcmp(argv[1], "--test-overlap-pick") == 0;
  const bool grid_step_test =
      argc == 2 && strcmp(argv[1], "--test-grid-step") == 0;
  const bool shell_compact =
      argc == 2 && strcmp(argv[1], "--test-shell-compact") == 0;
  const bool shell_test =
      shell_compact || (argc == 2 && strcmp(argv[1], "--test-shell") == 0);
  const bool theme_compact =
      argc == 2 && strcmp(argv[1], "--test-theme-compact") == 0;
  const bool theme_test =
      theme_compact || (argc == 2 && strcmp(argv[1], "--test-theme") == 0);
  const bool drawer_compact =
      (argc == 5 || argc == 8) && strcmp(argv[1], "--test-drawer-compact") == 0;
  const bool drawer_test =
      drawer_compact ||
      ((argc == 5 || argc == 8) && strcmp(argv[1], "--test-drawer") == 0);
  const bool panels160_compact =
      (argc == 6 || argc == 7) &&
      strcmp(argv[1], "--test-panels-160-compact") == 0;
  const bool panels160_test =
      panels160_compact ||
      ((argc == 6 || argc == 7) && strcmp(argv[1], "--test-panels-160") == 0);
  const bool ergonomy_reopen =
      argc == 3 && strcmp(argv[1], "--test-ergonomy-reopen") == 0;
  const bool ergonomy_compact = (argc == 3 || argc == 4) &&
                                strcmp(argv[1], "--test-ergonomy-compact") == 0;
  const bool ergonomy_test =
      ergonomy_reopen || ergonomy_compact ||
      ((argc == 3 || argc == 4) && strcmp(argv[1], "--test-ergonomy") == 0);
  const bool gizmo_reopen =
      argc == 3 && strcmp(argv[1], "--test-gizmo-reopen") == 0;
  const bool gizmo_compact =
      (argc == 3 || argc == 4) && strcmp(argv[1], "--test-gizmo-compact") == 0;
  const bool gizmo_test =
      gizmo_reopen || gizmo_compact ||
      ((argc == 3 || argc == 4) && strcmp(argv[1], "--test-gizmo") == 0);
  const bool za_reopen =
      argc == 4 && strcmp(argv[1], "--test-zorder-align-reopen") == 0;
  const bool za_parity =
      argc == 6 && strcmp(argv[1], "--test-zorder-align-parity") == 0;
  const bool za_compact = (argc == 6 || argc == 7) &&
                          strcmp(argv[1], "--test-zorder-align-compact") == 0;
  const bool za_test =
      za_reopen || za_parity || za_compact ||
      ((argc == 6 || argc == 7) && strcmp(argv[1], "--test-zorder-align") == 0);
  const int za_mode = za_reopen ? 1 : (za_parity ? 2 : 0);
  const int za_limit = za_reopen ? 1 : (za_parity ? 4 : 45);
  const bool delivery_build_compact =
      (argc == 8 || argc == 9) &&
      strcmp(argv[1], "--test-delivery-build-compact") == 0;
  const bool delivery_build =
      delivery_build_compact || ((argc == 8 || argc == 9) &&
                                 strcmp(argv[1], "--test-delivery-build") == 0);
  const bool delivery_reopen =
      argc == 4 && strcmp(argv[1], "--test-delivery-reopen") == 0;
  const bool delivery_parity =
      argc == 4 && strcmp(argv[1], "--test-delivery-parity") == 0;
  const bool delivery_missing =
      argc == 4 && strcmp(argv[1], "--test-delivery-missing") == 0;
  const bool delivery_save_fail =
      argc == 3 && strcmp(argv[1], "--test-delivery-save-fail") == 0;
  const bool delivery_test = delivery_build || delivery_reopen ||
                             delivery_parity || delivery_missing ||
                             delivery_save_fail;
  const int delivery_mode = delivery_build     ? 0
                            : delivery_reopen  ? 1
                            : delivery_parity  ? 2
                            : delivery_missing ? 3
                                               : 4;
  const int delivery_limit = delivery_build     ? 32
                             : delivery_reopen  ? 9
                             : delivery_parity  ? 1
                             : delivery_missing ? 2
                                                : 3;
  const bool parity = argc == 5 && strcmp(argv[1], "--parity-preview") == 0;
  const bool new_proj_cli =
      (argc == 3 || argc == 4) && strcmp(argv[1], "--new-project") == 0;
  const bool open_proj_cli = (argc == 3 && strcmp(argv[1], "--project") == 0) ||
                             (argc == 2 && ends_with_mtproj(argv[1]));
  const bool media = argc == 4 && strcmp(argv[1], "--test-media") == 0;
  const bool test = media || (argc == 2 && strcmp(argv[1], "--test") == 0);
  const bool compact =
      nocode_compact || guard_compact || shelf_compact || recovery_compact ||
      fx_save_compact || anim_save_compact || sprite_anim_save_compact ||
      rules_compact || shell_compact || theme_compact || drawer_compact ||
      panels160_compact || ergonomy_compact || gizmo_compact || za_compact ||
      delivery_build_compact || frame_perf_compact ||
      (argc == 2 && strcmp(argv[1], "--compact") == 0) || layout_mode == 2 ||
      layout_mode == 3;
  const uint32_t width = compact ? 960 : 1360, height = compact ? 660 : 824;
  MtWindow *window = NULL;
  Studio s = {.drag_asset = -1,
              .selected_asset = -1,
              .selected_atlas = -1,
              .field = -1,
              .edit_field = -1,
              .sky = true,
              .show_camera_bounds = true,
              .gizmo_mode = STUDIO_GIZMO_MOVE,
              .fx = studio_default_effects,
              .expected_density = scale};
  bool ok = mt_editor_app_init(&s.app, width, height) == MT_SUCCESS &&
            mt_particles2_create((MtParticleConfig){.capacity = 64, .seed = 42},
                                 &s.particles) == MT_SUCCESS &&
            mt_window_create_internal(
                (MtWindowConfig){"mathot   ·   2D Editor", width, height},
                placement || a11y_test || shelf_test, &window) == MT_SUCCESS &&
            mt_renderer_create(window, &s.renderer) == MT_SUCCESS;
  if (ok) {
    dialog_event_type = SDL_RegisterEvents(1);
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    if (count == 1)
      s.window = windows[0];
    SDL_free(windows);
    ok = s.window && SDL_SetWindowMinimumSize(s.window, 960, 660) &&
         mt_editor_app_layout(s.app.width, s.app.height, &s.layout) ==
             MT_SUCCESS;
    if (ok) {
      init_cursors(&s);
      studio_apply_layout(&s);
      ok = studio_load(&s) && initial_scene(&s);
    }
    if (ok && (new_proj_cli || nocode_build))
      ok = studio_new_project(&s, argv[2],
                              nocode_build ? "Kodsuz Örnek"
                              : argc == 4  ? argv[3]
                                           : NULL);
    if (ok &&
        (open_proj_cli || nocode_play || guard_reopen || export_game_test ||
         multi_scene_reopen || duplicate_reopen || reorder_reopen ||
         quick_keys_reopen || rebind_reopen || multi_ops_reopen ||
         marquee_align_reopen || prefab_ui_reopen || lock_node_reopen ||
         ergonomy_reopen || gizmo_reopen || za_reopen || delivery_reopen ||
         delivery_parity || delivery_missing || delivery_save_fail ||
         frame_perf_edit || frame_perf_play))
      ok = studio_open_project(&s, argc == 2 ? argv[1] : argv[2]);
    if (ok && proj_reopen)
      ok = studio_open_project(&s, argv[2]);
    if (ok && parity)
      ok = run_parity_input(&s, argv[2], argv[3], argv[4]);
  }
  uint64_t last = mt_time_ns();
  int frames = 0;
  bool running = true;
  const int inspect_limit = inspect_reload ? 3 : 18;
  while (ok && running && !s.quit_now) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev) && running && !s.quit_now) {
      if (parity) {
        if (ev.type == SDL_EVENT_QUIT ||
            ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
          running = false;
      } else {
        running = event(&s, ev);
      }
    }
    if (!running || s.quit_now)
      break;
    uint64_t now = mt_time_ns();
    uint64_t elapsed_ns = now > last ? now - last : 0;
    float dt = fminf(.05f, fmaxf(.001f, (float)elapsed_ns * 1e-9f));
    const float frame_ms = (float)elapsed_ns * 1e-6f;
    s.perf_frame_ms = s.perf_frame_ms > 0.0f
                          ? (s.perf_frame_ms * 0.85f + frame_ms * 0.15f)
                          : frame_ms;
    last = now;
    if (test) {
      if (frames == 1)
        ok = media ? check_media(&s, argv + 2) : exercise(&s);
      if (frames == 2 || frames == 4)
        command(&s, MT_ECMD_TOGGLE_PLAY);
    }
    if (ok && s.app.playing && s.app.preview.mode == MT_PREVIEW_PLAYING) {
      if (nocode_test)
        elapsed_ns =
            paced ? studio_test_frame_duration(frames - nocode.first_frame)
                  : STUDIO_TICK_NS;
      ok = preview_input(&s, elapsed_ns, nocode_test);
    }
    if (ok && !s.app.playing && s.anim_playing) {
      if (s.anim_preview_node_id != 0) {
        const StudioAnimClip *clip =
            studio_anim_bank_find_const(&s.anim_bank, s.anim_preview_node_id);
        if (clip && clip->count > 0) {
          const MtAnimClip mc = {.frames = clip->frames,
                                 .frame_count = clip->count,
                                 .mode = clip->mode};
          (void)mt_anim_step(mc, &s.anim_state, (uint64_t)((double)dt * 1e9));
        } else {
          s.anim_playing = false;
        }
      } else if (s.timeline.count > 0) {
        MtAnimClip clip = {0};
        if (mt_editor_timeline_clip(&s.timeline, &clip) == MT_SUCCESS)
          mt_anim_step(clip, &s.anim_state, (uint64_t)((double)dt * 1e9));
      }
    }
    if (ok && !mt_window_minimized(window)) {
      const MtColor clear_bg =
          s.app.playing
              ? (MtColor){.009f, .012f, .018f, 1.0f}
              : studio_theme_color(studio_theme_current()->background, 1.0f);
      ok = studio_draw(&s) &&
           mt_renderer_present(s.renderer, clear_bg) == MT_SUCCESS;
    }
    if (placement && ok) {
      ok = studio_check_placement(&s, frames);
      if (!ok)
        SDL_SetError("Yerleştirme adımı %d başarısız (beklenen yoğunluk %d)",
                     frames, scale);
      if (++frames == 9)
        break;
    }
    if (inspect && ok) {
      ok = studio_check_inspector(&s, frames, inspect_reload);
      if (!ok)
        SDL_SetError("Panel adımı %d başarısız (%s)", frames,
                     inspect_reload ? "yeniden açma" : "kayıt");
      if (++frames == inspect_limit)
        break;
    }
    if (history && ok) {
      ok = studio_check_history(&s, frames);
      if (!ok)
        SDL_SetError("Geçmiş adımı %d başarısız", frames);
      if (++frames == 20)
        break;
    }
    if (proj_flow && ok) {
      ok = studio_check_project_flow(&s, frames, argv + 2);
      if (!ok)
        SDL_SetError("Proje akışı adımı %d başarısız", frames);
      if (++frames == 9)
        break;
    }
    if (proj_reopen && ok) {
      ok = studio_check_project_reopen(&s, frames, argv[3]);
      if (!ok)
        SDL_SetError("Taşınan proje açma adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (guard && ok) {
      ok = guard_reopen ? studio_check_guard_reopen(&s)
                        : studio_check_guard(&s, frames, argv + 2);
      if (!ok)
        SDL_SetError("Koruma adımı %d başarısız", frames);
      if (++frames == guard_steps)
        break;
    }
    if (preview_test && ok) {
      ok = studio_check_preview(&s, frames, argv[2]);
      if (!ok)
        SDL_SetError("Önizleme adımı %d başarısız", frames);
      if (++frames == 141)
        break;
    }
    if (diag_test && ok) {
      ok = studio_check_diag(&s, frames, argv[2]);
      if (!ok)
        SDL_SetError("Tanı adımı %d başarısız", frames);
      if (++frames == 8)
        break;
    }
    if (anim_test && ok) {
      ok = studio_check_anim(&s, frames, anim_reload, anim_before_png,
                             anim_after_png);
      if (!ok)
        SDL_SetError("Animasyon adımı %d başarısız (%s)", frames,
                     anim_reload         ? "yeniden açma"
                     : anim_save_compact ? "kompakt"
                                         : "normal");
      if (++frames == anim_limit)
        break;
    }
    if (sprite_anim_test && ok) {
      ok = studio_check_sprite_anim(&s, frames, sprite_anim_mode, argv);
      if (!ok)
        SDL_SetError("Sprite animasyon adımı %d başarısız (mode=%d)", frames,
                     sprite_anim_mode);
      if (++frames == sprite_anim_limit)
        break;
    }
    if (tiles_test && ok) {
      const int tile_limit = tiles_reload ? 3 : 12;
      ok = studio_check_tiles(&s, frames, tiles_reload);
      if (!ok)
        SDL_SetError("Harita adımı %d başarısız", frames);
      if (++frames == tile_limit)
        break;
    }
    if (fx_test && ok) {
      ok = studio_check_fx(&s, frames, fx_reload);
      if (!ok)
        SDL_SetError("Efekt adımı %d başarısız", frames);
      if (++frames == fx_limit)
        break;
    }
    if (rules_test && ok) {
      ok = studio_check_rules(&s, frames, argv[2], rules_compact,
                              argc > 3 ? argv[3] : NULL);
      if (!ok)
        SDL_SetError("Kural adımı %d başarısız (compact=%d)", frames,
                     rules_compact ? 1 : 0);
      if (++frames == rules_limit)
        break;
    }
    if (persist_test && ok) {
      const int plim = persist_reload ? 4 : 5;
      ok = studio_check_persist(&s, frames, argv + 2, persist_reload);
      if (!ok)
        SDL_SetError("Kalıcılık adımı %d başarısız", frames);
      if (++frames == plim)
        break;
    }
    if (nocode_test && ok) {
      ok = studio_check_nocode(&s, frames, argv + 2, &nocode);
      if (!ok)
        SDL_SetError("Kodsuz örnek adımı %d başarısız", frames);
      if (++frames == nocode_steps)
        break;
    }
    if (recovery_mode > 0 && ok) {
      const int rlim = recovery_mode == 3   ? 6
                       : recovery_mode == 2 ? 5
                       : recovery_mode == 6 ? 4
                                            : 3;
      ok = studio_check_recovery(&s, frames, argv + 2, recovery_mode);
      if (!ok)
        SDL_SetError("Kurtarma adımı %d başarısız", frames);
      if (++frames == rlim)
        break;
    }
    if (perf_test && ok) {
      ok = studio_check_perf(&s, frames, argv[2], perf_count);
      if (!ok)
        SDL_SetError("Performans adımı %d başarısız", frames);
      if (++frames == 4)
        break;
    }
    if (frame_perf_test && ok) {
      if (frame_perf_build)
        ok = studio_build_frame_perf_fixture(&s, argv[2]);
      else
        ok = studio_run_frame_perf(&s, false, frame_perf_play,
                                   argc == 5 ? argv[4] : NULL);
      if (!ok)
        SDL_SetError("Kare ölçüm adımı başarısız");
      ++frames;
      break;
    }
    if (layout_mode > 0 && ok) {
      ok = studio_check_layout(&s, frames, argv[2], layout_mode);
      if (!ok)
        SDL_SetError("Düzen adımı %d başarısız", frames);
      if (++frames == 4)
        break;
    }
    if (a11y_test && ok) {
      ok = studio_check_a11y(&s, frames, argv[3], scale);
      if (!ok)
        SDL_SetError("Erişilebilirlik adımı %d başarısız", frames);
      if (++frames == 9)
        break;
    }
    if (shelf_test && ok) {
      ok = studio_check_shelf(&s, frames, scale, argv + 3);
      if (!ok)
        SDL_SetError("Varlık rafı adımı %d başarısız", frames);
      if (++frames == 5)
        break;
    }
    if (multi_test && ok) {
      const int mlim = multi_reload ? 3 : 8;
      ok = studio_check_multi(&s, frames, argv[2], multi_reload);
      if (!ok)
        SDL_SetError("Çoklu seçim adımı %d başarısız", frames);
      if (++frames == mlim)
        break;
    }
    if (prefab_test && ok) {
      const int pflim = prefab_verify ? 3 : 5;
      ok = studio_check_prefab(&s, frames, argv[2], prefab_verify);
      if (!ok)
        SDL_SetError("Prefab adımı %d başarısız", frames);
      if (++frames == pflim)
        break;
    }
    if (layers_test && ok) {
      ok = studio_check_layers(&s, frames, argv[2], layers_reload);
      if (!ok)
        SDL_SetError("Katman adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (camera_test && ok) {
      ok = studio_check_camera(&s, frames);
      if (!ok)
        SDL_SetError("Kamera adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (rule_dbg_test && ok) {
      ok = studio_check_rule_debug(&s, frames);
      if (!ok)
        SDL_SetError("Kural izleme adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (audio_grp_test && ok) {
      ok = studio_check_audio_groups(&s, frames, argv[2]);
      if (!ok)
        SDL_SetError("Ses grubu adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (i18n_ui_test && ok) {
      ok = studio_check_i18n_ui(&s, frames);
      if (!ok)
        SDL_SetError("Dil/arayüz adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (map_perf_test && ok) {
      ok = studio_check_map_perf(&s, frames);
      if (!ok)
        SDL_SetError("Harita ölçüm adımı %d başarısız", frames);
      if (++frames == 3)
        break;
    }
    if (export_game_test && ok) {
      ok = studio_check_export_game(&s, frames, argv + 2);
      if (!ok)
        SDL_SetError("Oyun paketleme adımı %d başarısız", frames);
      if (++frames == 5)
        break;
    }
    if (tree_search_test && ok) {
      ok = studio_check_tree_search(&s, frames);
      if (!ok)
        SDL_SetError("Ağaç arama adımı %d başarısız", frames);
      if (++frames == 6)
        break;
    }
    if (multi_scene_test && ok) {
      const int lim = multi_scene_reopen ? 2 : 16;
      ok = studio_check_multi_scene(&s, frames, argv + 2, multi_scene_reopen);
      if (!ok)
        SDL_SetError("Çoklu sahne adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (asset_search_test && ok) {
      ok = studio_check_asset_search(&s, frames, argv + 2);
      if (!ok)
        SDL_SetError("Varlık arama adımı %d başarısız", frames);
      if (++frames == 4)
        break;
    }
    if (duplicate_test && ok) {
      const int lim = duplicate_reopen ? 1 : 6;
      ok = studio_check_duplicate(&s, frames, argv + 2, duplicate_reopen);
      if (!ok)
        SDL_SetError("Çoğaltma adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (reorder_test && ok) {
      const int lim = reorder_reopen ? 1 : 6;
      ok = studio_check_reorder(&s, frames, argv + 2, reorder_reopen);
      if (!ok)
        SDL_SetError("Sıralama adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (quick_keys_test && ok) {
      const int lim = quick_keys_reopen ? 4 : 11;
      ok = studio_check_quick_keys(&s, frames, argv + 2, quick_keys_reopen);
      if (!ok)
        SDL_SetError("Kısayol adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (rebind_test && ok) {
      const int lim = rebind_reopen ? 1 : 7;
      ok = studio_check_rebind(&s, frames, argv + 2, rebind_reopen);
      if (!ok)
        SDL_SetError("Yeniden bağlama adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (multi_ops_test && ok) {
      const int lim = multi_ops_reopen ? 1 : 16;
      ok = studio_check_multi_ops(&s, frames, argv + 2, multi_ops_reopen);
      if (!ok)
        SDL_SetError("Çoklu işlem adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (marquee_align_test && ok) {
      const int lim = marquee_align_reopen ? 1 : 18;
      ok = studio_check_marquee_align(&s, frames, argv + 2,
                                      marquee_align_reopen);
      if (!ok)
        SDL_SetError("Kutu/hizalama adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (lock_node_test && ok) {
      const int lim = lock_node_reopen ? 2 : 12;
      ok = studio_check_lock_node(&s, frames, argv + 2, lock_node_reopen);
      if (!ok)
        SDL_SetError("Kilitleme adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (perf_hud_test && ok) {
      ok = studio_check_perf_hud(&s, frames);
      if (!ok)
        SDL_SetError("Performans HUD adımı %d başarısız", frames);
      if (++frames == 6)
        break;
    }
    if (rule_trace_ui_test && ok) {
      ok = studio_check_rule_trace_ui(&s, frames);
      if (!ok)
        SDL_SetError("Kural izleyici adımı %d başarısız", frames);
      if (++frames == 8)
        break;
    }
    if (prefab_ui_test && ok) {
      const int lim = prefab_ui_reopen ? 14 : 15;
      ok = studio_check_prefab_ui(&s, frames, argv + 2, prefab_ui_reopen);
      if (!ok)
        SDL_SetError("Prefab arayüz adımı %d başarısız", frames);
      if (++frames == lim)
        break;
    }
    if (overlap_pick_test && ok) {
      ok = studio_check_overlap_pick(&s, frames);
      if (!ok)
        SDL_SetError("Üst üste seçim adımı %d başarısız", frames);
      if (++frames == 10)
        break;
    }
    if (grid_step_test && ok) {
      ok = studio_check_grid_step(&s, frames);
      if (!ok)
        SDL_SetError("Izgara adımı %d başarısız", frames);
      if (++frames == 9)
        break;
    }
    if (shell_test && ok) {
      ok = studio_check_shell(&s, frames, shell_compact);
      if (!ok)
        SDL_SetError("Kabuk adımı %d başarısız (%s)", frames,
                     shell_compact ? "kompakt" : "normal");
      if (++frames == 24)
        break;
    }
    if (theme_test && ok) {
      ok = studio_check_theme(&s, frames, theme_compact);
      if (!ok)
        SDL_SetError("Tema adımı %d başarısız (%s)", frames,
                     theme_compact ? "kompakt" : "normal");
      if (++frames == 17)
        break;
    }
    if (drawer_test && ok) {
      char *dargs[6] = {argv[2],
                        argv[3],
                        argv[4],
                        argc == 8 ? argv[5] : NULL,
                        argc == 8 ? argv[6] : NULL,
                        argc == 8 ? argv[7] : NULL};
      ok = studio_check_drawer(&s, frames, drawer_compact, dargs);
      if (!ok)
        SDL_SetError("Content Drawer adımı %d başarısız (%s)", frames,
                     drawer_compact ? "kompakt" : "normal");
      if (++frames == 15)
        break;
    }
    if (panels160_test && ok) {
      char *pargs[5] = {argv[2], argv[3], argv[4], argv[5],
                        argc == 7 ? argv[6] : NULL};
      ok = studio_check_panels_160(&s, frames, panels160_compact, pargs);
      if (!ok)
        SDL_SetError("Panels 160 adımı %d başarısız (%s)", frames,
                     panels160_compact ? "kompakt" : "normal");
      if (++frames == 15)
        break;
    }
    if (ergonomy_test && ok) {
      char *eargs[2] = {argv[2], argc == 4 ? argv[3] : NULL};
      const int lim = ergonomy_reopen ? 1 : 38;
      ok = studio_check_ergonomy(&s, frames, ergonomy_compact, eargs,
                                 ergonomy_reopen);
      if (!ok)
        SDL_SetError("Ergonomi adımı %d başarısız (%s)", frames,
                     ergonomy_reopen    ? "yeniden aç"
                     : ergonomy_compact ? "kompakt"
                                        : "normal");
      if (++frames == lim)
        break;
    }
    if (gizmo_test && ok) {
      char *gargs[2] = {argv[2], argc == 4 ? argv[3] : NULL};
      const int lim = gizmo_reopen ? 1 : 39;
      ok = studio_check_gizmo(&s, frames, gizmo_compact, gargs, gizmo_reopen);
      if (!ok)
        SDL_SetError("Gizmo adımı %d başarısız (%s)", frames,
                     gizmo_reopen    ? "yeniden aç"
                     : gizmo_compact ? "kompakt"
                                     : "normal");
      if (++frames == lim)
        break;
    }
    if (za_test && ok) {
      char *zargs[5] = {argc > 2 ? argv[2] : NULL, argc > 3 ? argv[3] : NULL,
                        argc > 4 ? argv[4] : NULL, argc > 5 ? argv[5] : NULL,
                        argc > 6 ? argv[6] : NULL};
      ok = studio_check_zorder_align(&s, frames, za_compact, za_mode, zargs);
      if (!ok)
        SDL_SetError("ZOrder/Align adımı %d başarısız (mode=%d compact=%d)",
                     frames, za_mode, za_compact ? 1 : 0);
      if (++frames == za_limit)
        break;
    }
    if (delivery_test && ok) {
      char *dargs[7] = {argc > 2 ? argv[2] : NULL, argc > 3 ? argv[3] : NULL,
                        argc > 4 ? argv[4] : NULL, argc > 5 ? argv[5] : NULL,
                        argc > 6 ? argv[6] : NULL, argc > 7 ? argv[7] : NULL,
                        argc > 8 ? argv[8] : NULL};
      ok = studio_check_delivery(&s, frames, delivery_mode,
                                 delivery_build_compact, dargs);
      if (!ok)
        SDL_SetError("Teslim adımı %d başarısız (mode=%d compact=%d)", frames,
                     delivery_mode, delivery_build_compact ? 1 : 0);
      if (++frames == delivery_limit)
        break;
    }
    if (parity && ok) {
      if (frames == 2) {
        const MtRect v = s.layout.viewport;
        printf("PARITY_READY %d %d %d %d\n", (int)v.x, (int)v.y, (int)v.width,
               (int)v.height);
        fflush(stdout);
      }
      if (++frames >= 180)
        break;
    }
    if (test && ++frames >= 5)
      break;
    SDL_Delay(16);
  }
  if (ok && guard && frames < guard_steps)
    SDL_SetError("Koruma testi %d. adım beklenirken kapandı.", frames);
  if ((placement && frames < 9) || (inspect && frames < inspect_limit) ||
      (history && frames < 20) || (proj_flow && frames < 9) ||
      (proj_reopen && frames < 3) || (guard && frames < guard_steps) ||
      (preview_test && frames < 141) || (diag_test && frames < 8) ||
      (anim_test && frames < anim_limit) ||
      (sprite_anim_test && frames < sprite_anim_limit) ||
      (tiles_test && frames < (tiles_reload ? 3 : 12)) ||
      (fx_test && frames < fx_limit) || (rules_test && frames < rules_limit) ||
      (persist_test && frames < (persist_reload ? 4 : 5)) ||
      (nocode_test && frames < nocode_steps) ||
      (recovery_mode > 0 && frames < 3) || (perf_test && frames < 4) ||
      (layout_mode > 0 && frames < 4) || (a11y_test && frames < 9) ||
      (shelf_test && frames < 5) ||
      (multi_test && frames < (multi_reload ? 3 : 8)) ||
      (prefab_test && frames < (prefab_verify ? 3 : 5)) ||
      (layers_test && frames < 3) || (camera_test && frames < 3) ||
      (rule_dbg_test && frames < 3) || (audio_grp_test && frames < 3) ||
      (i18n_ui_test && frames < 3) || (map_perf_test && frames < 3) ||
      (export_game_test && frames < 5) || (tree_search_test && frames < 6) ||
      (multi_scene_test && frames < (multi_scene_reopen ? 2 : 16)) ||
      (asset_search_test && frames < 4) ||
      (duplicate_test && frames < (duplicate_reopen ? 1 : 6)) ||
      (reorder_test && frames < (reorder_reopen ? 1 : 6)) ||
      (quick_keys_test && frames < (quick_keys_reopen ? 4 : 11)) ||
      (rebind_test && frames < (rebind_reopen ? 1 : 7)) ||
      (multi_ops_test && frames < (multi_ops_reopen ? 1 : 16)) ||
      (marquee_align_test && frames < (marquee_align_reopen ? 1 : 18)) ||
      (lock_node_test && frames < (lock_node_reopen ? 2 : 12)) ||
      (perf_hud_test && frames < 6) || (rule_trace_ui_test && frames < 8) ||
      (prefab_ui_test && frames < (prefab_ui_reopen ? 5 : 12)) ||
      (shell_test && frames < 24) || (theme_test && frames < 17) ||
      (drawer_test && frames < 15) || (panels160_test && frames < 15) ||
      (ergonomy_test && frames < (ergonomy_reopen ? 1 : 38)) ||
      (gizmo_test && frames < (gizmo_reopen ? 1 : 39)) ||
      (za_test && frames < za_limit) ||
      (delivery_test && frames < delivery_limit) ||
      (frame_perf_test && frames < 1) || (test && frames < 5))
    ok = false;
  if (!ok)
    fprintf(stderr, "mathot-editor: %s\n", SDL_GetError());
  const uint64_t live_tex_before_unload =
      frame_perf_test ? studio_count_live_textures(&s) : 0;
  mt_particles2_destroy(s.particles);
  studio_gizmo_reset(&s);
  studio_unload(&s);
  if (ok && frame_perf_test && !frame_perf_build)
    ok = studio_log_frame_perf_lifetime(s.renderer, live_tex_before_unload);
  mt_editor_app_shutdown(&s.app);
  free_cursors(&s);
  mt_renderer_destroy(s.renderer);
  mt_window_destroy(window);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
