#include "editor_internal.h"
#include "outliner.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void editor_cmd_prune_multi_sel(Studio *s) {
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
          !editor_node_locked(s, id)) {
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
void editor_cmd_reconcile_selection(Studio *s, uint64_t preferred_id) {
  editor_cmd_prune_multi_sel(s);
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
      !editor_cmd_find_node_by_id(&s->app.scene, s->anim_preview_node_id)) {
    s->anim_playing = false;
    s->anim_preview_node_id = 0U;
  }
}

bool editor_node_is_descendant_of(const MtEditorScene *sc, uint64_t node_id,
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

bool editor_node_has_selected_ancestor(const Studio *s, uint64_t node_id) {
  const MtEditorScene *sc = &s->app.scene;
  for (size_t i = 0; i < sc->count; ++i) {
    const MtEditorNode *anc = &sc->nodes[i];
    if (!anc->visible || editor_node_locked(s, anc->id))
      continue;
    if (studio_is_selected(s, anc->id) &&
        editor_node_is_descendant_of(sc, node_id, anc->id))
      return true;
  }
  return false;
}

void editor_toggle_select_index(Studio *s, size_t idx) {
  if (idx >= s->app.scene.count)
    return;
  const MtEditorNode *target = &s->app.scene.nodes[idx];
  const bool was_in_multi = studio_is_selected(s, target->id);
  if (!was_in_multi) {
    if (!target->visible) {
      studio_status(s, "Cannot add hidden object to selection.");
      return;
    }
    if (editor_node_locked(s, target->id)) {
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

static bool tree_group_eligible(const Studio *s, const MtEditorNode *node) {
  return node->visible && studio_node_layer_visible(s, node->id) &&
         !editor_node_locked(s, node->id);
}

// direction == 0 aramadan sonra ilk eşleşmeyi seçer.
void editor_focus_tree(Studio *s, int direction, bool extend) {
  if (s->app.playing)
    return;
  const MtEditorScene *scene = &s->app.scene;
  const int count = studio_tree_rows(s, scene);
  if (count <= 0) {
    if (count < 0)
      studio_status(s, "Unable to build the scene tree.");
    else if (direction == 0)
      studio_status(s, "No matching objects.");
    return;
  }
  const TreeWorkspace *rows = s->tree_workspace;
  int current = -1;
  if (direction != 0) {
    for (int i = 0; i < count; ++i) {
      if ((size_t)rows[i].row.index == s->app.selected) {
        current = i;
        break;
      }
    }
  }
  int row = current;
  for (int i = 0; i < count; ++i) {
    if (direction < 0)
      row = row <= 0 ? count - 1 : row - 1;
    else
      row = row == count - 1 ? 0 : row + 1;
    const size_t next = (size_t)rows[row].row.index;
    const MtEditorNode *node = &scene->nodes[next];
    if (!extend) {
      studio_sel_clear(s);
      s->app.selected = next;
    } else {
      if (row == current || !tree_group_eligible(s, node))
        continue;
      if (current < 0 ||
          !tree_group_eligible(s, &scene->nodes[s->app.selected])) {
        studio_sel_clear(s);
        s->app.selected = next;
      } else if (studio_is_selected(s, node->id)) {
        s->app.selected = next;
      } else {
        if (!studio_reserve_ids(
                &s->multi_sel, &s->multi_sel_capacity,
                s->multi_sel_count ? (size_t)s->multi_sel_count + 1 : 2)) {
          studio_status(s, "Not enough memory to extend selection.");
          return;
        }
        editor_toggle_select_index(s, next);
      }
    }
    s->reveal_tree_selection = true;
    return;
  }
  studio_status(s, "No other unlocked visible objects.");
}

void editor_select_all_visible(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot select all objects while playing.");
    return;
  }
  const int count = studio_tree_rows(s, &s->app.scene);
  if (count < 0 || !studio_reserve_ids(&s->multi_sel, &s->multi_sel_capacity,
                                       (size_t)count)) {
    studio_status(s, "Unable to select the scene tree.");
    return;
  }
  studio_sel_clear(s);
  size_t first = SIZE_MAX;
  for (int row = 0; row < count; ++row) {
    const size_t i = (size_t)s->tree_workspace[row].row.index;
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!tree_group_eligible(s, n))
      continue;
    s->multi_sel[s->multi_sel_count++] = n->id;
    if (first == SIZE_MAX)
      first = i;
  }
  if (s->app.selected >= s->app.scene.count ||
      !studio_is_selected(s, s->app.scene.nodes[s->app.selected].id))
    s->app.selected = first;
  s->reveal_tree_selection = true;
  char msg[64];
  SDL_snprintf(msg, sizeof(msg), "%d objects selected.", s->multi_sel_count);
  studio_status(s, msg);
}

void editor_nudge_selected(Studio *s, float dx, float dy) {
  if (s->app.playing) {
    studio_status(s, "Cannot move objects while playing.");
    return;
  }
  if (s->multi_sel_count > 1) {
    const MtEditorNode *anchor = editor_selection(s);
    if (!anchor || !anchor->visible || editor_node_locked(s, anchor->id) ||
        !studio_is_selected(s, anchor->id)) {
      anchor = NULL;
      for (size_t i = 0; i < s->app.scene.count; ++i) {
        const MtEditorNode *m = &s->app.scene.nodes[i];
        if (m->visible && !editor_node_locked(s, m->id) &&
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
      if (!editor_cmd_snap_step_pos(anchor->transform.translation, dx, dy,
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
  MtEditorNode *n = editor_selection(s);
  if (!n || !n->visible)
    return;
  if (editor_node_locked(s, n->id)) {
    studio_status(s, "Cannot move locked object.");
    return;
  }
  const MtVec2 prev = n->transform.translation;
  MtVec2 next_pos = {prev.x + dx * 0.25f, prev.y + dy * 0.25f};
  if (s->app.grid_snap) {
    if (!editor_cmd_snap_step_pos(prev, dx, dy, s->app.grid_size, &next_pos))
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
    } else if (node.visible && !editor_node_locked(s, node.id) &&
               editor_node_is_descendant_of(&s->app.scene, node.id, root_id)) {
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
      editor_mark_prefab_override(s, next_sc.nodes[i].id, PREFAB_OVR_POS);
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

void editor_delete_selected_nodes(Studio *s) {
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
    if (editor_node_locked(s, id))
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
    if (node_targeted_for_delete(s, node.id) && !editor_node_locked(s, node.id))
      continue;
    if (node.parent_id != 0U && node_targeted_for_delete(s, node.parent_id) &&
        !editor_node_locked(s, node.parent_id))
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
      !editor_cmd_find_node_by_id(&s->app.scene, s->anim_preview_node_id)) {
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

void editor_toggle_node_lock(Studio *s, size_t idx) {
  if (s->app.playing) {
    studio_status(s, "Cannot change lock while playing.");
    return;
  }
  if (idx >= s->app.scene.count)
    return;
  const uint64_t id = s->app.scene.nodes[idx].id;
  const bool next = !studio_is_locked(s, id);
  studio_set_locked(s, id, next);
  if (studio_is_locked(s, id) != next)
    return;
  if (next) {
    editor_cmd_prune_multi_sel(s);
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

void editor_lock_selected_nodes(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot change lock while playing.");
    return;
  }
  if (s->multi_sel_count > 1) {
    if (!studio_reserve_ids(&s->locked_ids, &s->locked_ids_capacity,
                            (size_t)s->locked_count +
                                (size_t)s->multi_sel_count)) {
      studio_status(s, "Not enough memory to lock objects.");
      return;
    }
    int count = 0;
    for (int i = 0; i < s->multi_sel_count; ++i) {
      studio_set_locked(s, s->multi_sel[i], true);
      ++count;
    }
    editor_cmd_prune_multi_sel(s);
    char msg[96];
    SDL_snprintf(msg, sizeof(msg), "%d objects locked.", count);
    studio_status(s, msg);
    return;
  }
  editor_toggle_node_lock(s, s->app.selected);
}

void editor_save_selected_prefab(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot save prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0]) {
    studio_status(s, "Open a project before saving prefabs.");
    return;
  }
  const MtEditorNode *n = editor_selection(s);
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
  StudioPrefab pf = {.scale = n->transform.scale,
                     .radians = n->transform.radians,
                     .hidden = !n->visible};
  SDL_strlcpy(pf.name, n->name, sizeof(pf.name));
  SDL_strlcpy(pf.asset, n->asset, sizeof(pf.asset));
  const StudioCollider *col =
      studio_physics_bank_find_const(&s->physics_bank, n->id);
  if (col && col->shape != STUDIO_COLLIDER_NONE) {
    pf.has_physics = true;
    pf.physics = *col;
    pf.physics.node_id = 0U;
  }
  if (!studio_prefab_save(&pf, full)) {
    studio_status(s, "Failed to save prefab.");
    return;
  }
  SDL_strlcpy(s->edit->last_prefab_path, rel,
              sizeof(s->edit->last_prefab_path));
  char msg[192];
  SDL_snprintf(msg, sizeof(msg), "Prefab saved: %s", rel);
  studio_status(s, msg);
}

void editor_place_last_prefab(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot place prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0] || !s->edit->last_prefab_path[0]) {
    studio_status(s, "Save an object as a Prefab first.");
    return;
  }
  uint64_t root_id = 0U;
  if (!studio_prefab_instantiate(s, s->edit->last_prefab_path,
                                 (MtVec2){0.5f, 0.0f}, &root_id)) {
    studio_status(s, "Failed to place prefab object.");
    return;
  }
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == root_id) {
      s->app.selected = i;
      break;
    }
  }
  studio_sel_clear(s);
  editor_record(s);
  const MtEditorNode *placed = editor_selection(s);
  char msg[160];
  SDL_snprintf(msg, sizeof(msg), "Prefab placed: %s",
               placed ? placed->name : s->edit->last_prefab_path);
  studio_status(s, msg);
}

void editor_apply_prefab_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot apply prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0])
    return;
  const MtEditorNode *n = editor_selection(s);
  if (!n)
    return;
  StudioPrefabRef *ref = studio_prefab_ref_find(s, n->id);
  if (!ref) {
    studio_status(s, "Selected object is not linked to a Prefab.");
    return;
  }
  char full[1200];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                   ref->prefab_path) >= (int)sizeof(full))
    return;
  StudioPrefab existing = {0};
  const bool had_existing = studio_prefab_load(&existing, full);
  StudioPrefab pf = {.scale = n->transform.scale,
                     .radians = n->transform.radians,
                     .hidden = !n->visible};
  SDL_strlcpy(pf.name, n->name, sizeof(pf.name));
  SDL_strlcpy(pf.asset, n->asset, sizeof(pf.asset));
  if (had_existing && existing.child_prefab[0])
    SDL_strlcpy(pf.child_prefab, existing.child_prefab,
                sizeof(pf.child_prefab));
  const StudioCollider *col =
      studio_physics_bank_find_const(&s->physics_bank, n->id);
  if (col && col->shape != STUDIO_COLLIDER_NONE) {
    pf.has_physics = true;
    pf.physics = *col;
    pf.physics.node_id = 0U;
  }
  if (!studio_prefab_save(&pf, full)) {
    studio_status(s, "Failed to update source prefab.");
    return;
  }
  ref->override_mask = 0;
  SDL_strlcpy(s->edit->last_prefab_path, ref->prefab_path,
              sizeof(s->edit->last_prefab_path));
  (void)studio_prefab_sync(s);
  editor_record(s);
  char msg[192];
  SDL_snprintf(msg, sizeof(msg), "Prefab updated and synced: %s",
               ref->prefab_path);
  studio_status(s, msg);
}

void editor_sync_prefabs_cmd(Studio *s) {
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
    editor_record(s);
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

void editor_reset_prefab_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot reset prefab while playing.");
    return;
  }
  if (!s->has_project || !s->project_dir[0])
    return;
  MtEditorNode *n = editor_selection(s);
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
    editor_cmd_push_diag(s, n->id, msg);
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
  n->transform.radians = pf.radians;
  n->visible = !pf.hidden;
  if (pf.has_physics && pf.physics.shape != STUDIO_COLLIDER_NONE) {
    StudioCollider *col = studio_physics_bank_get_or_add(
        &s->physics_bank, n->id, n->transform.scale);
    if (col) {
      *col = pf.physics;
      col->node_id = n->id;
    }
  } else {
    studio_physics_bank_remove(&s->physics_bank, n->id);
  }
  ref->override_mask = 0;
  editor_record(s);
  studio_status(s, "Object reset to source Prefab values.");
}

