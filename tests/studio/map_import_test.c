#include "editor_internal.h"
#include "sim_internal.h"

/* Run inside the disposable fixture directory created by the Python suite.
 * Only the new watch/ and game/ directories are written. */
#define VERIFY(expr)                                                           \
  do {                                                                         \
    if (!(expr)) {                                                             \
      SDL_Log("map import line %d: %s (%s)", __LINE__, #expr, SDL_GetError()); \
      return false;                                                            \
    }                                                                          \
  } while (0)

typedef struct {
  char data[MT_MAP_MAX_PATH];
} MapPath;

static MapPath path(const char *root, const char *leaf) {
  MapPath value = {0};
  if (SDL_strlcpy(value.data, root, sizeof value.data) >= sizeof value.data ||
      SDL_strlcat(value.data, "/", sizeof value.data) >= sizeof value.data ||
      SDL_strlcat(value.data, leaf, sizeof value.data) >= sizeof value.data)
    value.data[0] = 0;
  return value;
}

static bool command(Studio *s, const char *query) {
  studio_palette_open(s);
  studio_palette_text_input(s, query);
  return s->edit->palette_match_count &&
         studio_palette_key(s, SDLK_RETURN, SDL_KMOD_NONE) && !s->palette_open;
}

static bool reload_tileset(Studio *s, const char *root) {
  const MapPath map = path(root, "watch/forest.tmj");
  const MapPath tsx = path(root, "watch/ground.tsx");
  const MapPath png = path(root, "watch/grass.png");
  VERIFY(SDL_CopyFile(path(root, "forest.tmj").data, map.data));
  VERIFY(SDL_CopyFile(path(root, "empty.tsx").data, tsx.data));
  VERIFY(SDL_CopyFile(path(root, "grass.png").data, png.data));
  VERIFY(editor_map_import(s, path(root, "crowd.tmj").data));
  VERIFY(s->app.world_map && s->app.world_map->entity_count == 301);
  VERIFY(command(s, "@summit") && s->app.camera.position.x == 7.25f);
  VERIFY(editor_map_import(s, tsx.data));
  VERIFY(s->app.world_map && s->app.world_map->tile_count == 2);
  const SDL_Event drop = {
      .drop = {.type = SDL_EVENT_DROP_FILE, .data = map.data}};
  VERIFY(editor_event(s, drop));
  const MtMap2D *first = s->app.world_map;
  VERIFY(first && first->file_count == 3 && first->collider_count == 0);
  VERIFY(!mt_map_changed(first) && !studio_nav_blocked(s, 4 * 16 + 9));
  VERIFY(command(s, ">pause map watch") && s->edit->map_paused);
  VERIFY(SDL_CopyFile(path(root, "solid.tsx").data, tsx.data));
  VERIFY(mt_map_changed(first));
  editor_map_poll(s, 1000);
  VERIFY(s->app.world_map == first);
  VERIFY(command(s, ">resume map watch") && !s->edit->map_paused);
  editor_map_poll(s, 2000);
  const MtMap2D *next = s->app.world_map;
  VERIFY(next && next != first && next->collider_count == 2);
  VERIFY(studio_nav_blocked(s, 4 * 16 + 9));
  VERIFY(studio_map_solid_at(next, (MtVec2){9.5f, -0.5f}));
  VERIFY(!studio_map_solid_at(next, (MtVec2){10, -0.5f}));
  VERIFY(studio_collides_solid(&s->app, (MtVec2){1.5f, -0.5f}, (MtVec2){1, 1}));
  VERIFY(!studio_collides_solid(&s->app, (MtVec2){0, -0.5f}, (MtVec2){1, 1}));
  VERIFY(command(s, ">restore previous map") && first == s->app.world_map);
  VERIFY(!studio_nav_blocked(s, 4 * 16 + 9) && s->edit->map_paused);
  editor_map_poll(s, 3000);
  VERIFY(first == s->app.world_map);
  editor_map_restore(s);
  VERIFY(next == s->app.world_map && s->edit->map_paused);
  editor_map_toggle(s);

  const uint64_t saved = next->digest;
  VERIFY(SDL_SaveFile(map.data, "{\"layers\":", 10));
  editor_map_poll(s, 4000);
  VERIFY(s->edit->map_failed && next == s->app.world_map);
  VERIFY(SDL_CopyFile(path(root, "forest.tmj").data, map.data));
  VERIFY(SDL_CopyFile(path(root, "bad.png").data, png.data));
  editor_map_poll(s, 5000);
  VERIFY(s->edit->map_failed && next == s->app.world_map);
  VERIFY(SDL_CopyFile(path(root, "grass.png").data, png.data));
  editor_map_poll(s, 6000);
  VERIFY(!s->edit->map_failed && s->app.world_map->digest == saved);
  VERIFY(!mt_map_changed(s->app.world_map));
  VERIFY(command(s, "@lantern coins") && s->app.camera.position.x == -2.5f);
  VERIFY(s->app.camera.position.y == -0.5f);
  s->app.camera.position = (MtVec2){0};
  return true;
}

static bool preview_switch(Studio *s, const char *root) {
  const MtMap2D *link = s->app.world_map;
  const MapPath file = path(root, "game/scenes/empty.mtscene");
  const MapPath invalid = path(root, "game/scenes/bad.mtscene");
  VERIFY(SDL_CopyFile(s->scene_path, file.data));
  VERIFY(SDL_CopyFile(s->scene_path, invalid.data));
  VERIFY(
      SDL_SaveFile(path(root, "game/scenes/bad.mtscene.mtmap").data, "bad", 3));
  editor_command(s, MT_ECMD_TOGGLE_PLAY);
  VERIFY(s->app.playing && link == s->app.world_map);
  VERIFY(SDL_CopyFile(path(root, "second.tmj").data,
                      path(root, "watch/forest.tmj").data));
  VERIFY(mt_map_changed(link));
  editor_map_poll(s, 7000);
  VERIFY(!editor_map_import(s, path(root, "level.ldtk").data) &&
         s->app.world_map == link);
  VERIFY(!studio_sim_switch_runtime_scene(s, "bad") &&
         s->app.world_map == link);
  VERIFY(SDL_RemovePath(path(root, "game/scenes/bad.mtscene.mtmap").data));
  VERIFY(SDL_RemovePath(invalid.data));
  VERIFY(studio_sim_switch_runtime_scene(s, "empty") && !s->app.world_map);
  VERIFY(studio_sim_switch_runtime_scene(s, "main") && s->app.world_map &&
         s->app.world_map->digest == link->digest);
  editor_command(s, MT_ECMD_TOGGLE_PLAY);
  VERIFY(!s->app.playing && s->app.world_map == link && !studio_dirty(s));
  editor_map_poll(s, 8000);
  VERIFY(studio_dirty(s) && s->app.world_map->field_count == 2);
  VERIFY(s->app.world_map->fields[0].value.size == 3 &&
         !SDL_memcmp(s->app.world_map->fields[0].value.data, "125", 3));
  return true;
}

static bool build_scene(Studio *s, const char *root) {
  const MapPath watch = path(root, "watch");
  VERIFY(!SDL_GetPathInfo(watch.data, NULL) && SDL_CreateDirectory(watch.data));
  VERIFY(studio_new_project(s, path(root, "game").data, "Forest"));
  MtEditorNode hero = {
      .id = 10,
      .visible = true,
      .transform = {.translation = {-1.5f, -0.5f}, .scale = {1, 1}}};
  SDL_strlcpy(hero.name, "Hero", sizeof hero.name);
  SDL_strlcpy(hero.asset, "sprites/player.png", sizeof hero.asset);
  VERIFY(mt_editor_scene_add(&s->app.scene, hero) == MT_SUCCESS);
  s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                    .effect = SR_ACT_MOVE,
                                    .source_id = 10,
                                    .speed = 4.5f};
  s->studio_rule_count = 1;
  s->tiles.bg[0] = 4;
  studio_tiles_sync(s);
  VERIFY(editor_save_current(s) && !studio_dirty(s));

  const MapPath file = path(root, "level.ldtk");
  SDL_Event dialog = {.user = {.type = editor_dialog_event_type(),
                               .code = 3,
                               .data1 = SDL_strdup(file.data)}};
  VERIFY(dialog.user.data1 && editor_event(s, dialog));
  VERIFY(s->app.world_map && s->app.world_map->layer_count == 2);
  VERIFY(s->app.world_map->file_count == 2 &&
         s->app.world_map->tile_count == 2 &&
         s->app.world_map->tiles[1].source.x == 16 &&
         s->app.world_map->tiles[1].image == 1);
  VERIFY(s->app.world_map->collider_count == 1 &&
         s->app.world_map->field_count == 1);
  VERIFY(studio_dirty(s) && command(s, ">remove imported map"));
  VERIFY(!s->world && !s->app.world_map && !studio_dirty(s));
  editor_map_restore(s);
  VERIFY(s->app.world_map && editor_save_current(s));
  VERIFY(editor_load_current(s) && !mt_map_path(s->app.world_map) &&
         s->app.world_map && s->app.world_map->colliders[0].group == 7);
  editor_map_remove(s);
  VERIFY(editor_save_current(s) && editor_load_current(s) && !s->app.world_map);

  VERIFY(reload_tileset(s, root));
  VERIFY(editor_save_current(s) && !studio_dirty(s));
  VERIFY(preview_switch(s, root));
  VERIFY(s->tiles.bg[0] == 4 && s->app.scene.count == 1);
  VERIFY(editor_save_current(s) && !studio_dirty(s));
  s->show_camera_bounds = false;
  s->app.camera = (MtCamera2){.zoom = 40};
  s->show_colliders = true;
  VERIFY(studio_test_capture_png(s, path(root, "studio.png").data));
  VERIFY(!s->ui_clipped_count);
  studio_palette_open(s);
  studio_palette_text_input(s, "@lantern");
  VERIFY(studio_test_capture_png(s, path(root, "palette.png").data));
  VERIFY(!s->ui_clipped_count && s->edit->palette_match_count >= 3);
  studio_palette_close(s);
  printf("MAP_IMPORT_OK width=%u live=1 rollback=1 scene_switch=1 clipped=0\n",
         s->app.width);
  return true;
}

