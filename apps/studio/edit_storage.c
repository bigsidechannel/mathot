#include "editor_internal.h"
#include "studio.h"
#include <limits.h>

/* Her başarılı büyütmede yeni alanı sıfırla. Hata halinde eski alanı koru. */
static void *grow(void *data, size_t *cap, size_t n, size_t stride) {
  if (n <= *cap)
    return data;
  if (n > INT_MAX || n > SIZE_MAX / stride)
    return NULL;
  size_t next = *cap ? *cap : 8;
  while (next < n)
    next *= 2;
  if (next > INT_MAX || next > SIZE_MAX / stride)
    next = n;
  unsigned char *out = SDL_realloc(data, next * stride);
  if (!out)
    return NULL;
  SDL_memset(out + *cap * stride, 0, (next - *cap) * stride);
  *cap = next;
  return out;
}

bool studio_reserve_layers(Studio *s, size_t count) {
  if (count <= s->layers_capacity)
    return true;
  void *next = grow(s->layers, &s->layers_capacity, count, sizeof *s->layers);
  if (!next)
    return false;
  s->layers = next;
  return true;
}

bool studio_reserve_prefabs(Studio *s, size_t count) {
  if (count <= s->prefab_refs_capacity)
    return true;
  void *next = grow(s->prefab_refs, &s->prefab_refs_capacity, count,
                    sizeof *s->prefab_refs);
  if (!next)
    return false;
  s->prefab_refs = next;
  return true;
}

bool studio_reserve_meta(Studio *s, size_t count) {
  if (count <= s->node_meta_capacity)
    return true;
  void *next =
      grow(s->node_meta, &s->node_meta_capacity, count, sizeof *s->node_meta);
  if (!next)
    return false;
  s->node_meta = next;
  return true;
}

bool studio_reserve_scenes(Studio *s, size_t n) {
  if (n <= s->edit->scene_capacity)
    return true;
  void *next = grow(s->edit->scenes, &s->edit->scene_capacity, n,
                    sizeof *s->edit->scenes);
  if (!next)
    return false;
  s->edit->scenes = next;
  return true;
}

static void refresh_edit_folders(Studio *s) {
  if (s && s->edit)
    studio_fill_folders(s, s->edit->folders, STUDIO_FOLDERS_MAX,
                        &s->edit->folder_count);
}

static uint64_t es_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

uint64_t studio_scene_nodes_hash(const MtEditorScene *scene) {
  uint64_t h = 14695981039346656037ULL;
  if (!scene)
    return h;
  h = es_fnv(h, &scene->count, sizeof(scene->count));
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    h = es_fnv(h, &n->id, sizeof(n->id));
    h = es_fnv(h, &n->parent_id, sizeof(n->parent_id));
    h = es_fnv(h, &n->visible, sizeof(n->visible));
    h = es_fnv(h, &n->transform, sizeof(n->transform));
    h = es_fnv(h, n->name, SDL_strlen(n->name) + 1);
    h = es_fnv(h, n->asset, SDL_strlen(n->asset) + 1);
  }
  return h;
}

