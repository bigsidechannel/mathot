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

static void backup_edit_scene(Studio *s) {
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
  (void)studio_lighting_copy(&s->edit->play_backup_lighting, &s->lighting);
}

/* Bu depolar yalnız editör tarafından oluşturulur. */
bool studio_edit_init(Studio *s) {
  s->edit = SDL_calloc(1, sizeof *s->edit);
  if (!s->edit)
    return false;
  s->lighting = studio_lighting_defaults();
  s->selected_light = -1;
  s->edit->play_backup_lighting = studio_lighting_defaults();
  studio_input_map_defaults(&s->input_map);
  studio_game_ui_init(&s->game_ui);
  studio_audio_mixer_init(&s->audio_mixer);
  studio_camera2d_init(&s->camera2d);
  studio_particles_init(&s->particle_bank, 256);
  studio_fsm_init(&s->fsm_bank);
  studio_timers_init(&s->timer_bank);
  studio_hot_module_init(&s->hot_module);
  studio_asset_reg_init(&s->asset_registry);
  studio_debug_init(&s->live_debugger);
  s->before_scene_switch = backup_edit_scene;
  s->refresh_folders = refresh_edit_folders;
  s->edit->tile_hist = SDL_calloc(32, sizeof *s->edit->tile_hist);
  s->edit->rule_hist = SDL_calloc(16, sizeof *s->edit->rule_hist);
  return s->edit->tile_hist && s->edit->rule_hist &&
         studio_reserve_layers(s, 3) && studio_reserve_prefabs(s, 3) &&
         studio_reserve_meta(s, 1);
}

void studio_edit_free(Studio *s) {
  if (!s->edit)
    return;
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
