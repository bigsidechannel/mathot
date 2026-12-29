#include "editor_internal.h"
#include <math.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool studio_refresh_scenes(Studio *s);

MtEditorNode *editor_selection(Studio *s) {
  return s->app.selected < s->app.scene.count
             ? &s->app.scene.nodes[s->app.selected]
             : NULL;
}

void editor_frame_scene(Studio *s) {
  MtRect v = s->layout.viewport;
  s->home_zoom = fminf(v.width / 16, v.height / 9);
  s->app.camera = (MtCamera2){.zoom = s->home_zoom};
}

void editor_frame_selection(Studio *s) {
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
    editor_frame_scene(s);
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

static bool load_scene_links(Studio *s, const char *path, bool reset_last) {
  StudioPrefabRef *old = s->prefab_refs;
  size_t cap = s->prefab_refs_capacity;
  int count = s->prefab_ref_count;
  s->prefab_refs = NULL;
  s->prefab_refs_capacity = 0;
  if (!studio_reserve_prefabs(s, 3) || studio_prefab_refs_load(s, path) < 0 ||
      studio_layers_load(s, path) < 0) {
    SDL_free(s->prefab_refs);
    s->prefab_refs = old;
    s->prefab_refs_capacity = cap;
    s->prefab_ref_count = count;
    return false;
  }
  SDL_free(old);
  if (reset_last)
    s->edit->last_prefab_path[0] = 0;
  if (s->prefab_ref_count)
    SDL_strlcpy(s->edit->last_prefab_path,
                s->prefab_refs[s->prefab_ref_count - 1].prefab_path,
                sizeof s->edit->last_prefab_path);
  return true;
}

void editor_mark_prefab_override(Studio *s, uint64_t node_id, unsigned mask) {
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == node_id)
      s->prefab_refs[i].override_mask |= mask;
  }
}

static void mark_clean(Studio *s) { s->edit->saved_hash = studio_edit_hash(s); }

bool editor_initial_scene(Studio *s) {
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
  studio_physics_bank_clear(&s->physics_bank);
  studio_timeline_bank_clear(&s->timeline_bank);
  SDL_memset(&s->anim_events, 0, sizeof(s->anim_events));
  studio_lighting_clear(&s->lighting);
  studio_input_map_defaults(&s->input_map);
  studio_game_ui_clear(&s->game_ui);
  studio_audio_stop_all(s);
  studio_audio_mixer_clear(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);
  studio_particles_clear(&s->particle_bank);
  studio_fsm_clear(&s->fsm_bank);
  studio_ai_bank_clear(&s->ai_bank);
  studio_timers_init(&s->timer_bank);
  studio_anim_runtime_stop(s);
  studio_timeline_runtime_stop(s);
  s->tl_playing = false;
  s->tl_playhead_ms = 0;
  s->tl_selected_key = -1;
  s->selected_light = -1;
  s->selected_emitter = 0;
  s->selected_ui_widget = 0;
  s->rebind_action_idx = -1;
  s->active_layer_filter = -1;
  s->anim_preview_node_id = 0;
  s->selected_asset = -1;
  editor_frame_scene(s);
  mark_clean(s);
  studio_sys_hist_reset(s);
  studio_status(
      s, "Sample scene  ·  Drag objects or drop sprites from Content Drawer.");
  return mt_editor_history_push(a->history, &a->scene, 0) == MT_SUCCESS;
}