uint64_t studio_systems_combined_hash(const Studio *s) {
  uint64_t h = 14695981039346656037ULL;
  if (!s)
    return h;
  h = es_fnv(h, &s->lighting.enabled, sizeof(s->lighting.enabled));
  h = es_fnv(h, &s->lighting.ambient, sizeof(s->lighting.ambient));
  h = es_fnv(h, &s->lighting.ambient_hex, sizeof(s->lighting.ambient_hex));
  h = es_fnv(h, &s->lighting.shadows_enabled,
             sizeof(s->lighting.shadows_enabled));
  h = es_fnv(h, &s->lighting.shadow_strength,
             sizeof(s->lighting.shadow_strength));
  h = es_fnv(h, &s->lighting.shader_preset, sizeof(s->lighting.shader_preset));
  h = es_fnv(h, &s->lighting.shader_strength,
             sizeof(s->lighting.shader_strength));
  h = es_fnv(h, &s->lighting.gpu_post_fx, sizeof(s->lighting.gpu_post_fx));
  h = es_fnv(h, &s->lighting.count, sizeof(s->lighting.count));
  for (int i = 0; i < s->lighting.count; ++i)
    h = es_fnv(h, &s->lighting.lights[i], sizeof(s->lighting.lights[i]));
  h = studio_input_map_hash(&s->input_map, h);
  h = studio_game_ui_hash(&s->game_ui, h);
  h = studio_audio_mixer_hash(&s->audio_mixer, h);
  h = studio_camera2d_hash(&s->camera2d, h);
  h = studio_particles_hash(&s->particle_bank, h);
  h = studio_fsm_hash(&s->fsm_bank, h);
  h = studio_ai_bank_hash(&s->ai_bank, h);
  h = studio_physics_bank_hash(&s->physics_bank, h);
  h = es_fnv(h, &s->anim_events.count, sizeof(s->anim_events.count));
  if (s->anim_events.count > 0) {
    const int ec = SDL_clamp(s->anim_events.count, 0, 32);
    h = es_fnv(h, s->anim_events.items,
               (size_t)ec * sizeof(s->anim_events.items[0]));
  }
  h = es_fnv(h, &s->timeline_bank.count, sizeof(s->timeline_bank.count));
  for (int i = 0; i < s->timeline_bank.count; ++i) {
    const StudioNodeTimeline *nt = &s->timeline_bank.items[i];
    h = es_fnv(h, &nt->node_id, sizeof(nt->node_id));
    h = es_fnv(h, &nt->duration_ms, sizeof(nt->duration_ms));
    h = es_fnv(h, &nt->loop, sizeof(nt->loop));
    for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
      h = es_fnv(h, &nt->tracks[p].count, sizeof(nt->tracks[p].count));
      for (int k = 0; k < nt->tracks[p].count; ++k)
        h = es_fnv(h, &nt->tracks[p].keys[k], sizeof(nt->tracks[p].keys[k]));
    }
  }
  h = es_fnv(h, &s->studio_rule_count, sizeof(s->studio_rule_count));
  if (s->studio_rule_count > 0)
    h = es_fnv(h, s->studio_rules,
               (size_t)s->studio_rule_count * sizeof(StudioRule));
  const uint64_t vh = mt_var_store_hash(&s->var_store);
  h = es_fnv(h, &vh, sizeof(vh));
  h = es_fnv(h, &s->score_var_id, sizeof(s->score_var_id));
  return h;
}

static void sys_snap_free(StudioSysSnap *snap) {
  if (!snap)
    return;
  studio_lighting_free(&snap->lighting);
  studio_input_map_free(&snap->input_map);
  studio_game_ui_free(&snap->game_ui);
  studio_audio_mixer_free(&snap->audio_mixer);
  studio_particles_free(&snap->particle_bank);
  studio_fsm_free(&snap->fsm_bank);
  studio_physics_bank_free(&snap->physics_bank);
  studio_timeline_bank_free(&snap->timeline_bank);
  SDL_memset(snap, 0, sizeof(*snap));
}

static bool sys_snap_capture(const Studio *s, StudioSysSnap *snap) {
  if (!s || !snap)
    return false;
  snap->hash = studio_systems_combined_hash(s);
  snap->scene_hash = studio_scene_nodes_hash(&s->app.scene);
  snap->camera2d = s->camera2d;
  snap->ai_bank = s->ai_bank;
  snap->timer_bank = s->timer_bank;
  snap->anim_events = s->anim_events;
  snap->edit_camera = s->app.camera;
  snap->rules.count = s->studio_rule_count;
  if (s->studio_rule_count > 0)
    SDL_memcpy(snap->rules.items, s->studio_rules,
               (size_t)s->studio_rule_count * sizeof(StudioRule));
  snap->var_store = s->var_store;
  snap->score_var_id = s->score_var_id;
  bool ok = studio_lighting_copy(&snap->lighting, &s->lighting) &&
            studio_input_map_copy(&snap->input_map, &s->input_map) &&
            studio_game_ui_copy(&snap->game_ui, &s->game_ui) &&
            studio_audio_mixer_copy(&snap->audio_mixer, &s->audio_mixer) &&
            studio_particles_copy(&snap->particle_bank, &s->particle_bank) &&
            studio_fsm_copy(&snap->fsm_bank, &s->fsm_bank) &&
            studio_physics_bank_copy(&snap->physics_bank, &s->physics_bank) &&
            studio_timeline_bank_copy(&snap->timeline_bank, &s->timeline_bank);
  return ok;
}

