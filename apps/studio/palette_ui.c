#include "editor_internal.h"
#include "widgets.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
  PAL_CMD_SCRIPT = 1,
  PAL_CMD_HUB = 2,
  PAL_CMD_SAVE = 3,
  PAL_CMD_PLAY = 4,
  PAL_CMD_ADD_NODE = 5,
  PAL_CMD_UNDO = 6,
  PAL_CMD_REDO = 7,
  PAL_CMD_DIAG = 8,
  PAL_CMD_CONSOLE = 9,
  PAL_CMD_FRAME = 10,
  PAL_CMD_RESET_LAYOUT = 11,
  PAL_CMD_MAP_IMPORT,
  PAL_CMD_MAP_TOGGLE,
  PAL_CMD_MAP_RESTORE,
  PAL_CMD_MAP_REMOVE,
  PAL_SET_GRID = 100,
  PAL_SET_SNAP = 101,
  PAL_SET_GIZMO = 102,
  PAL_SET_PERF = 103,
  PAL_SET_TRACE = 104,
  PAL_SET_CAM_BOUNDS = 105,
  PAL_HELP_KEYS = 200,
  PAL_HELP_ABOUT = 201,
  PAL_HELP_PREFIX = 202,
  PAL_VISIBLE_ROWS = 8
};

typedef struct {
  MtPaletteCategory category;
  int32_t id;
  int32_t extra;
  const char *label;
  const char *detail;
} PalAddSpec;

static void pal_add(Studio *s, PalAddSpec spec) {
  if (s->edit->palette_item_count >= (size_t)MT_PALETTE_MAX_ITEMS)
    return;
  MtPaletteItem *it = &s->edit->palette_items[s->edit->palette_item_count++];
  it->category = spec.category;
  it->id = spec.id;
  it->extra = spec.extra;
  SDL_strlcpy(it->label, spec.label ? spec.label : "", sizeof(it->label));
  SDL_strlcpy(it->detail, spec.detail ? spec.detail : "", sizeof(it->detail));
  /* A narrow @ query must also reach entities beyond the first 256 items. */
  if (s->app.world_map && s->edit->palette_query[0] == '@') {
    MtPaletteMatch match;
    if (!mt_palette_filter(
            (MtPaletteFilterSpec){.items = it,
                                  .item_count = 1,
                                  .query = s->edit->palette_query,
                                  .out_matches = &match,
                                  .max_matches = 1}))
      --s->edit->palette_item_count;
  }
}

/* Leave space for both halves of a field and truncate only at glyph
 * boundaries so a long object name never hides the field completely. */
static void pal_map_pair(const char *key, MtMapSpan value, bool label,
                         char *out, size_t capacity) {
  studio_map_caption((MtMapSpan){key, SDL_strlen(key)}, out, capacity / 2);
  SDL_strlcat(out, label ? " / " : " = ", capacity);
  const size_t used = SDL_strlen(out);
  studio_map_caption(value, out + used, capacity - used);
}