void editor_detach_prefab_cmd(Studio *s) {
  if (s->app.playing) {
    studio_status(s, "Cannot detach prefab while playing.");
    return;
  }
  MtEditorNode *n = editor_selection(s);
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

void editor_step_grid_size(Studio *s, int dir) {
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

void editor_align_selected_cmd(Studio *s, int mode) {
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

void editor_move_rule_up(Studio *s, int index) {
  if (index <= 0 || index >= s->studio_rule_count)
    return;
  editor_rule_hist_push(s);
  const StudioRule tmp = s->studio_rules[index - 1];
  s->studio_rules[index - 1] = s->studio_rules[index];
  s->studio_rules[index] = tmp;
  if (s->edit && s->edit->selected_rule == index)
    s->edit->selected_rule = index - 1;
  editor_record(s);
  studio_status(s, "Moved rule up.");
}

void editor_move_rule_down(Studio *s, int index) {
  if (index < 0 || index + 1 >= s->studio_rule_count)
    return;
  editor_rule_hist_push(s);
  const StudioRule tmp = s->studio_rules[index + 1];
  s->studio_rules[index + 1] = s->studio_rules[index];
  s->studio_rules[index] = tmp;
  if (s->edit && s->edit->selected_rule == index)
    s->edit->selected_rule = index + 1;
  editor_record(s);
  studio_status(s, "Moved rule down.");
}

void editor_init_cursors(Studio *s) {
  if (!s)
    return;
  s->cursor_default = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
  s->cursor_ew = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
  s->cursor_ns = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
  s->active_cursor = 0;
}

void editor_free_cursors(Studio *s) {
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

void editor_update_cursor(Studio *s) {
  if (!s || !s->window)
    return;
  int split = s->drag_split;
  if (!split && s->shell_menu == 0 && s->edit->pending == PENDING_NONE &&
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

bool editor_save_layout_cfg(Studio *s) {
  if (!s || !s->edit->layout_cfg_path[0])
    return true;
  if (studio_layout_save(s, s->edit->layout_cfg_path))
    return true;
  studio_status(s, "Failed to save layout. Previous layout file kept.");
  return false;
}

void editor_toggle_shell_panel(Studio *s, int which) {
  switch (which) {
  case 1:
    s->show_perf_hud = !s->show_perf_hud;
    studio_status(s, s->show_perf_hud ? "Performance HUD shown."
                                      : "Performance HUD hidden.");
    break;
  case 8:
    studio_layout_reset(s);
    s->show_log = false;
    s->edit->diag_focus = false;
    if (editor_save_layout_cfg(s))
      studio_status(s, "Layout reset to default.");
    editor_update_cursor(s);
    break;
  case 9:
    s->hide_left = !s->hide_left;
    studio_apply_layout(s);
    if (editor_save_layout_cfg(s))
      studio_status(s, s->hide_left ? "Outliner hidden." : "Outliner shown.");
    editor_update_cursor(s);
    break;
  case 10:
    s->hide_right = !s->hide_right;
    studio_apply_layout(s);
    if (editor_save_layout_cfg(s))
      studio_status(s,
                    s->hide_right ? "Inspector hidden." : "Inspector shown.");
    editor_update_cursor(s);
    break;
  case 11:
    if (s->show_log && !s->hide_bottom) {
      s->show_log = false;
      s->edit->diag_focus = false;
      if (s->filter == 3)
        s->filter = 0;
      if (editor_save_layout_cfg(s))
        studio_status(s, "Switched bottom panel to Content Drawer.");
      break;
    }
    s->hide_bottom = !s->hide_bottom;
    s->edit->diag_focus = false;
    if (!s->hide_bottom) {
      s->show_log = false;
      if (s->filter == 3)
        s->filter = 0;
    }
    studio_apply_layout(s);
    if (editor_save_layout_cfg(s))
      studio_status(s, s->hide_bottom ? "Content Drawer hidden."
                                      : "Content Drawer shown.");
    editor_update_cursor(s);
    break;
  case 12:
    s->swap_sides = !s->swap_sides;
    studio_apply_layout(s);
    if (editor_save_layout_cfg(s))
      studio_status(s, s->swap_sides ? "Swapped Outliner and Inspector sides."
                                     : "Restored default panel sides.");
    editor_update_cursor(s);
    break;
  default:
    break;
  }
}

void editor_toggle_shell_log(Studio *s) {
  if (s->hide_bottom) {
    s->hide_bottom = false;
    s->show_log = true;
    studio_apply_layout(s);
  } else {
    s->show_log = !s->show_log;
    if (!s->show_log) {
      s->edit->diag_focus = false;
      if (s->filter == 3)
        s->filter = 0;
    }
  }
  if (editor_save_layout_cfg(s))
    studio_status(s, s->show_log ? "Console opened." : "Console closed.");
  editor_update_cursor(s);
}

void editor_set_studio_tool(Studio *s, MtEditorTool tool) {
  studio_gizmo_cancel(s, false);
  mt_editor_app_set_tool(&s->app, tool);
  static const char *const kToolMsgs[3] = {
      "Tool: Select / Move.", "Tool: Tile Brush.", "Tool: Collision Brush."};
  if ((int)tool >= 0 && (int)tool < 3)
    studio_status(s, kToolMsgs[(int)tool]);
}

void editor_set_gizmo_mode(Studio *s, StudioGizmoMode mode) {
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