static void sys_snap_restore(Studio *s, const StudioSysSnap *snap,
                             bool restore_camera) {
  if (!s || !snap)
    return;
  (void)studio_lighting_copy(&s->lighting, &snap->lighting);
  (void)studio_input_map_copy(&s->input_map, &snap->input_map);
  (void)studio_game_ui_copy(&s->game_ui, &snap->game_ui);
  (void)studio_audio_mixer_copy(&s->audio_mixer, &snap->audio_mixer);
  s->camera2d = snap->camera2d;
  (void)studio_particles_copy(&s->particle_bank, &snap->particle_bank);
  (void)studio_fsm_copy(&s->fsm_bank, &snap->fsm_bank);
  s->ai_bank = snap->ai_bank;
  s->timer_bank = snap->timer_bank;
  s->anim_events = snap->anim_events;
  (void)studio_physics_bank_copy(&s->physics_bank, &snap->physics_bank);
  (void)studio_timeline_bank_copy(&s->timeline_bank, &snap->timeline_bank);
  s->studio_rule_count = snap->rules.count;
  if (s->studio_rule_count > 0)
    SDL_memcpy(s->studio_rules, snap->rules.items,
               (size_t)s->studio_rule_count * sizeof(StudioRule));
  s->var_store = snap->var_store;
  s->score_var_id = snap->score_var_id;
  if (s->edit) {
    if (s->studio_rule_count <= 0) {
      s->edit->selected_rule = -1;
      s->edit->rule_editor_open = false;
    } else if (s->edit->selected_rule >= s->studio_rule_count) {
      s->edit->selected_rule = s->studio_rule_count - 1;
    }
  }
  studio_sync_hud_bindings(s);
  if (restore_camera)
    s->app.camera = snap->edit_camera;
  s->selected_light = s->lighting.count > 0 ? SDL_clamp(s->selected_light, 0,
                                                        s->lighting.count - 1)
                                            : -1;
  s->selected_emitter = s->particle_bank.emitter_count > 0
                            ? SDL_clamp(s->selected_emitter, 0,
                                        s->particle_bank.emitter_count - 1)
                            : 0;
  s->selected_ui_widget =
      s->game_ui.count > 0
          ? SDL_clamp(s->selected_ui_widget, 0, s->game_ui.count - 1)
          : 0;
}

void studio_backup_play_state(Studio *s) {
  if (!s || !s->edit)
    return;
  s->edit->play_backup_var_store = s->var_store;
  s->edit->play_backup_score_var_id = s->score_var_id;
  s->edit->play_backup_valid = sys_snap_capture(s, &s->edit->play_backup_sys);
}

void studio_restore_play_state(Studio *s) {
  if (!s || !s->edit || !s->edit->play_backup_valid)
    return;
  sys_snap_restore(s, &s->edit->play_backup_sys, true);
  s->var_store = s->edit->play_backup_var_store;
  s->score_var_id = s->edit->play_backup_score_var_id;
  s->last_synced_score = 0;
  s->edit->play_backup_valid = false;
}

void studio_sys_hist_reset(Studio *s) {
  if (!s || !s->edit || !s->edit->sys_hist)
    return;
  for (int i = 0; i < s->edit->sys_hist_count; ++i)
    sys_snap_free(&s->edit->sys_hist[i]);
  s->edit->sys_hist_count = 0;
  s->edit->sys_hist_cursor = 0;
  if (sys_snap_capture(s, &s->edit->sys_hist[0])) {
    s->edit->sys_hist_count = 1;
    s->edit->sys_hist_cursor = 1;
  }
}