static void pal_rebuild_items(Studio *s) {
  s->edit->palette_item_count = 0U;
  /* Commands ('>') */
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_SCRIPT,
                          .label = "Open Script Editor",
                          .detail = "Ctrl+Shift+S"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_HUB,
                          .label = "Open Project Hub",
                          .detail = "Ctrl+Shift+H"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_SAVE,
                          .label = "Save Scene",
                          .detail = "S"});
  pal_add(
      s, (PalAddSpec){.category = MT_PAL_COMMAND,
                      .id = PAL_CMD_PLAY,
                      .label = s->app.playing ? "Stop Preview" : "Play Preview",
                      .detail = "Space"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_ADD_NODE,
                          .label = "Add Scene Object",
                          .detail = "N"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_UNDO,
                          .label = "Undo",
                          .detail = "Z"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_REDO,
                          .label = "Redo",
                          .detail = "Y"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_DIAG,
                          .label = "Focus Diagnostics",
                          .detail = "Shift+F7"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_CONSOLE,
                          .label = "Toggle Console",
                          .detail = "F7"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_FRAME,
                          .label = "Frame Scene",
                          .detail = "F"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                          .id = PAL_CMD_RESET_LAYOUT,
                          .label = "Reset Layout",
                          .detail = "F8"});

  if (!s->app.playing) {
    pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                            .id = PAL_CMD_MAP_IMPORT,
                            .label = "Import Map...",
                            .detail = "LDtk / Tiled (TMJ, TSX)"});
    if (mt_map_path(s->app.world_map))
      pal_add(s,
              (PalAddSpec){.category = MT_PAL_COMMAND,
                           .id = PAL_CMD_MAP_TOGGLE,
                           .label = s->edit->map_paused ? "Resume Map Watch"
                                                        : "Pause Map Watch",
                           .detail = mt_map_source(s->app.world_map, 0).name});
    if (s->edit->map_history)
      pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                              .id = PAL_CMD_MAP_RESTORE,
                              .label = "Restore Previous Map",
                              .detail = "Pauses live changes"});
    if (s->app.world_map)
      pal_add(s, (PalAddSpec){.category = MT_PAL_COMMAND,
                              .id = PAL_CMD_MAP_REMOVE,
                              .label = "Remove Imported Map",
                              .detail = "Keep painted tiles"});
  }

  /* Scene Nodes ('@') */
  for (size_t i = 0U; i < s->app.scene.count; ++i) {
    char d[MT_PALETTE_DETAIL_MAX] = {0};
    SDL_snprintf(d, sizeof(d), "node #%llu",
                 (unsigned long long)s->app.scene.nodes[i].id);
    pal_add(s, (PalAddSpec){.category = MT_PAL_NODE,
                            .id = (int32_t)i,
                            .label = s->app.scene.nodes[i].name,
                            .detail = d});
  }

  /* Project Assets ('#') */
  for (int i = 0; i < s->count; ++i) {
    pal_add(s, (PalAddSpec){.category = MT_PAL_ASSET,
                            .id = i,
                            .label = s->media[i].name,
                            .detail = s->media[i].path});
  }

  /* Settings (',') */
  pal_add(s, (PalAddSpec){.category = MT_PAL_SETTING,
                          .id = PAL_SET_GRID,
                          .label = "Toggle Grid",
                          .detail = s->grid ? "ON" : "OFF"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_SETTING,
                          .id = PAL_SET_SNAP,
                          .label = "Toggle Snap to Grid",
                          .detail = s->app.grid_snap ? "ON" : "OFF"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_SETTING,
                          .id = PAL_SET_GIZMO,
                          .label = "Toggle Selection Gizmo",
                          .detail = s->hide_gizmo ? "OFF" : "ON"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_SETTING,
                          .id = PAL_SET_PERF,
                          .label = "Toggle Performance HUD",
                          .detail = s->show_perf_hud ? "ON" : "OFF"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_SETTING,
                          .id = PAL_SET_TRACE,
                          .label = "Toggle Rule Trace",
                          .detail = s->rule_trace_enabled ? "ON" : "OFF"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_SETTING,
                          .id = PAL_SET_CAM_BOUNDS,
                          .label = "Toggle Camera Bounds",
                          .detail = s->show_camera_bounds ? "ON" : "OFF"});

  /* Help Topics ('?') */
  pal_add(s, (PalAddSpec){.category = MT_PAL_HELP,
                          .id = PAL_HELP_KEYS,
                          .label = "Keyboard Shortcuts",
                          .detail = "W/E/R, S, Z/Y, Space, Ctrl+K"});
  pal_add(s, (PalAddSpec){.category = MT_PAL_HELP,
                          .id = PAL_HELP_ABOUT,
                          .label = "About Mathot 2D Editor",
                          .detail = mt_version()});
  pal_add(s, (PalAddSpec){.category = MT_PAL_HELP,
                          .id = PAL_HELP_PREFIX,
                          .label = "Palette Prefix Filters",
                          .detail = "> Cmd  @ Node  # Asset  , Set  ? Help"});

  const MtMap2D *map = s->app.world_map;
  if (!map || s->app.playing)
    return;
  for (uint32_t i = 0; i < map->entity_count &&
                       s->edit->palette_item_count < MT_PALETTE_MAX_ITEMS;
       ++i) {
    const MtMapEntity *obj = &map->entities[i];
    const char *raw = *obj->name ? obj->name : obj->type;
    char name[MT_PALETTE_LABEL_MAX];
    studio_map_caption((MtMapSpan){raw, SDL_strlen(raw)}, name, sizeof name);
    char detail[MT_PALETTE_DETAIL_MAX], type[MT_PALETTE_LABEL_MAX];
    studio_map_caption((MtMapSpan){obj->type, SDL_strlen(obj->type)}, type,
                       sizeof type);
    SDL_snprintf(detail, sizeof detail, "Map / %s / %u fields",
                 *type ? type : "Object", obj->field_count);
    pal_add(s, (PalAddSpec){.category = MT_PAL_NODE,
                            .id = (int32_t)i,
                            .extra = 1,
                            .label = *name ? name : obj->id,
                            .detail = detail});
    for (uint32_t j = 0; j < obj->field_count &&
                         s->edit->palette_item_count < MT_PALETTE_MAX_ITEMS;
         ++j) {
      const MtMapField *f = &map->fields[obj->first_field + j];
      char label[MT_PALETTE_LABEL_MAX];
      pal_map_pair(*name ? name : obj->id,
                   (MtMapSpan){f->name, SDL_strlen(f->name)}, true, label,
                   sizeof label);
      pal_map_pair(f->type, f->value, false, detail, sizeof detail);
      pal_add(s, (PalAddSpec){.category = MT_PAL_NODE,
                              .id = (int32_t)i,
                              .extra = 1,
                              .label = label,
                              .detail = detail});
    }
  }
}

