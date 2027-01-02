#pragma once
#include "studio.h"

/* map_import.c */
bool editor_map_import(Studio *s, const char *path);
void editor_map_poll(Studio *s, uint64_t now_ms);
void editor_map_restore(Studio *s);
void editor_map_remove(Studio *s);
void editor_map_toggle(Studio *s);
void editor_map_dialog(Studio *s);
bool studio_check_map_import(Studio *s, bool reopen, const char *dir);
bool studio_test_capture_world(Studio *s, MtEditorScene *sc, MtRect area,
                               const char *out_path);

/* workspace.c */
void editor_register_dialog_event(void);
Uint32 editor_dialog_event_type(void);
MtEditorNode *editor_selection(Studio *s);
void editor_frame_scene(Studio *s);
void editor_frame_selection(Studio *s);
void editor_mark_prefab_override(Studio *s, uint64_t node_id, unsigned mask);
bool editor_empty_scene(Studio *s);
bool editor_load_sample_scene(Studio *s);
bool studio_close_project(Studio *s);
void editor_record(Studio *s);
bool editor_ends_with_mtproj(const char *path);
bool editor_create_project_scene(Studio *s);
bool editor_switch_next_scene(Studio *s);
bool editor_open_project_scene_index(Studio *s, int index);
bool editor_open_project_scene_name(Studio *s, const char *scene_name);
bool editor_duplicate_project_scene(Studio *s);
bool editor_delete_project_scene(Studio *s, int index);
bool editor_set_start_scene(Studio *s, const char *scene_name);
void editor_tile_record(Studio *s);
bool editor_tile_paint_cell(Studio *s, MtVec2 world_pos);
bool editor_tile_flood_fill(Studio *s, MtVec2 world_pos);
bool editor_tile_fill_rect(Studio *s, MtVec2 from_world, MtVec2 to_world);
bool editor_tile_pick_cell(Studio *s, MtVec2 world_pos);
bool editor_tile_clear_layer(Studio *s);
bool editor_tile_auto_collision(Studio *s);
void studio_nav_recompute(Studio *s);
bool editor_save_current(Studio *s);
bool editor_load_current(Studio *s);
void editor_execute_pending(Studio *s);
void editor_request_guard(Studio *s, PendingAction act, const char *path,
                          const char *name);

/* commands.c */
void editor_diagnose_scene(Studio *s);
void editor_focus_diagnostics(Studio *s);
void editor_leave_diagnostics(Studio *s);
void editor_step_diag_selection(Studio *s, int direction);
bool editor_jump_to_diag(Studio *s, int index);
void editor_command(Studio *s, MtEditorCmd cmd);
MtVec2 editor_world(Studio *s);
float *editor_property(MtEditorNode *n, int i);
void editor_finish_edit(Studio *s, bool commit);
bool editor_hot_field_commit_text(Studio *s, size_t index);
bool editor_hot_field_begin(Studio *s, size_t index);
void editor_add_contact_rule(Studio *s, StudioEffect effect);
void editor_rule_hist_push(Studio *s);
void editor_rule_undo(Studio *s);
void editor_adjust_rule(Studio *s, int index, bool increase);
void editor_cycle_rule_source(Studio *s, int index);
void editor_cycle_rule_target(Studio *s, int index);
void editor_cycle_rule_audio(Studio *s, int index);
void editor_cycle_rule_scene(Studio *s, int index);
void editor_delete_rule(Studio *s, int index);
bool editor_node_locked(const Studio *s, uint64_t id);
void editor_duplicate_selected(Studio *s);
void editor_reorder_selected_cmd(Studio *s, StudioZOrderOp op);
void editor_toggle_selected_visible(Studio *s);
void editor_rotate_selected_step(Studio *s, float deg);
void editor_reset_selected_transform(Studio *s);
void editor_rebind_selected_asset(Studio *s);
int editor_repair_missing_assets(Studio *s);
bool editor_node_is_descendant_of(const MtEditorScene *sc, uint64_t node_id,
                                  uint64_t ancestor_id);