void studio_sys_hist_push(Studio *s) {
  if (!s || !s->edit || !s->edit->sys_hist)
    return;
  const uint64_t h = studio_systems_combined_hash(s);
  if (s->edit->sys_hist_cursor > 0 &&
      s->edit->sys_hist[s->edit->sys_hist_cursor - 1].hash == h)
    return;
  for (int i = s->edit->sys_hist_cursor; i < s->edit->sys_hist_count; ++i)
    sys_snap_free(&s->edit->sys_hist[i]);
  s->edit->sys_hist_count = s->edit->sys_hist_cursor;
  if (s->edit->sys_hist_count >= STUDIO_SYS_HIST_MAX) {
    sys_snap_free(&s->edit->sys_hist[0]);
    SDL_memmove(&s->edit->sys_hist[0], &s->edit->sys_hist[1],
                (STUDIO_SYS_HIST_MAX - 1) * sizeof(StudioSysSnap));
    SDL_memset(&s->edit->sys_hist[STUDIO_SYS_HIST_MAX - 1], 0,
               sizeof(StudioSysSnap));
    s->edit->sys_hist_count = STUDIO_SYS_HIST_MAX - 1;
    s->edit->sys_hist_cursor = STUDIO_SYS_HIST_MAX - 1;
  }
  if (sys_snap_capture(s, &s->edit->sys_hist[s->edit->sys_hist_cursor])) {
    s->edit->sys_hist_cursor++;
    s->edit->sys_hist_count = s->edit->sys_hist_cursor;
  }
}

bool studio_sys_hist_undo(Studio *s) {
  if (!s || !s->edit || !s->edit->sys_hist || s->edit->sys_hist_cursor < 2)
    return false;
  s->edit->sys_hist_cursor--;
  sys_snap_restore(s, &s->edit->sys_hist[s->edit->sys_hist_cursor - 1], false);
  return true;
}

bool studio_sys_hist_redo(Studio *s) {
  if (!s || !s->edit || !s->edit->sys_hist ||
      s->edit->sys_hist_cursor >= s->edit->sys_hist_count)
    return false;
  sys_snap_restore(s, &s->edit->sys_hist[s->edit->sys_hist_cursor], false);
  s->edit->sys_hist_cursor++;
  return true;
}

bool studio_sys_hist_matches_undo(const Studio *s, uint64_t before_scene_h) {
  if (!s || !s->edit || !s->edit->sys_hist || s->edit->sys_hist_cursor < 2)
    return false;
  const StudioSysSnap *top = &s->edit->sys_hist[s->edit->sys_hist_cursor - 1];
  return top->scene_hash == before_scene_h &&
         top->hash == studio_systems_combined_hash(s);
}

bool studio_sys_hist_matches_redo(const Studio *s, uint64_t after_scene_h) {
  if (!s || !s->edit || !s->edit->sys_hist ||
      s->edit->sys_hist_cursor >= s->edit->sys_hist_count)
    return false;
  const StudioSysSnap *next = &s->edit->sys_hist[s->edit->sys_hist_cursor];
  if (next->scene_hash != after_scene_h)
    return false;
  if (s->edit->sys_hist_cursor > 0 &&
      s->edit->sys_hist[s->edit->sys_hist_cursor - 1].hash !=
          studio_systems_combined_hash(s))
    return false;
  return true;
}