static void pal_refilter(Studio *s) {
  if (s->app.world_map)
    pal_rebuild_items(s);
  s->edit->palette_match_count = mt_palette_filter((MtPaletteFilterSpec){
      .items = s->edit->palette_items,
      .item_count = s->edit->palette_item_count,
      .query = s->edit->palette_query,
      .out_matches = s->edit->palette_matches,
      .max_matches = (size_t)MT_PALETTE_MAX_ITEMS,
  });
  s->edit->palette_selected = 0;
  s->edit->palette_scroll = 0;
}

void studio_palette_init(Studio *s) {
  if (!s || !s->edit)
    return;
  s->edit->palette_item_count = 0U;
  s->edit->palette_match_count = 0U;
  s->edit->palette_query[0] = '\0';
  s->edit->palette_selected = 0;
  s->edit->palette_scroll = 0;
  s->edit->palette_drawn = false;
}

void studio_palette_open(Studio *s) {
  if (!s || !s->edit)
    return;
  s->shell_menu = 0;
  s->searching_tree = false;
  s->searching_assets = false;
  if (s->editing)
    editor_finish_edit(s, false);
  s->palette_open = true;
  s->edit->palette_query[0] = '\0';
  if (!s->app.world_map)
    pal_rebuild_items(s);
  pal_refilter(s);
  if (s->window)
    (void)SDL_StartTextInput(s->window);
}

void studio_palette_close(Studio *s) {
  if (!s || !s->edit)
    return;
  s->palette_open = false;
  if (s->window && !s->script_open && !s->editing && !s->searching_tree &&
      !s->searching_assets)
    (void)SDL_StopTextInput(s->window);
}

void studio_palette_toggle(Studio *s) {
  if (!s)
    return;
  if (s->palette_open)
    studio_palette_close(s);
  else
    studio_palette_open(s);
}