bool editor_node_has_selected_ancestor(const Studio *s, uint64_t node_id);
void editor_toggle_select_index(Studio *s, size_t idx);
void editor_select_all_visible(Studio *s);
void editor_focus_tree(Studio *s, int direction, bool extend);
void editor_nudge_selected(Studio *s, float dx, float dy);
void editor_delete_selected_nodes(Studio *s);
void editor_toggle_node_lock(Studio *s, size_t idx);
void editor_lock_selected_nodes(Studio *s);
void editor_save_selected_prefab(Studio *s);
void editor_place_last_prefab(Studio *s);
void editor_sync_prefabs_cmd(Studio *s);
void editor_apply_prefab_cmd(Studio *s);
void editor_reset_prefab_cmd(Studio *s);
void editor_detach_prefab_cmd(Studio *s);
void editor_step_grid_size(Studio *s, int dir);
void editor_align_selected_cmd(Studio *s, int mode);
void editor_move_rule_up(Studio *s, int index);
void editor_move_rule_down(Studio *s, int index);
void editor_init_cursors(Studio *s);
void editor_free_cursors(Studio *s);
void editor_update_cursor(Studio *s);
bool editor_save_layout_cfg(Studio *s);
void editor_toggle_shell_panel(Studio *s, int which);
void editor_toggle_shell_log(Studio *s);
void editor_set_studio_tool(Studio *s, MtEditorTool tool);
void editor_set_gizmo_mode(Studio *s, StudioGizmoMode mode);

/* input_events.c */
void editor_activate(Studio *s, Hit h);
void editor_press(Studio *s);
void editor_move(Studio *s, MtVec2 delta);
void editor_release(Studio *s);
const Hit *editor_focused_hit(const Studio *s);
bool editor_key(Studio *s, SDL_Keycode code, SDL_Keymod mod);
bool editor_event(Studio *s, SDL_Event ev);
bool editor_preview_input(Studio *s, uint64_t elapsed_ns, bool test_right);

/* hub_ui.c */
enum { STUDIO_HUB_TEST_STEPS = 24 };
typedef struct {
  bool hub_open;
  bool compact;
  bool interactive;
  bool script_cli;
  bool new_proj_cli;
  bool open_proj_cli;
  const char *project_path;
  const char *project_name;
} StudioStartupCli;
void studio_parse_startup_cli(int argc, char *const *argv,
                              StudioStartupCli *out);
void studio_hub_init(Studio *s);
void studio_hub_open(Studio *s);
bool studio_hub_can_close(const Studio *s);
void studio_hub_close(Studio *s);
void studio_hub_record_recent(Studio *s);
void studio_hub_draw(Studio *s);
bool studio_hub_activate(Studio *s, Hit h);
bool studio_hub_key(Studio *s, SDL_Keycode code, SDL_Keymod mod);
void studio_hub_wheel(Studio *s, int delta);
bool studio_check_hub(Studio *s, int step, const char *tmp_dir, bool compact);
bool studio_check_hub_open(Studio *s, bool expect_open, const char *path);

/* script_ui.c */
void studio_script_init(Studio *s);
void studio_script_free(Studio *s);
void studio_script_open(Studio *s);
void studio_script_close(Studio *s);
void studio_script_toggle(Studio *s);
void studio_script_jump_to(Studio *s, const char *file_path,
                           MtScriptLineCol loc);
void studio_script_draw(Studio *s);
bool studio_script_activate(Studio *s, Hit h);
bool studio_script_key(Studio *s, SDL_Keycode code, SDL_Keymod mod);
void studio_script_text_input(Studio *s, const char *text);
void studio_script_wheel(Studio *s, int dir);
void studio_status_script(Studio *s, const char *file_path, MtScriptLineCol loc,
                          const char *text);

/* palette_ui.c */
void studio_palette_init(Studio *s);
void studio_palette_open(Studio *s);
void studio_palette_close(Studio *s);
void studio_palette_toggle(Studio *s);
void studio_palette_draw(Studio *s);
bool studio_palette_activate(Studio *s, Hit h);
bool studio_palette_key(Studio *s, SDL_Keycode code, SDL_Keymod mod);
void studio_palette_text_input(Studio *s, const char *text);
void studio_palette_wheel(Studio *s, int dir);
bool studio_check_script_palette(Studio *s, int step, const char *tmp_dir,
                                 bool compact);

/* shell_test.c */
bool editor_exercise(Studio *s);
bool editor_check_media(Studio *s, char **files);
bool editor_run_parity_input(Studio *s, const char *scene_out,
                             const char *input_path, const char *state_path);

bool studio_foundation_test(void);
bool studio_test_lighting_gpu(Studio *s);
void editor_cmd_push_diag(Studio *s, uint64_t node_id, const char *text);
MtEditorNode *editor_cmd_find_node_by_id(MtEditorScene *scene, uint64_t id);
bool editor_cmd_snap_step_pos(MtVec2 origin, float dx, float dy,
                              float grid_size, MtVec2 *out);
void editor_cmd_prune_multi_sel(Studio *s);
void editor_cmd_reconcile_selection(Studio *s, uint64_t preferred_id);
uint32_t editor_timeline_x_to_ms(const Studio *s, float mouse_x,
                                 uint32_t dur_ms);
void editor_timeline_apply_scrub(Studio *s);
bool editor_can_edit_selection(Studio *s);