static void backup_edit_scene(Studio *s) {
  studio_map_swap(s, &s->edit->play_backup_map);
  s->edit->play_backup_rules.count = s->studio_rule_count;
  if (s->studio_rule_count > 0)
    SDL_memcpy(s->edit->play_backup_rules.items, s->studio_rules,
               (size_t)s->studio_rule_count * sizeof(StudioRule));
  s->edit->play_backup_tiles = s->tiles;
  s->edit->play_backup_fx = s->fx;
  s->edit->play_backup_timeline = s->timeline;
  (void)studio_anim_bank_copy(&s->edit->play_backup_anim_bank, &s->anim_bank);
  (void)studio_physics_bank_copy(&s->edit->play_backup_physics_bank,
                                 &s->physics_bank);
  (void)studio_timeline_bank_copy(&s->edit->play_backup_timeline_bank,
                                  &s->timeline_bank);
  s->edit->play_backup_anim_events = s->anim_events;
  (void)studio_lighting_copy(&s->edit->play_backup_lighting, &s->lighting);
  s->edit->play_backup_ai_bank = s->ai_bank;
}

/* Bu depolar yalnız editör tarafından oluşturulur. */
bool studio_edit_init(Studio *s) {
  s->edit = SDL_calloc(1, sizeof *s->edit);
  if (!s->edit)
    return false;
  s->lighting = studio_lighting_defaults();
  s->edit->diag_selected = -1;
  s->edit->selected_rule = -1;
  s->edit->var_draft_type = (int)MT_VAR_INT64;
  s->edit->var_draft_scope = (int)MT_VAR_SCOPE_SCENE;
  s->selected_light = -1;
  s->atlas_slice_w = 32;
  s->atlas_slice_h = 32;
  s->atlas_slice_margin = 0;
  s->atlas_slice_spacing = 0;
  s->rebind_action_idx = -1;
  s->active_layer_filter = -1;
  s->edit->play_backup_lighting = studio_lighting_defaults();
  studio_input_map_defaults(&s->input_map);
  studio_game_ui_init(&s->game_ui);
  mt_var_store_init(&s->var_store);
  s->score_var_id = 0U;
  s->last_synced_score = 0;
  studio_audio_mixer_init(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);
  studio_particles_init(&s->particle_bank, 256);
  studio_fsm_init(&s->fsm_bank);
  studio_ai_bank_init(&s->ai_bank);
  studio_timers_init(&s->timer_bank);
  studio_hot_module_init(&s->hot_module);
  studio_asset_reg_init(&s->asset_registry);
  studio_debug_init(&s->live_debugger);
  studio_replay_init(&s->replay);
  s->before_scene_switch = backup_edit_scene;
  s->refresh_folders = refresh_edit_folders;
  s->edit->tile_hist = SDL_calloc(32, sizeof *s->edit->tile_hist);
  s->edit->rule_hist = SDL_calloc(16, sizeof *s->edit->rule_hist);
  s->edit->sys_hist =
      SDL_calloc(STUDIO_SYS_HIST_MAX, sizeof *s->edit->sys_hist);
  return s->edit->tile_hist && s->edit->rule_hist && s->edit->sys_hist &&
         studio_reserve_layers(s, 3) && studio_reserve_prefabs(s, 3) &&
         studio_reserve_meta(s, 1);
}

void studio_edit_free(Studio *s) {
  if (!s->edit)
    return;
  studio_script_free(s);
  studio_map_free(s->edit->previous_map);
  studio_map_free(s->edit->play_backup_map);
  if (s->edit->sys_hist) {
    for (int i = 0; i < STUDIO_SYS_HIST_MAX; ++i)
      sys_snap_free(&s->edit->sys_hist[i]);
    SDL_free(s->edit->sys_hist);
  }
  sys_snap_free(&s->edit->play_backup_sys);
  studio_anim_bank_free(&s->edit->play_backup_anim_bank);
  studio_physics_bank_free(&s->edit->play_backup_physics_bank);
  studio_timeline_bank_free(&s->edit->play_backup_timeline_bank);
  studio_lighting_free(&s->edit->play_backup_lighting);
  SDL_free(s->edit->scenes);
  SDL_free(s->edit->tile_hist);
  SDL_free(s->edit->rule_hist);
  SDL_free(s->node_meta);
  SDL_free(s->layers);
  SDL_free(s->prefab_refs);
  SDL_free(s->edit);
  s->edit = NULL;
  s->before_scene_switch = NULL;
  s->refresh_folders = NULL;
}