static void pal_exec_item(Studio *s, MtPaletteItem it) {
  studio_palette_close(s);
  switch (it.category) {
  case MT_PAL_COMMAND:
    switch (it.id) {
    case PAL_CMD_SCRIPT:
      studio_script_open(s);
      break;
    case PAL_CMD_HUB:
      studio_hub_open(s);
      break;
    case PAL_CMD_SAVE:
      editor_command(s, MT_ECMD_SAVE_SCENE);
      break;
    case PAL_CMD_PLAY:
      editor_command(s, MT_ECMD_TOGGLE_PLAY);
      break;
    case PAL_CMD_ADD_NODE:
      editor_command(s, MT_ECMD_ADD_NODE);
      break;
    case PAL_CMD_UNDO:
      editor_command(s, MT_ECMD_UNDO);
      break;
    case PAL_CMD_REDO:
      editor_command(s, MT_ECMD_REDO);
      break;
    case PAL_CMD_DIAG:
      editor_focus_diagnostics(s);
      break;
    case PAL_CMD_CONSOLE:
      editor_toggle_shell_log(s);
      break;
    case PAL_CMD_FRAME:
      editor_frame_scene(s);
      break;
    case PAL_CMD_RESET_LAYOUT:
      editor_toggle_shell_panel(s, 8);
      break;
    case PAL_CMD_MAP_IMPORT:
      editor_map_dialog(s);
      break;
    case PAL_CMD_MAP_TOGGLE:
      editor_map_toggle(s);
      break;
    case PAL_CMD_MAP_RESTORE:
      editor_map_restore(s);
      break;
    case PAL_CMD_MAP_REMOVE:
      editor_map_remove(s);
      break;
    default:
      break;
    }
    break;
  case MT_PAL_NODE:
    if (it.extra) {
      const MtMap2D *map = s->app.world_map;
      if (map && (uint32_t)it.id < map->entity_count && !s->app.playing) {
        const MtRect r = map->entities[it.id].rect;
        s->script_open = false;
        s->hub_open = false;
        s->app.camera.position =
            (MtVec2){r.x + r.width * 0.5f, r.y + r.height * 0.5f};
        studio_status(s, it.detail);
      }
    } else if (it.id >= 0 && (size_t)it.id < s->app.scene.count) {
      s->script_open = false;
      s->hub_open = false;
      studio_sel_clear(s);
      s->app.selected = (size_t)it.id;
      s->row = it.id;
      s->app.camera.position = s->app.scene.nodes[it.id].transform.translation;
      s->reveal_tree_selection = true;
      char msg[128] = {0};
      SDL_snprintf(msg, sizeof(msg), "Selected node: %s",
                   s->app.scene.nodes[it.id].name);
      studio_status(s, msg);
    }
    break;
  case MT_PAL_ASSET:
    if (it.id >= 0 && it.id < s->count) {
      s->selected_asset = it.id;
      s->show_log = false;
      s->hide_bottom = false;
      s->filter = s->media[it.id].audio ? 2 : 1;
      studio_apply_layout(s);
      char msg[128] = {0};
      SDL_snprintf(msg, sizeof(msg), "Focused asset: %s", s->media[it.id].name);
      studio_status(s, msg);
    }
    break;
  case MT_PAL_SETTING:
    switch (it.id) {
    case PAL_SET_GRID:
      s->grid = !s->grid;
      studio_status(s, s->grid ? "Grid shown." : "Grid hidden.");
      break;
    case PAL_SET_SNAP:
      editor_command(s, MT_ECMD_TOGGLE_SNAP);
      break;
    case PAL_SET_GIZMO:
      s->hide_gizmo = !s->hide_gizmo;
      studio_status(s, s->hide_gizmo ? "Selection gizmo hidden."
                                     : "Selection gizmo shown.");
      break;
    case PAL_SET_PERF:
      editor_toggle_shell_panel(s, 1);
      break;
    case PAL_SET_TRACE:
      s->rule_trace_enabled = !s->rule_trace_enabled;
      break;
    case PAL_SET_CAM_BOUNDS:
      s->show_camera_bounds = !s->show_camera_bounds;
      break;
    default:
      break;
    }
    break;
  case MT_PAL_HELP:
    if (it.id == PAL_HELP_KEYS) {
      studio_status(
          s, "Shortcuts: Ctrl+K Palette, Ctrl+Shift+S Script, W/E/R Gizmo.");
    } else if (it.id == PAL_HELP_ABOUT) {
      char ver[128] = {0};
      SDL_snprintf(ver, sizeof(ver), "mathot 2D Editor · v%s · Obsidian Dark",
                   mt_version());
      studio_status(s, ver);
    } else {
      studio_status(s,
                    "Prefixes: > Command  @ Node  # Asset  , Setting  ? Help");
    }
    break;
  }
}