void editor_record(Studio *s) {
  studio_sys_hist_push(s);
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

bool editor_ends_with_mtproj(const char *path) {
  const size_t n = SDL_strlen(path);
  return n >= 7 && SDL_strcasecmp(path + n - 7, ".mtproj") == 0;
}

static bool resolve_project_dir(const char *input, char *out_dir, size_t cap) {
  if (!input || !input[0])
    return false;
  SDL_PathInfo info;
  if (editor_ends_with_mtproj(input)) {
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

typedef struct {
  StudioAnimBank anim;
  StudioPhysicsBank phys;
  StudioTimelineBank tl;
  StudioAnimEventTrack anim_events;
  StudioLightingState light;
  StudioInputMap input_map;
  StudioGameUiBank game_ui;
  StudioAudioMixer audio_mixer;
  StudioCamera2D camera2d;
  StudioParticleBank particle_bank;
  StudioFsmBank fsm_bank;
  StudioAiBank ai_bank;
} SceneBanks;

static void free_bank_ptr(SceneBanks *bank) {
  if (!bank)
    return;
  studio_anim_bank_free(&bank->anim);
  studio_physics_bank_free(&bank->phys);
  studio_timeline_bank_free(&bank->tl);
  studio_lighting_free(&bank->light);
  studio_input_map_free(&bank->input_map);
  studio_game_ui_free(&bank->game_ui);
  studio_audio_mixer_free(&bank->audio_mixer);
  studio_particles_free(&bank->particle_bank);
  studio_fsm_free(&bank->fsm_bank);
  SDL_free(bank);
}

static void apply_settings(Studio *s, const MtEditorTimeline *timeline,
                           SceneBanks *banks, SceneEffects fx) {
  studio_audio_stop_all(s);
  s->timeline = *timeline;
  if (banks) {
    studio_anim_bank_move(&s->anim_bank, &banks->anim);
    studio_physics_bank_move(&s->physics_bank, &banks->phys);
    studio_timeline_bank_move(&s->timeline_bank, &banks->tl);
    s->anim_events = banks->anim_events;
    studio_lighting_move(&s->lighting, &banks->light);
    studio_input_map_move(&s->input_map, &banks->input_map);
    studio_game_ui_move(&s->game_ui, &banks->game_ui);
    studio_audio_mixer_move(&s->audio_mixer, &banks->audio_mixer);
    s->camera2d = banks->camera2d;
    studio_particles_free(&s->particle_bank);
    s->particle_bank = banks->particle_bank;
    SDL_memset(&banks->particle_bank, 0, sizeof(banks->particle_bank));
    studio_fsm_free(&s->fsm_bank);
    s->fsm_bank = banks->fsm_bank;
    SDL_memset(&banks->fsm_bank, 0, sizeof(banks->fsm_bank));
    s->ai_bank = banks->ai_bank;
    studio_ai_bank_clear(&banks->ai_bank);
  } else {
    studio_anim_bank_clear(&s->anim_bank);
    studio_physics_bank_clear(&s->physics_bank);
    studio_timeline_bank_clear(&s->timeline_bank);
    SDL_memset(&s->anim_events, 0, sizeof(s->anim_events));
    studio_lighting_clear(&s->lighting);
    studio_input_map_defaults(&s->input_map);
    studio_game_ui_clear(&s->game_ui);
    studio_audio_stop_all(s);
    studio_audio_mixer_clear(&s->audio_mixer);
    studio_camera2d_init(&s->camera2d);
    studio_particles_clear(&s->particle_bank);
    studio_fsm_clear(&s->fsm_bank);
    studio_ai_bank_clear(&s->ai_bank);
  }
  studio_anim_runtime_stop(s);
  studio_timeline_runtime_stop(s);
  s->anim_preview_node_id = 0;
  s->fx = fx;
  s->anim_selected = 0;
  s->anim_playing = false;
  s->anim_state = (MtAnimState){0};
  s->tl_playing = false;
  s->tl_playhead_ms = 0;
  s->tl_selected_key = -1;
  s->selected_light = s->lighting.count > 0 ? 0 : -1;
  mt_particles2_clear(s->particles);
}

static bool load_settings(Studio *s, const char *path,
                          MtEditorTimeline *timeline, SceneBanks *banks,
                          SceneEffects *fx) {
  *timeline = (MtEditorTimeline){0};
  studio_anim_bank_clear(&banks->anim);
  studio_physics_bank_clear(&banks->phys);
  studio_timeline_bank_clear(&banks->tl);
  studio_lighting_clear(&banks->light);
  studio_input_map_defaults(&banks->input_map);
  studio_game_ui_init(&banks->game_ui);
  studio_audio_mixer_init(&banks->audio_mixer);
  studio_camera2d_init(&banks->camera2d);
  studio_particles_init(&banks->particle_bank, 256);
  studio_fsm_init(&banks->fsm_bank);
  studio_ai_bank_init(&banks->ai_bank);
  *fx = studio_default_effects;
  if (studio_anim_bank_load(timeline, &banks->anim, path) < 0) {
    studio_status(s, "Failed to read animation file. Existing work kept.");
    return false;
  }
  if (studio_physics_bank_load(&banks->phys, path) < 0) {
    studio_status(s, "Failed to read physics file. Existing work kept.");
    return false;
  }
  if (studio_timeline_load_full(&banks->tl, &banks->anim_events, path) < 0) {
    studio_status(s, "Failed to read timeline file. Existing work kept.");
    return false;
  }
  if (studio_lighting_load(&banks->light, path) < 0) {
    studio_status(s, "Failed to read lighting file. Existing work kept.");
    return false;
  }
  if (studio_input_map_load(&banks->input_map, path) < 0) {
    studio_status(s, "Failed to read input actions file. Existing work kept.");
    return false;
  }
  if (studio_game_ui_load(&banks->game_ui, path) < 0) {
    studio_status(s, "Failed to read game UI file. Existing work kept.");
    return false;
  }
  if (studio_audio_mixer_load(&banks->audio_mixer, path) < 0) {
    studio_status(s, "Failed to read audio mixer file. Existing work kept.");
    return false;
  }
  if (studio_camera2d_load(&banks->camera2d, path) < 0) {
    studio_status(s, "Failed to read 2D camera file. Existing work kept.");
    return false;
  }
  if (studio_particles_load(&banks->particle_bank, path) < 0) {
    studio_status(s, "Failed to read particles file. Existing work kept.");
    return false;
  }
  if (studio_fsm_load(&banks->fsm_bank, path) < 0) {
    studio_status(s, "Failed to read FSM file. Existing work kept.");
    return false;
  }
  if (studio_ai_bank_load(&banks->ai_bank, path) < 0) {
    studio_status(s, "Failed to read AI file. Existing work kept.");
    return false;
  }
  if (studio_fx_load(fx, path) < 0) {
    studio_status(s, "Failed to read effects file. Existing work kept.");
    return false;
  }
  return true;
}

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
  s->edit->tile_hist_count = 0;
  s->edit->tile_hist_cursor = 0;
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
  s->edit->rule_hist_count = 0;
  s->layer_count = 0;
  s->locked_count = 0;
  s->tree_collapsed_count = 0;
  s->inspector_scroll = 0.0f;
  s->asset_folder[0] = '\0';
  s->edit->folder_scroll = 0;
  s->anim_scroll = 0;
  s->prefab_ref_count = s->node_meta_count = 0;
  s->edit->last_prefab_path[0] = 0;
  studio_refresh_scenes(s);
  studio_reload_assets(s);
  editor_frame_scene(s);
  mark_clean(s);
  studio_sys_hist_reset(s);
  s->edit->has_recovery = false;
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
  if (SDL_strlen(s->project_dir) + len + sizeof("/scenes/") >
          sizeof s->scene_path ||
      len + sizeof("scenes/") > MT_SCENE_ASSET_PATH_MAX ||
      !studio_reserve_scenes(s, (size_t)s->edit->project_scene_count + 1))
    return SDL_ENUM_FAILURE;
  SDL_strlcpy(s->edit->scenes[s->edit->project_scene_count++], fname,
              MT_SCENE_ASSET_PATH_MAX);
  return SDL_ENUM_CONTINUE;
}

static int compare_scene_names(const void *lhs, const void *rhs) {
  return SDL_strcmp(lhs, rhs);
}

static bool studio_refresh_scenes(Studio *s) {
  s->edit->project_scene_count = 0;
  s->edit->scene_index = -1;
  if (!s->has_project || !s->project_dir[0])
    return false;
  char scenes_dir[1100];
  SDL_snprintf(scenes_dir, sizeof scenes_dir, "%s/scenes", s->project_dir);
  if (!SDL_EnumerateDirectory(scenes_dir, collect_scene_cb, s)) {
    s->edit->project_scene_count = 0;
    studio_status(s, "Could not read the complete scene list.");
    return false;
  }
  if (s->edit->project_scene_count > 1)
    qsort(s->edit->scenes, (size_t)s->edit->project_scene_count,
          sizeof *s->edit->scenes, compare_scene_names);
  const char *cur = SDL_strrchr(s->scene_path, '/');
  cur = cur ? cur + 1 : s->scene_path;
  for (int i = 0; i < s->edit->project_scene_count; ++i)
    if (SDL_strcmp(s->edit->scenes[i], cur) == 0)
      s->edit->scene_index = i;
  return true;
}

typedef struct {
  const char *target;
  const char *new_start;
  bool switch_scene;
  bool leftovers;
} SceneDeletion;

/* Silme sırasında yeni bağlantıları etkin sahneden ayrı tut. Dosyalar
 * korunamazsa veya açık sahne değişmeyecekse yalnız geçici dizileri bırak. */
static bool delete_after_validation(Studio *s, const char *fallback,
                                    SceneDeletion *deletion) {
  Studio *links = SDL_calloc(1, sizeof *links);
  if (!links) {
    studio_status(s, "Not enough memory to check the next scene.");
    return false;
  }
  bool ok = studio_reserve_prefabs(links, 3) &&
            studio_prefab_refs_load(links, fallback) >= 0 &&
            studio_layers_load(links, fallback) >= 0;
  if (!ok) {
    studio_status(s, "Invalid prefab or layer data. Scene kept.");
  } else {
    const StudioSaveStatus result = studio_delete_bundle(
        s, deletion->target, deletion->new_start, &deletion->leftovers);
    ok = result == STUDIO_SAVE_OK;
    if (!ok)
      studio_status(s, result == STUDIO_SAVE_ROLLBACK_FAILED
                           ? "Delete rollback incomplete. Check .bak files."
                           : "Cannot delete scene. Previous files kept.");
  }
  if (ok && deletion->switch_scene) {
    SDL_free(s->prefab_refs);
    SDL_free(s->layers);
    SDL_free(s->node_meta);
    SDL_free(s->locked_ids);
    s->prefab_refs = links->prefab_refs;
    s->prefab_refs_capacity = links->prefab_refs_capacity;
    s->prefab_ref_count = links->prefab_ref_count;
    s->layers = links->layers;
    s->layers_capacity = links->layers_capacity;
    s->layer_count = links->layer_count;
    s->node_meta = links->node_meta;
    s->node_meta_capacity = links->node_meta_capacity;
    s->node_meta_count = links->node_meta_count;
    s->locked_ids = links->locked_ids;
    s->locked_ids_capacity = links->locked_ids_capacity;
    s->locked_count = links->locked_count;
    if (s->prefab_ref_count)
      SDL_strlcpy(s->edit->last_prefab_path,
                  s->prefab_refs[s->prefab_ref_count - 1].prefab_path,
                  sizeof s->edit->last_prefab_path);
  } else {
    SDL_free(links->prefab_refs);
    SDL_free(links->layers);
    SDL_free(links->node_meta);
    SDL_free(links->locked_ids);
  }
  SDL_free(links);
  return ok;
}

static bool load_project_scene(Studio *s, const char *scene_full,
                               SceneDeletion *deletion) {
  if (!s || !s->has_project || !scene_full || !scene_full[0] || s->app.playing)
    return false;
  MtEditorScene loaded = {0};
  mt_editor_scene_init(&loaded);
  if (mt_editor_scene_load(scene_full, &loaded) != MT_SUCCESS) {
    mt_editor_scene_free(&loaded);
    studio_status(s, "Missing or corrupt scene file. Existing work kept.");
    return false;
  }
  MtEditorTimeline timeline;
  SceneBanks *bank = (SceneBanks *)SDL_calloc(1, sizeof(*bank));
  SceneEffects fx;
  if (!bank || !load_settings(s, scene_full, &timeline, bank, &fx)) {
    free_bank_ptr(bank);
    mt_editor_scene_free(&loaded);
    return false;
  }
  TileSnap next_tiles = {0};
  if (studio_tiles_load(&next_tiles, scene_full) < 0) {
    free_bank_ptr(bank);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Unsupported or corrupt tile file. Existing work kept.");
    return false;
  }
  StudioRule next_rules[STUDIO_RULES_MAX] = {0};
  int next_rule_count = 0;
  if (studio_rules_load(next_rules, STUDIO_RULES_MAX, scene_full,
                        &next_rule_count) < 0) {
    free_bank_ptr(bank);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Unsupported or corrupt rules file. Existing work kept.");
    return false;
  }
  MtEditorHistory *hist = NULL;
  if (mt_editor_history_create(64, &hist) != MT_SUCCESS ||
      mt_editor_history_push(hist, &loaded, 0) != MT_SUCCESS) {
    free_bank_ptr(bank);
    mt_editor_history_destroy(hist);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Failed to initialize history. Existing work kept.");
    return false;
  }
  const bool ok = deletion ? delete_after_validation(s, scene_full, deletion)
                           : load_scene_links(s, scene_full, false);
  if (!ok || (deletion && !deletion->switch_scene)) {
    free_bank_ptr(bank);
    mt_editor_history_destroy(hist);
    mt_editor_scene_free(&loaded);
    if (!deletion)
      studio_status(s,
                    "Failed to load prefab or layer data. Existing work kept.");
    return ok;
  }
  MtEditorApp *a = &s->app;
  studio_gizmo_cancel(s, false);
  mt_editor_scene_free(&a->scene);
  a->scene = loaded;
  mt_editor_history_destroy(a->history);
  a->history = hist;
  s->tiles = next_tiles;
  s->edit->tile_hist_count = 0;
  s->edit->tile_hist_cursor = 0;
  studio_tiles_sync(s);
  s->studio_rule_count = next_rule_count;
  s->edit->rule_hist_count = 0;
  for (int i = 0; i < next_rule_count; ++i)
    s->studio_rules[i] = next_rules[i];
  apply_settings(s, &timeline, bank, fx);
  free_bank_ptr(bank);
  uint64_t max_id = 0;
  for (size_t i = 0; i < a->scene.count; ++i)
    if (a->scene.nodes[i].id > max_id)
      max_id = a->scene.nodes[i].id;
  a->next_id = max_id == UINT64_MAX ? 1 : max_id + 1;
  studio_restore_selection(s, scene_full);
  s->box_selecting = false;
  s->box_additive = false;
  a->dragging = false;
  s->row = 0;
  s->tree_collapsed_count = 0;
  s->inspector_scroll = 0.0f;
  s->editing = false;
  s->picking_parent = false;
  SDL_strlcpy(s->scene_path, scene_full, sizeof(s->scene_path));
  studio_refresh_scenes(s);
  editor_frame_scene(s);
  mark_clean(s);
  studio_sys_hist_reset(s);
  s->edit->has_recovery = studio_autosave_exists(scene_full);
  update_title(s);
  studio_status(s, s->edit->has_recovery
                       ? "Scene opened. Autosave recovery available."
                       : "Scene opened.");
  return true;
}

static bool open_project_scene(Studio *s, const char *scene_full) {
  return load_project_scene(s, scene_full, NULL);
}

bool editor_create_project_scene(Studio *s) {
  if (!s || !s->has_project || s->app.playing)
    return false;
  char candidate[sizeof s->scene_path];
  bool found = false;
  for (int n = 2; n < INT_MAX; ++n) {
    const int length =
        SDL_snprintf(candidate, sizeof(candidate), "%s/scenes/scene%d.mtscene",
                     s->project_dir, n);
    if (length < 0 || length >= (int)sizeof candidate)
      break;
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

bool editor_open_project_scene_index(Studio *s, int index) {
  if (!s || !s->has_project || s->app.playing)
    return false;
  if (!studio_refresh_scenes(s) || index < 0 ||
      index >= s->edit->project_scene_count)
    return false;
  char full[sizeof s->scene_path];
  if (SDL_snprintf(full, sizeof(full), "%s/scenes/%s", s->project_dir,
                   s->edit->scenes[index]) >= (int)sizeof full)
    return false;
  return open_project_scene(s, full);
}

bool editor_open_project_scene_name(Studio *s, const char *scene_name) {
  if (!s || !s->has_project || s->app.playing || !scene_name || !scene_name[0])
    return false;
  const char *base = scene_name;
  if (SDL_strncmp(base, "scenes/", 7) == 0)
    base += 7;
  if (!studio_refresh_scenes(s))
    return false;
  for (int i = 0; i < s->edit->project_scene_count; ++i) {
    if (SDL_strcmp(s->edit->scenes[i], base) == 0)
      return editor_open_project_scene_index(s, i);
  }
  return false;
}

bool editor_switch_next_scene(Studio *s) {
  if (!s || !s->has_project || s->app.playing)
    return false;
  if (!studio_refresh_scenes(s) || s->edit->project_scene_count < 2)
    return false;
  const int next = (s->edit->scene_index + 1) % s->edit->project_scene_count;
  return editor_open_project_scene_index(s, next);
}

bool editor_duplicate_project_scene(Studio *s) {
  if (!s || !s->has_project || s->app.playing || !s->scene_path[0])
    return false;
  char candidate[sizeof s->scene_path];
  bool found = false;
  for (int n = 2; n < INT_MAX; ++n) {
    const int length =
        SDL_snprintf(candidate, sizeof(candidate), "%s/scenes/scene%d.mtscene",
                     s->project_dir, n);
    if (length < 0 || length >= (int)sizeof candidate)
      break;
    if (!SDL_GetPathInfo(candidate, NULL)) {
      found = true;
      break;
    }
  }
  if (!found) {
    studio_status(s, "Could not generate a duplicate scene name.");
    return false;
  }
  if (studio_save_bundle(s, candidate) != STUDIO_SAVE_OK) {
    /* Kayıt kendi geçicilerini temizler. Önceden var olan ekleri silme. */
    studio_status(s, "Failed to duplicate scene. Existing work kept.");
    return false;
  }
  if (!open_project_scene(s, candidate)) {
    studio_status(s, "Failed to open duplicated scene.");
    return false;
  }
  studio_status(s, "Scene duplicated.");
  return true;
}

bool editor_set_start_scene(Studio *s, const char *scene_name) {
  if (!s || !s->has_project || !s->project_dir[0] || s->app.playing)
    return false;
  char rel[MT_PROJECT_SCENE_MAX];
  if (scene_name && scene_name[0]) {
    if (SDL_strncmp(scene_name, "scenes/", 7) == 0) {
      if (SDL_strlcpy(rel, scene_name, sizeof rel) >= sizeof rel)
        return false;
    } else if (SDL_snprintf(rel, sizeof rel, "scenes/%s", scene_name) >=
               (int)sizeof rel) {
      return false;
    }
  } else {
    const char *cur = SDL_strrchr(s->scene_path, '/');
    cur = cur ? cur + 1 : s->scene_path;
    if (!cur[0] ||
        SDL_snprintf(rel, sizeof rel, "scenes/%s", cur) >= (int)sizeof rel)
      return false;
  }
  char full[1100];
  if (SDL_snprintf(full, sizeof full, "%s/%s", s->project_dir, rel) >=
          (int)sizeof full ||
      !SDL_GetPathInfo(full, NULL)) {
    studio_status(s, "Start scene file does not exist.");
    return false;
  }
  MtEditorProject updated = {0};
  if (mt_editor_project_set_main_scene(s->project_dir, rel, &updated) !=
      MT_SUCCESS) {
    studio_status(s, "Failed to update start scene in project.mtproj.");
    return false;
  }
  s->project = updated;
  char msg[160];
  SDL_snprintf(msg, sizeof msg, "Start scene set to %s.", rel);
  studio_status(s, msg);
  return true;
}

/* Oyuncunun seçtiği yolu karşılaştır. Aynı adlı proje kökü dosyası
 * kısa sahne adından önce gelebilir. Çözümleyici ".." kabul etmez. */
static bool rule_targets_scene(const Studio *s, const char *payload,
                               const char *target_rel) {
  char resolved[sizeof s->scene_path];
  if (!studio_resolve_scene_path(s, payload, resolved, sizeof resolved))
    return false;
  char *rel = resolved + SDL_strlen(s->project_dir) + 1;
#ifdef _WIN32
  for (char *c = rel; *c; ++c)
    if (*c == '\\')
      *c = '/';
#endif
  char *dst = rel;
  for (const char *src = rel; *src;) {
    if (*src == '/') {
      ++src;
      continue;
    }
    if (src[0] == '.' && src[1] == '/') {
      src += 2;
      continue;
    }
    if (dst != rel)
      *dst++ = '/';
    while (*src && *src != '/')
      *dst++ = *src++;
  }
  *dst = 0;
#ifdef _WIN32
  return SDL_strcasecmp(rel, target_rel) == 0;
#else
  return SDL_strcmp(rel, target_rel) == 0;
#endif
}

static bool can_remove_scene_target(Studio *s, int index,
                                    const char *target_rel) {
  StudioRule rules[STUDIO_RULES_MAX];
  char msg[sizeof s->app.status];
  for (int i = 0; i < s->edit->project_scene_count; ++i) {
    if (i == index)
      continue;
    const char *name = s->edit->scenes[i];
    char path[sizeof s->scene_path];
    const int n =
        SDL_snprintf(path, sizeof path, "%s/scenes/%s", s->project_dir, name);
    int count = 0;
    if (n < 0 || (size_t)n >= sizeof path ||
        studio_rules_load(rules, STUDIO_RULES_MAX, path, &count) < 0) {
      SDL_snprintf(msg, sizeof msg, "Delete blocked: check rules in %s", name);
      studio_status(s, msg);
      return false;
    }
    for (int j = 0; j < count; ++j) {
      if (rules[j].effect == SR_ACT_SWITCH_SCENE &&
          rule_targets_scene(s, rules[j].payload, target_rel)) {
        SDL_snprintf(msg, sizeof msg, "Delete blocked: change rule #%d in %s",
                     j + 1, name);
        studio_status(s, msg);
        return false;
      }
    }
  }
  return true;
}

bool editor_delete_project_scene(Studio *s, int index) {
  if (!s || !s->has_project || s->app.playing)
    return false;
  if (!studio_refresh_scenes(s) || s->edit->project_scene_count < 2) {
    studio_status(s, "Cannot delete the only scene in the project.");
    return false;
  }
  if (index < 0)
    index = s->edit->scene_index;
  if (index < 0 || index >= s->edit->project_scene_count)
    return false;
  char target_name[MT_SCENE_ASSET_PATH_MAX];
  SDL_strlcpy(target_name, s->edit->scenes[index], sizeof target_name);
  char target_full[sizeof s->scene_path];
  if (SDL_snprintf(target_full, sizeof target_full, "%s/scenes/%s",
                   s->project_dir, target_name) >= (int)sizeof target_full)
    return false;
  const int fallback_idx = index == 0 ? 1 : 0;
  char fallback_rel[MT_PROJECT_SCENE_MAX], fallback_full[sizeof s->scene_path];
  if (SDL_snprintf(fallback_rel, sizeof fallback_rel, "scenes/%s",
                   s->edit->scenes[fallback_idx]) >= (int)sizeof fallback_rel ||
      SDL_snprintf(fallback_full, sizeof fallback_full, "%s/%s", s->project_dir,
                   fallback_rel) >= (int)sizeof fallback_full)
    return false;
  MtEditorProject current;
  if (mt_editor_project_open(s->project_dir, &current) != MT_SUCCESS ||
      SDL_strcmp(current.main_scene, s->project.main_scene)) {
    studio_status(s, "Project changed or unreadable. Reopen before deleting.");
    return false;
  }
  char target_rel[MT_PROJECT_SCENE_MAX];
  if (SDL_snprintf(target_rel, sizeof target_rel, "scenes/%s", target_name) >=
      (int)sizeof target_rel)
    return false;
  if (!can_remove_scene_target(s, index, target_rel))
    return false;
  SceneDeletion deletion = {
      .target = target_full,
      .new_start =
          SDL_strcmp(current.main_scene, target_rel) == 0 ? fallback_rel : NULL,
      .switch_scene = index == s->edit->scene_index};
  if (!load_project_scene(s, fallback_full, &deletion))
    return false;
  if (!deletion.switch_scene)
    (void)studio_refresh_scenes(s);
  studio_status(s, deletion.leftovers
                       ? "Scene deleted. Check remaining .bak files."
                       : "Scene deleted.");
  return true;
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
  SceneBanks *bank = (SceneBanks *)SDL_calloc(1, sizeof(*bank));
  SceneEffects fx;
  if (!bank || !load_settings(s, scene_full, &timeline, bank, &fx)) {
    free_bank_ptr(bank);
    mt_editor_scene_free(&loaded);
    return false;
  }
  TileSnap next_tiles = {0};
  if (studio_tiles_load(&next_tiles, scene_full) < 0) {
    free_bank_ptr(bank);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Unsupported or corrupt tile file. Existing work kept.");
    return false;
  }
  StudioRule next_rules[STUDIO_RULES_MAX] = {0};
  int next_rule_count = 0;
  if (studio_rules_load(next_rules, STUDIO_RULES_MAX, scene_full,
                        &next_rule_count) < 0) {
    free_bank_ptr(bank);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Unsupported or corrupt rules file. Existing work kept.");
    return false;
  }
  MtEditorHistory *hist = NULL;
  if (mt_editor_history_create(64, &hist) != MT_SUCCESS ||
      mt_editor_history_push(hist, &loaded, 0) != MT_SUCCESS) {
    free_bank_ptr(bank);
    mt_editor_history_destroy(hist);
    mt_editor_scene_free(&loaded);
    studio_status(s, "Failed to initialize history. Existing work kept.");
    return false;
  }
  if (!load_scene_links(s, scene_full, true)) {
    free_bank_ptr(bank);
    mt_editor_history_destroy(hist);
    mt_editor_scene_free(&loaded);
    studio_status(s,
                  "Failed to load prefab or layer data. Existing work kept.");
    return false;
  }
  MtEditorApp *a = &s->app;
  studio_gizmo_cancel(s, false);
  mt_editor_scene_free(&a->scene);
  a->scene = loaded;
  mt_editor_history_destroy(a->history);
  a->history = hist;
  s->tiles = next_tiles;
  s->edit->tile_hist_count = 0;
  s->edit->tile_hist_cursor = 0;
  studio_tiles_sync(s);
  s->studio_rule_count = next_rule_count;
  for (int i = 0; i < next_rule_count; ++i)
    s->studio_rules[i] = next_rules[i];
  apply_settings(s, &timeline, bank, fx);
  free_bank_ptr(bank);
  uint64_t max_id = 0;
  for (size_t i = 0; i < a->scene.count; ++i)
    if (a->scene.nodes[i].id > max_id)
      max_id = a->scene.nodes[i].id;
  a->next_id = max_id == UINT64_MAX ? 1 : max_id + 1;
  studio_restore_selection(s, scene_full);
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
  s->edit->rule_hist_count = 0;
  s->tree_collapsed_count = 0;
  s->inspector_scroll = 0.0f;
  s->asset_folder[0] = '\0';
  s->edit->folder_scroll = 0;
  s->anim_scroll = 0;
  studio_refresh_scenes(s);
  studio_reload_assets(s);
  editor_frame_scene(s);
  mark_clean(s);
  studio_sys_hist_reset(s);
  s->edit->has_recovery = studio_autosave_exists(scene_full);
  update_title(s);
  studio_status(s, s->edit->has_recovery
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
    blocked[i] = (s->tiles.col[i] != 0 || s->app.tiles[i] == 2) ? 1U : 0U;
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
  mark_clean(s);
  if (s->has_project)
    studio_autosave_discard(s);
  studio_status(s, s->has_project ? "Project scene saved." : "Scene saved.");
  return true;
}

bool editor_load_current(Studio *s) {
  if (s->app.playing)
    return false;
  studio_gizmo_cancel(s, false);
  if (s->has_project)
    return open_project_scene(s, s->scene_path);
  MtEditorTimeline timeline;
  SceneBanks *bank = (SceneBanks *)SDL_calloc(1, sizeof(*bank));
  SceneEffects fx;
  if (!bank || !load_settings(s, s->app.save_path, &timeline, bank, &fx)) {
    free_bank_ptr(bank);
    return false;
  }
  TileSnap next_tiles = {0};
  if (studio_tiles_load(&next_tiles, s->app.save_path) < 0) {
    free_bank_ptr(bank);
    studio_status(s, "Failed to read tile file. Existing work kept.");
    return false;
  }
  if (mt_editor_app_command(&s->app, MT_ECMD_LOAD_SCENE) != MT_SUCCESS) {
    free_bank_ptr(bank);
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
  free_bank_ptr(bank);
  s->tiles = next_tiles;
  s->edit->tile_hist_count = 0;
  s->edit->tile_hist_cursor = 0;
  studio_tiles_sync(s);
  (void)studio_rules_load(s->studio_rules, STUDIO_RULES_MAX, s->app.save_path,
                          &s->studio_rule_count);
  mark_clean(s);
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