static bool reopen_scene(Studio *s, const char *root) {
  const MtMap2D *map = s->app.world_map;
  VERIFY(map && !mt_map_path(map) && !studio_dirty(s));
  VERIFY(map->tile_count == 10 && map->file_count == 3 &&
         map->layer_count == 2 && map->entity_count == 1 &&
         map->field_count == 2 && map->collider_count == 2);
  VERIFY(s->tiles.bg[0] == 4 && map->fields[0].value.size == 3 &&
         !SDL_memcmp(map->fields[0].value.data, "125", 3));
  const MtMapSpan title = map->fields[1].value;
  static const char original[] = "\"Fener \xf0\x9f\x8c\xbf\"";
  VERIFY(title.size == sizeof original - 1 &&
         !SDL_memcmp(title.data, original, title.size));
  char caption[32];
  studio_map_caption(title, caption, sizeof caption);
  VERIFY(!SDL_strcmp(caption, "\"Fener U+1F33F\""));
  studio_map_caption(title, caption, 10);
  VERIFY(!SDL_strcmp(caption, "\"Fener "));
  s->sky = true;
  s->home_zoom = 40;
  s->app.camera = (MtCamera2){.zoom = 40};
  s->live_debugger.show_nav_grid = false;
  s->live_debugger.show_camera_bounds = false;
  s->show_colliders = false;
  VERIFY(studio_runtime_start_play(s));
  for (int i = 0; i < 60; ++i) {
    studio_input_map_begin_frame(&s->input_map);
    studio_input_map_apply_key(&s->input_map, SDL_SCANCODE_RIGHT, true);
    VERIFY(studio_project_advance(s, STUDIO_TICK_NS, 1, 0));
  }
  const float x = s->app.preview.runtime.nodes[0].transform.translation.x;
  VERIFY(x > 0.4f && x < 0.6f);
  VERIFY(studio_write_runtime_state(s, 60, path(root, "studio.state").data));
  VERIFY(studio_test_capture_world(s, &s->app.preview.runtime,
                                   (MtRect){0, 0, 640, 360},
                                   path(root, "game.png").data));
  printf("MAP_REOPEN_OK fields=2 colliders=2 hero_x=%.3f\n", (double)x);
  return true;
}

bool studio_check_map_import(Studio *s, bool reopen, const char *dir) {
  return reopen ? reopen_scene(s, dir) : build_scene(s, dir);
}