static const char *cat_tag(MtPaletteCategory cat) {
  switch (cat) {
  case MT_PAL_COMMAND:
    return "CMD";
  case MT_PAL_NODE:
    return "NOD";
  case MT_PAL_ASSET:
    return "AST";
  case MT_PAL_SETTING:
    return "SET";
  case MT_PAL_HELP:
  default:
    return "HLP";
  }
}

void studio_palette_draw(Studio *s) {
  if (!s || !s->edit || !s->palette_open)
    return;
  const StudioTheme *th = studio_theme_current();
  const float sw = (float)s->app.width;
  const float sh = (float)s->app.height;
  s->hit_count = 0;

  studio_ui_box_alpha(s, studio_ui_area(0.0f, 0.0f, sw, sh), th->background,
                      th->scrim_alpha);

  const float cw = fminf(sw - 32.0f, 620.0f);
  const float row_h = 30.0f;
  const int vis =
      (int)SDL_min(s->edit->palette_match_count, (size_t)PAL_VISIBLE_ROWS);
  const float list_h = vis > 0 ? (float)vis * row_h : 34.0f;
  const float ch = 76.0f + list_h;
  const float cx = floorf((sw - cw) * 0.5f);
  const float cy = floorf(fmaxf(52.0f, (sh - ch) * 0.28f));

  const MtRect card = studio_ui_area(cx, cy, cw, ch);
  studio_ui_rounded_framed(s, card, th->radius_card, th->panel, th->focus);
  studio_ui_left_accent_bar(s, card, th->focus);

  /* Search input bar. */
  const MtRect qbox = studio_ui_area(cx + 10.0f, cy + 10.0f, cw - 72.0f, 30.0f);
  studio_ui_focus_framed(s, qbox, th->radius_control, th->background);
  studio_ui_search_icon(s, qbox.x + 8.0f, qbox.y + 8.0f, th->text_secondary);
  studio_ui_label(s, qbox.x + 28.0f, qbox.y + 15.0f, 0,
                  s->edit->palette_query[0] ? th->text_primary : th->text_muted,
                  s->edit->palette_query[0]
                      ? s->edit->palette_query
                      : "Search commands, nodes, assets...",
                  qbox.width - 36.0f);
  studio_ui_button(s, studio_ui_area(cx + cw - 56.0f, cy + 10.0f, 46.0f, 30.0f),
                   PALETTE_CLOSE, 0, -1, "Esc", false);

  studio_ui_label(s, cx + 12.0f, cy + 54.0f, 0, th->text_muted,
                  "> Cmd   @ Node   # Asset   , Setting   ? Help", cw - 24.0f);
  studio_ui_box(s, studio_ui_area(cx + 8.0f, cy + 65.0f, cw - 16.0f, 1.0f),
                th->separator);

  const float ly = cy + 70.0f;
  if (s->edit->palette_match_count == 0U) {
    studio_ui_label(s, cx + 14.0f, ly + 17.0f, 0, th->text_muted,
                    "No matching items.", cw - 28.0f);
  } else {
    const int total = (int)s->edit->palette_match_count;
    const int max_scr = SDL_max(0, total - PAL_VISIBLE_ROWS);
    s->edit->palette_scroll = SDL_clamp(s->edit->palette_scroll, 0, max_scr);
    for (int i = 0; i < PAL_VISIBLE_ROWS && i + s->edit->palette_scroll < total;
         ++i) {
      const int midx = i + s->edit->palette_scroll;
      const MtPaletteMatch m = s->edit->palette_matches[midx];
      const MtPaletteItem it = s->edit->palette_items[m.item_index];
      const MtRect rr = studio_ui_area(cx + 8.0f, ly + (float)i * row_h,
                                       cw - 16.0f, row_h - 2.0f);
      const bool sel = (midx == s->edit->palette_selected);
      const bool hov = studio_ui_hot(s, rr, PALETTE_SELECT, midx);
      if (sel) {
        studio_ui_rounded_framed(s, rr, th->radius_control, th->focus_tint,
                                 th->focus);
        studio_ui_left_accent_bar(s, rr, th->focus);
      } else if (hov) {
        studio_ui_rounded_box_alpha(s, rr, th->radius_control, th->hover, 1.0f);
      }
      studio_ui_rounded_framed(
          s, studio_ui_area(rr.x + 8.0f, rr.y + 5.0f, 40.0f, 18.0f), 3.0f,
          th->surface, th->border);
      studio_ui_label_ui(
          s, rr.x + 12.0f, rr.y + 14.0f, 0,
          sel ? th->text_primary : th->text_secondary,
          it.category == MT_PAL_NODE && it.extra ? "MAP" : cat_tag(it.category),
          34.0f);
      char ltxt[80] = {0};
      SDL_snprintf(ltxt, sizeof(ltxt), "%s%s", sel ? "> " : "", it.label);
      const float detail_w =
          it.category == MT_PAL_NODE && it.extra ? 224.0f : 150.0f;
      studio_ui_label(s, rr.x + 56.0f, rr.y + 14.0f, sel ? 1 : 0,
                      th->text_primary, ltxt,
                      fmaxf(60.0f, rr.width - detail_w - 68.0f));
      if (it.detail[0] != '\0')
        studio_ui_label_right(s, rr.x + rr.width - 10.0f, rr.y + 14.0f, 0,
                              sel ? th->text_secondary : th->text_muted,
                              it.detail, detail_w);
    }
  }
  s->edit->palette_drawn = true;
}

