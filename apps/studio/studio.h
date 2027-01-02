#ifndef MATHOT_STUDIO_H
#define MATHOT_STUDIO_H

#include "studio_types.h"

typedef struct Studio {
  void (*before_scene_switch)(struct Studio *s);
  void (*refresh_folders)(struct Studio *s);
  StudioEditData *edit; /**< Yalnız editörde ayrılır, oyuncuda NULL. */
  MtEditorApp app;
  StudioMap *world;
  MtRenderer *renderer;
  SDL_Window *window;
  /* Aygıt sahneye veya geri alma geçmişine değil, oturuma aittir. */
  SDL_Gamepad *gamepad;
  SDL_JoystickID gamepad_id;
  bool gamepad_initialized;
  MtEditorLayout layout;
  MtVec2 mouse, grab;
  bool pan, grid, sky, ok, editing, opened, picking_parent, dragged_field;
  bool has_project, quit_now;
  bool sample_scene_loaded;
  bool hub_open;
  bool script_open;
  bool palette_open;
  uint64_t tick_remainder_ns;
  MtEditorProject project;
  char project_dir[1024];
  char scene_path[1024];

  char input[MT_SCENE_NODE_NAME_MAX];
  char tree_filter[64];
  bool searching_tree;
  char asset_filter[64];
  bool searching_assets;
  char asset_folder[MT_SCENE_ASSET_PATH_MAX];
  int drawer_grid_cols;
  int anim_scroll;
  MtTexture glyph[3][GLYPHS], icons[ICONS], valley, light_radial_tex;
  MtRenderTarget lightmap_rt;
  uint32_t lightmap_w, lightmap_h;
  int advances[3][GLYPHS];
  Media media[LIB_MAX];
  int builtin_count, count, filter, offset, row, drag_asset, selected_asset,
      field, edit_field;
  StudioAtlas atlases[STUDIO_ATLAS_MAX];
  int atlas_count, selected_atlas, selected_atlas_frame;
  int atlas_slice_w, atlas_slice_h, atlas_slice_margin, atlas_slice_spacing;
  bool anim_slicer_open;
  float start_x, start_value, home_zoom;
  uint64_t gesture;
  SDL_AudioStream *sound;

  int hit_count;

  MtEditorTimeline timeline;
  StudioAnimBank anim_bank;
  StudioAnimRuntime *anim_runtime;
  StudioPhysicsBank physics_bank;
  StudioPhysicsRuntime *physics_runtime;
  StudioPhysicsContact debug_contacts[STUDIO_DEBUG_CONTACTS_MAX];
  int debug_contact_count;
  int physics_runtime_count;
  int physics_runtime_capacity;
  StudioTimelineBank timeline_bank;
  StudioTimelineRuntime *timeline_runtime;
  int timeline_runtime_count;
  int timeline_runtime_capacity;
  int anim_view_mode;
  uint32_t tl_playhead_ms;
  uint64_t tl_preview_rem_ns;
  bool tl_playing;
  int tl_selected_prop;
  int tl_selected_key;
  bool tl_scrubbing;
  bool tl_dragging_key;
  uint32_t tl_drag_key_orig_ms;
  bool tl_snap_off;
  MtRect tl_ruler_rect;
  MtRect tl_track_area;
  StudioLightingState lighting;
  int selected_light;
  int fx_subtab;
  StudioInputMap input_map;
  StudioGameUiBank game_ui;
  StudioAudioMixer audio_mixer;
  StudioCamera2D camera2d;
  StudioParticleBank particle_bank;
  StudioFsmBank fsm_bank;
  StudioTimerBank timer_bank;
  StudioHotModule hot_module;
  StudioAssetRegistry asset_registry;
  StudioLiveDebugger live_debugger;
  StudioAnimEventTrack anim_events;
  StudioSkeleton2D skeleton;
  StudioPhysMaterialKind phys_material;
  uint64_t nav_agent_id;
  uint64_t nav_target_id;
  StudioGridCell nav_path[64];
  int nav_path_len;
  bool nav_active;
  uint32_t nav_step_counter;
  uint32_t tile_col_rev;
  uint32_t nav_last_col_rev;
  uint32_t ai_last_col_rev;
  StudioSaveSlot quick_save;
  bool quick_save_valid;
  MtSdk2D sdk2d_host;
  uint32_t hot_poll_counter;
  /** @brief Sahne AI/yol bulma ajan bankası (.ai). */
  StudioAiBank ai_bank;
  /** @brief Canlı yenilenen MtScriptVm betik yürütücüsü (.mtvm). */
  StudioScriptVm script_vm;
  /** @brief Canlı C23 kaynak dosya içerik damgası. */
  MtFileStamp c23_src_stamp;
  /** @brief Oyun sırasında .mtvm ve C23 kaynak değişimini izle. */
  bool hot_watch_enabled;
  uint32_t last_anim_ms;
  uint32_t anim_events_fired_total;
  uint32_t anim_event_first_frame;
  uint32_t cam_shake_start_frame;
  uint32_t particle_burst_start_frame;
  char last_anim_event_name[32];
  int sys_page;
  int selected_emitter;
  bool particle_edit_preview;
  int selected_ui_widget;
  int game_ui_overflow_count;
  uint32_t game_ui_activations;
  char game_ui_last_action[64];
  int selected_audio_bus;
  int selected_audio_cue_preset;
  int rebind_action_idx;
  bool hud_edit_preview;
  int hud_preview_aspect;
  bool show_colliders;
  int collider_drag_handle;
  MtVec2 collider_drag_origin;
  StudioCollider collider_drag_start;
  int anim_runtime_count;
  int anim_runtime_capacity;
  uint64_t anim_min_node_id;
  uint64_t anim_max_node_id;
  uint64_t anim_preview_node_id;
  MtAnimState anim_state;
  bool anim_playing;
  int anim_selected;
  TileSnap tiles;
  int tile_layer;
  bool tile_erase;
  bool tile_use_atlas;
  uint8_t tile_brush;
  int tile_mode;
  bool tile_rect_active;
  MtVec2 tile_rect_start;
  MtVec2 tile_rect_end;
  SceneEffects fx;
  MtParticlePool2 *particles;
  MtRect last_hud_rect;
  StudioRule studio_rules[STUDIO_RULES_MAX];
  int studio_rule_count;
  int rule_audio_fires;
  int rule_scene_switches;
  char switched_scene[MT_SCENE_ASSET_PATH_MAX];
  bool runtime_scene_switched;
  int expected_density;
  /** Active Studio UI scale factor in [1.0, 2.0] (0 defaults to 1.0). */
  float ui_scale;
  /** Single-source-of-truth resolved metrics for the active window & scale. */
  StudioMetrics metrics;
  float panel_left_w, panel_right_w, panel_bottom_h;
  bool layout_custom, layout_overflow;
  bool hide_left, hide_right, hide_bottom, swap_sides;
  int drag_split;
  SDL_Cursor *cursor_default;
  SDL_Cursor *cursor_ew;
  SDL_Cursor *cursor_ns;
  int active_cursor;
  MtRect focus_rect;
  bool focus_visible, non_color_error_drawn;
  bool reveal_tree_selection;
  bool show_perf_hud, perf_hud_drawn;
  float perf_frame_ms;
  bool rule_trace_enabled, rule_trace_drawn;
  struct {
    uint64_t step;
    int rule_index;
    char text[64];
  } rule_trace[8];
  int rule_trace_count, rule_trace_total;
  uint64_t rule_trace_step;
  /** @brief Çalışma anı kural değişkenleri. */
  StudioVarBank rule_vars;
  /** @brief Allocation-free typed variable store (D15.2 / D15.5). */
  MtVarStore var_store;
  /** @brief Stable MtVarStore ID mirroring scene score (0 if unallocated). */
  uint64_t score_var_id;
  /** @brief Last score value synchronized between preview_score and var_store.
   */
  int64_t last_synced_score;
  /** @brief Breakpoint ile duraklatan 1 tabanlı kural sırası (0=yok). */
  int rule_break_hit;
  /** @brief Number of successful rule-triggered Script 2.0 calls. */
  uint32_t rule_script_calls;
  /** @brief Return value of the most recent rule-triggered Script 2.0 call. */
  int64_t rule_script_last_result;
  /** @brief Number of failed rule-triggered Script 2.0 calls. */
  uint32_t rule_script_errors;
  MtRect browser_hint_rect;
  bool browser_hint_visible;
  uint64_t *multi_sel;
  size_t multi_sel_capacity;
  int multi_sel_count;
  bool box_selecting;
  bool box_additive;
  MtVec2 box_start;
  uint64_t drag_start_hash;
  uint64_t *locked_ids;
  size_t locked_ids_capacity;
  int locked_count;
  uint64_t *tree_collapsed;
  size_t tree_collapsed_capacity;
  int tree_collapsed_count;
  struct TreeWorkspace *tree_workspace;
  size_t tree_capacity;
  uint32_t hot_edit_generation;
  bool inspector_collapsed[6];
  float inspector_scroll;
  float inspector_max_scroll;
  StudioPrefabRef *prefab_refs;
  size_t prefab_refs_capacity;
  int prefab_ref_count;
  StudioLayer *layers;
  size_t layers_capacity;
  int layer_count;
  bool solo_active;
  /** @brief Etkin Outliner katman süzgeci (-1 tümü). */
  int active_layer_filter;
  /** @brief Son çizimde görüntü alanından geçen nesne sayısı. */
  uint32_t last_visible_nodes;
  /** @brief Son çizimde katman/görüş dışı elenen nesne sayısı. */
  uint32_t last_culled_nodes;
  StudioNodeMeta *node_meta;
  size_t node_meta_capacity;
  int node_meta_count;
  size_t overlap_cursor;
  int shell_menu;
  bool show_log, hide_gizmo, show_camera_bounds, mouse_down;
  StudioGizmoMode gizmo_mode;
  StudioGizmoDrag gizmo;
  int pan_speed;
  int ui_clipped_count;
  char log_lines[6][256];
  /** @brief Her konsol satırına bağlı nesne kimliği (0 ise yok). */
  uint64_t log_node_ids[6];
  /** @brief Her konsol satırına bağlı betik satır numarası (0 ise yok). */
  uint32_t log_script_lines[6];
  /** @brief Her konsol satırına bağlı betik sütun numarası. */
  uint32_t log_script_cols[6];
  /** @brief Her konsol satırına bağlı betik dosya yolu. */
  char log_script_files[6][MT_SCENE_ASSET_PATH_MAX];
  int log_count;
  /** @brief Deterministik girdi kayıt ve regresyon oynatma oturumu. */
  StudioReplaySession replay;
} Studio;

#include "studio_api.h"

#endif