bool studio_palette_activate(Studio *s, Hit h) {
  if (!s || !s->edit)
    return false;
  switch (h.action) {
  case PALETTE_OPEN:
    studio_palette_open(s);
    return true;
  case PALETTE_CLOSE:
    studio_palette_close(s);
    return true;
  case PALETTE_SELECT:
    if (h.index >= 0 && (size_t)h.index < s->edit->palette_match_count) {
      const size_t idx = s->edit->palette_matches[h.index].item_index;
      pal_exec_item(s, s->edit->palette_items[idx]);
    }
    return true;
  default:
    return false;
  }
}

bool studio_palette_key(Studio *s, SDL_Keycode code, SDL_Keymod mod) {
  (void)mod;
  if (!s || !s->edit || !s->palette_open)
    return false;
  const int total = (int)s->edit->palette_match_count;
  if (code == SDLK_ESCAPE) {
    studio_palette_close(s);
    return true;
  }
  if (code == SDLK_RETURN || code == SDLK_KP_ENTER) {
    if (total > 0 && s->edit->palette_selected >= 0 &&
        s->edit->palette_selected < total) {
      const size_t idx =
          s->edit->palette_matches[s->edit->palette_selected].item_index;
      pal_exec_item(s, s->edit->palette_items[idx]);
    } else {
      studio_palette_close(s);
    }
    return true;
  }
  if (code == SDLK_DOWN && total > 0) {
    s->edit->palette_selected = (s->edit->palette_selected + 1) % total;
    if (s->edit->palette_selected >= s->edit->palette_scroll + PAL_VISIBLE_ROWS)
      s->edit->palette_scroll =
          s->edit->palette_selected - PAL_VISIBLE_ROWS + 1;
    if (s->edit->palette_selected < s->edit->palette_scroll)
      s->edit->palette_scroll = s->edit->palette_selected;
    return true;
  }
  if (code == SDLK_UP && total > 0) {
    s->edit->palette_selected = (s->edit->palette_selected - 1 + total) % total;
    if (s->edit->palette_selected < s->edit->palette_scroll)
      s->edit->palette_scroll = s->edit->palette_selected;
    if (s->edit->palette_selected >= s->edit->palette_scroll + PAL_VISIBLE_ROWS)
      s->edit->palette_scroll =
          s->edit->palette_selected - PAL_VISIBLE_ROWS + 1;
    return true;
  }
  if (code == SDLK_BACKSPACE) {
    size_t n = SDL_strlen(s->edit->palette_query);
    if (n > 0U) {
      do {
        --n;
      } while (n > 0U &&
               ((unsigned char)s->edit->palette_query[n] & 0xC0U) == 0x80U);
      s->edit->palette_query[n] = '\0';
      pal_refilter(s);
    }
    return true;
  }
  return true;
}

void studio_palette_text_input(Studio *s, const char *text) {
  if (!s || !s->edit || !s->palette_open || !text || text[0] == '\0')
    return;
  if (SDL_strlen(s->edit->palette_query) + SDL_strlen(text) <
      sizeof(s->edit->palette_query)) {
    SDL_strlcat(s->edit->palette_query, text, sizeof(s->edit->palette_query));
    pal_refilter(s);
  }
}

void studio_palette_wheel(Studio *s, int dir) {
  if (!s || !s->edit || !s->palette_open)
    return;
  const int total = (int)s->edit->palette_match_count;
  const int max_scr = SDL_max(0, total - PAL_VISIBLE_ROWS);
  s->edit->palette_scroll =
      SDL_clamp(s->edit->palette_scroll + dir, 0, max_scr);
}

static bool push_pal_text(const char *txt) {
  SDL_Event ev = {.text = {.type = SDL_EVENT_TEXT_INPUT, .text = txt}};
  return SDL_PushEvent(&ev);
}

static bool push_pal_key(SDL_Keycode key, SDL_Keymod mod) {
  SDL_Event ev = {
      .key = {.type = SDL_EVENT_KEY_DOWN, .key = key, .mod = mod, .down = 1}};
  return SDL_PushEvent(&ev);
}

bool studio_check_script_palette(Studio *s, int step, const char *tmp_dir,
                                 bool compact) {
  if (!s || !s->edit || !tmp_dir || tmp_dir[0] == '\0')
    return false;
  char saved_path[1024] = {0};
  SDL_snprintf(saved_path, sizeof(saved_path), "%s/main.mt2", tmp_dir);

  switch (step) {
  case 0:
    if (s->palette_open || s->script_open || s->ui_clipped_count != 0)
      return false;
    return push_pal_key(SDLK_K, SDL_KMOD_CTRL);
  case 1:
    if (!s->palette_open || !s->edit->palette_drawn || s->ui_clipped_count != 0)
      return false;
    return push_pal_text(">script") && push_pal_key(SDLK_RETURN, SDL_KMOD_NONE);
  case 2:
    if (!s->script_open || s->palette_open || !s->edit->script_drawn ||
        s->ui_clipped_count != 0 || !s->edit->script_sess.compile_ok ||
        s->edit->script_sess.last_compile_ms >= 50.0)
      return false;
    return studio_test_click(s, SCRIPT_BP_TOGGLE, 7);
  case 3:
    if (!mt_script_session_has_bp(&s->edit->script_sess, 7U) ||
        s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, SCRIPT_DEBUG, 0);
  case 4:
    if (!s->edit->script_sess.debugging ||
        s->edit->script_sess.active_line != 7U ||
        s->edit->script_sess.stack_count != 1U || s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, SCRIPT_STEP_INTO, 0);
  case 5:
    if (!s->edit->script_sess.debugging ||
        s->edit->script_sess.active_line != 3U ||
        s->edit->script_sess.stack_count != 2U ||
        s->edit->script_sess.local_count < 1U || s->ui_clipped_count != 0)
      return false;
    return studio_test_click(s, SCRIPT_STEP_OUT, 0);
  case 6: {
    if (!s->edit->script_sess.debugging ||
        s->edit->script_sess.active_line != 8U ||
        s->edit->script_sess.stack_count != 1U)
      return false;
    (void)studio_script_activate(s, (Hit){.action = SCRIPT_DEBUG});
    if (s->edit->script_sess.debugging || s->edit->script_sess.vm.result != 25)
      return false;
    /* Compile error -> clickable diagnostic jump back to line 1. */
    const char *bad_src = "let bad: int = 1.5;\n";
    if (mt_script_doc_set_text(&s->edit->script_doc, bad_src,
                               SDL_strlen(bad_src)) != MT_SUCCESS)
      return false;
    (void)studio_script_activate(s, (Hit){.action = SCRIPT_RUN});
    if (s->edit->script_sess.compile_ok || s->edit->diag_count < 1 ||
        s->edit->diags[s->edit->diag_count - 1].script_line != 1U ||
        s->log_script_lines[0] != 1U)
      return false;
    s->script_open = false;
    if (!editor_jump_to_diag(s, s->edit->diag_count - 1) || !s->script_open)
      return false;
    MtScriptPos cpos = {0};
    return mt_script_doc_cursor_pos(&s->edit->script_doc, &cpos) ==
               MT_SUCCESS &&
           cpos.line == 1U;
  }
  case 7: {
    if (!s->non_color_error_drawn || s->ui_clipped_count != 0)
      return false;
    const char *good_src = "let total: int = 10;\nreturn total;\n";
    if (mt_script_doc_set_text(&s->edit->script_doc, good_src,
                               SDL_strlen(good_src)) != MT_SUCCESS)
      return false;
    SDL_strlcpy(s->edit->script_find_buf, "total",
                sizeof(s->edit->script_find_buf));
    SDL_strlcpy(s->edit->script_replace_buf, "score",
                sizeof(s->edit->script_replace_buf));
    (void)studio_script_activate(s, (Hit){.action = SCRIPT_REPLACE_ALL});
    char mat[128] = {0};
    if (mt_script_doc_materialize(&s->edit->script_doc,
                                  (MtScriptMaterializeSpec){
                                      .out_buf = mat,
                                      .cap = sizeof(mat),
                                  }) != MT_SUCCESS ||
        SDL_strstr(mat, "score") == NULL || SDL_strstr(mat, "total") != NULL)
      return false;
    SDL_strlcpy(s->edit->script_doc.path, saved_path,
                sizeof(s->edit->script_doc.path));
    (void)studio_script_activate(s, (Hit){.action = SCRIPT_SAVE});
    if (!SDL_GetPathInfo(saved_path, NULL))
      return false;
    studio_script_close(s);
    return push_pal_key(SDLK_K, SDL_KMOD_CTRL);
  }
  case 8: {
    if (!s->palette_open || s->ui_clipped_count != 0)
      return false;
    studio_palette_text_input(s, "@");
    if (s->edit->palette_match_count == 0U)
      return false;
    (void)studio_palette_key(s, SDLK_RETURN, SDL_KMOD_NONE);
    if (s->palette_open || s->app.selected >= s->app.scene.count)
      return false;
    printf("SCRIPT_PALETTE_TEST_OK compact=%d compile_ms=%.2f bp=1 "
           "step_into=1 step_out=1 diag_jump=1 find_rep=1 saved=1 "
           "palette_node=1 clipped=%d\n",
           compact ? 1 : 0, s->edit->script_sess.last_compile_ms,
           s->ui_clipped_count);
    fflush(stdout);
    return true;
  }
  default:
    return false;
  }
}
