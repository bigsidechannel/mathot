#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

bool studio_reserve_ids(uint64_t **ids, size_t *capacity, size_t needed) {
  if (needed <= *capacity)
    return true;
  if (needed > INT_MAX || needed > SIZE_MAX / sizeof **ids)
    return false;
  size_t cap = *capacity ? *capacity : 32;
  while (cap < needed)
    cap *= 2;
  if (cap > INT_MAX || cap > SIZE_MAX / sizeof **ids)
    cap = needed;
  uint64_t *next = SDL_realloc(*ids, cap * sizeof **ids);
  if (!next)
    return false;
  *ids = next;
  *capacity = cap;
  return true;
}

static int lock_position(const Studio *s, uint64_t id) {
  int lo = 0, hi = s->locked_count;
  while (lo < hi) {
    int mid = lo + (hi - lo) / 2;
    if (s->locked_ids[mid] < id)
      lo = mid + 1;
    else
      hi = mid;
  }
  return lo;
}

bool studio_is_locked(const Studio *s, uint64_t id) {
  if (!s || !id)
    return false;
  int pos = lock_position(s, id);
  return pos < s->locked_count && s->locked_ids[pos] == id;
}

bool studio_tree_is_collapsed(const Studio *s, uint64_t id) {
  if (!s || id == 0)
    return false;
  for (int i = 0; i < s->tree_collapsed_count; ++i)
    if (s->tree_collapsed[i] == id)
      return true;
  return false;
}

void studio_tree_toggle_collapse(Studio *s, uint64_t id) {
  if (!s || id == 0)
    return;
  for (int i = 0; i < s->tree_collapsed_count; ++i) {
    if (s->tree_collapsed[i] == id) {
      for (int j = i + 1; j < s->tree_collapsed_count; ++j)
        s->tree_collapsed[j - 1] = s->tree_collapsed[j];
      s->tree_collapsed_count--;
      return;
    }
  }
  if (studio_reserve_ids(&s->tree_collapsed, &s->tree_collapsed_capacity,
                         (size_t)s->tree_collapsed_count + 1))
    s->tree_collapsed[s->tree_collapsed_count++] = id;
  else
    studio_status(s, "Not enough memory to collapse this node.");
}

void studio_set_locked(Studio *s, uint64_t id, bool locked) {
  if (!s || id == 0)
    return;
  int pos = lock_position(s, id);
  if (pos < s->locked_count && s->locked_ids[pos] == id) {
    if (!locked) {
      --s->locked_count;
      SDL_memmove(s->locked_ids + pos, s->locked_ids + pos + 1,
                  (size_t)(s->locked_count - pos) * sizeof *s->locked_ids);
    }
    return;
  }
  if (locked) {
    if (!studio_reserve_ids(&s->locked_ids, &s->locked_ids_capacity,
                            (size_t)s->locked_count + 1)) {
      studio_status(s, "Not enough memory to lock this object.");
      return;
    }
    SDL_memmove(s->locked_ids + pos + 1, s->locked_ids + pos,
                (size_t)(s->locked_count - pos) * sizeof *s->locked_ids);
    s->locked_ids[pos] = id;
    ++s->locked_count;
  }
}

bool studio_is_selected(const Studio *s, uint64_t id) {
  if (!s || id == 0)
    return false;
  for (int i = 0; i < s->multi_sel_count; ++i)
    if (s->multi_sel[i] == id)
      return true;
  return false;
}

void studio_sel_clear(Studio *s) {
  if (s)
    s->multi_sel_count = 0;
}

static int cmp_node_meta_id(const void *a, const void *b) {
  const uint64_t ia = ((const StudioNodeMeta *)a)->node_id;
  const uint64_t ib = ((const StudioNodeMeta *)b)->node_id;
  return (ia > ib) - (ia < ib);
}

static bool sim_node_locked(const Studio *s, uint64_t id) {
  return studio_is_locked(s, id) || studio_node_layer_locked(s, id);
}

static void sim_mark_prefab_override(Studio *s, uint64_t node_id,
                                     uint32_t mask) {
  if (!s || node_id == 0U)
    return;
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    if (s->prefab_refs[i].node_id == node_id)
      s->prefab_refs[i].override_mask |= mask;
  }
}

static int sim_nearest_selected_ancestor(const Studio *s, size_t idx) {
  const MtEditorScene *sc = &s->app.scene;
  if (idx >= sc->count)
    return -1;
  uint64_t pid = sc->nodes[idx].parent_id;
  size_t hops = 0;
  while (pid != 0U && hops < sc->count) {
    int found = -1;
    for (size_t i = 0; i < sc->count; ++i) {
      if (sc->nodes[i].id == pid) {
        found = (int)i;
        break;
      }
    }
    if (found < 0)
      break;
    const MtEditorNode *p = &sc->nodes[found];
    if (p->visible && !sim_node_locked(s, p->id) &&
        studio_is_selected(s, p->id))
      return found;
    pid = p->parent_id;
    ++hops;
  }
  return -1;
}

void studio_sel_toggle(Studio *s, uint64_t id) {
  if (!s || id == 0)
    return;
  for (int i = 0; i < s->multi_sel_count; ++i) {
    if (s->multi_sel[i] == id) {
      for (int j = i + 1; j < s->multi_sel_count; ++j)
        s->multi_sel[j - 1] = s->multi_sel[j];
      --s->multi_sel_count;
      return;
    }
  }
  if (sim_node_locked(s, id))
    return;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    if (s->app.scene.nodes[i].id == id && s->app.scene.nodes[i].visible) {
      if (!studio_reserve_ids(&s->multi_sel, &s->multi_sel_capacity,
                              (size_t)s->multi_sel_count + 1)) {
        studio_status(s, "Not enough memory to extend selection.");
        return;
      }
      s->multi_sel[s->multi_sel_count++] = id;
      return;
    }
  }
}

int studio_sel_box(Studio *s, MtRect screen_box, bool additive) {
  if (!s)
    return 0;
  size_t existing = additive ? (size_t)s->multi_sel_count : 0;
  if (s->app.scene.count > SIZE_MAX - existing ||
      !studio_reserve_ids(&s->multi_sel, &s->multi_sel_capacity,
                          existing + s->app.scene.count)) {
    studio_status(s, "Not enough memory to select objects.");
    return -1;
  }
  if (!additive)
    s->multi_sel_count = 0;
  const MtRect v = s->layout.viewport;
  if (v.width <= 0.0f || v.height <= 0.0f)
    return s->multi_sel_count;
  const float ox =
      v.x + v.width * 0.5f - s->app.camera.position.x * s->app.camera.zoom;
  const float oy =
      v.y + v.height * 0.5f + s->app.camera.position.y * s->app.camera.zoom;
  const float z = s->app.camera.zoom;
  const float x0 =
      fmaxf(v.x, fminf(screen_box.x, screen_box.x + screen_box.width));
  const float x1 = fminf(v.x + v.width,
                         fmaxf(screen_box.x, screen_box.x + screen_box.width));
  const float y0 =
      fmaxf(v.y, fminf(screen_box.y, screen_box.y + screen_box.height));
  const float y1 = fminf(v.y + v.height,
                         fmaxf(screen_box.y, screen_box.y + screen_box.height));
  if (x1 < x0 || y1 < y0)
    return s->multi_sel_count;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->visible || sim_node_locked(s, n->id))
      continue;
    float nmin_x = 0.0f, nmax_x = 0.0f, nmin_y = 0.0f, nmax_y = 0.0f;
    for (int c = 0; c < 4; ++c) {
      const MtVec2 lc = {(c == 0 || c == 3) ? -0.5f : 0.5f,
                         c < 2 ? 0.5f : -0.5f};
      const MtVec2 wp = mt_transform2_point(n->transform, lc);
      const float sx = ox + wp.x * z;
      const float sy = oy - wp.y * z;
      if (c == 0) {
        nmin_x = nmax_x = sx;
        nmin_y = nmax_y = sy;
      } else {
        if (sx < nmin_x)
          nmin_x = sx;
        if (sx > nmax_x)
          nmax_x = sx;
        if (sy < nmin_y)
          nmin_y = sy;
        if (sy > nmax_y)
          nmax_y = sy;
      }
    }
    if (nmax_x >= x0 && nmin_x <= x1 && nmax_y >= y0 && nmin_y <= y1 &&
        (!additive || !studio_is_selected(s, n->id))) {
      s->multi_sel[s->multi_sel_count++] = n->id;
    }
  }
  return s->multi_sel_count;
}

int studio_selected_movable_count(const Studio *s) {
  if (!s || s->multi_sel_count <= 0)
    return 0;
  int count = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (n->visible && !sim_node_locked(s, n->id) &&
        studio_is_selected(s, n->id))
      ++count;
  }
  return count;
}

bool studio_align_selected(Studio *s, int mode) {
  if (!s || s->app.playing || s->multi_sel_count < 2 || mode < 0 || mode > 5)
    return false;
  const bool horiz = mode == 0 || mode == 2 || mode == 4;
  float min_v = 0.0f, max_v = 0.0f;
  int eligible = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->visible || sim_node_locked(s, n->id) ||
        !studio_is_selected(s, n->id))
      continue;
    const float val =
        horiz ? n->transform.translation.x : n->transform.translation.y;
    if (eligible == 0) {
      min_v = max_v = val;
    } else {
      if (val < min_v)
        min_v = val;
      if (val > max_v)
        max_v = val;
    }
    ++eligible;
  }
  if (eligible < 2)
    return false;
  float target = min_v;
  if (mode == 1 || mode == 2)
    target = max_v;
  else if (mode == 4 || mode == 5)
    target = (min_v + max_v) * 0.5f;
  if (fabsf(target) < 1e-7f)
    target = 0.0f;

  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  bool changed = false;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    MtEditorNode node = s->app.scene.nodes[i];
    if (node.visible && !sim_node_locked(s, node.id)) {
      if (studio_is_selected(s, node.id)) {
        const float prev =
            horiz ? node.transform.translation.x : node.transform.translation.y;
        if (fabsf(target - prev) > 1e-5f) {
          if (horiz)
            node.transform.translation.x = target;
          else
            node.transform.translation.y = target;
          changed = true;
        }
      } else {
        const int anc = sim_nearest_selected_ancestor(s, i);
        if (anc >= 0) {
          const MtEditorNode *an = &s->app.scene.nodes[anc];
          const float aprev =
              horiz ? an->transform.translation.x : an->transform.translation.y;
          const float delta = target - aprev;
          if (fabsf(delta) > 1e-5f) {
            if (horiz) {
              node.transform.translation.x += delta;
              if (fabsf(node.transform.translation.x) < 1e-7f)
                node.transform.translation.x = 0.0f;
            } else {
              node.transform.translation.y += delta;
              if (fabsf(node.transform.translation.y) < 1e-7f)
                node.transform.translation.y = 0.0f;
            }
            changed = true;
          }
        }
      }
    }
    if (mt_editor_scene_add(&next, node) != MT_SUCCESS) {
      mt_editor_scene_free(&next);
      return false;
    }
  }
  if (!changed ||
      mt_editor_history_push(s->app.history, &next, 0) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    return false;
  }
  for (size_t i = 0; i < next.count && i < s->app.scene.count; ++i) {
    const MtVec2 a = s->app.scene.nodes[i].transform.translation;
    const MtVec2 b = next.nodes[i].transform.translation;
    if (fabsf(a.x - b.x) > 1e-5f || fabsf(a.y - b.y) > 1e-5f)
      sim_mark_prefab_override(s, next.nodes[i].id, PREFAB_OVR_POS);
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next;
  return true;
}

bool studio_move_selected(Studio *s, MtVec2 delta) {
  if (!s || s->app.playing || s->multi_sel_count <= 0 || !isfinite(delta.x) ||
      !isfinite(delta.y))
    return false;
  if (fabsf(delta.x) <= 1e-5f && fabsf(delta.y) <= 1e-5f)
    return false;
  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  bool moved = false;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    MtEditorNode node = s->app.scene.nodes[i];
    const bool direct = studio_is_selected(s, node.id);
    const bool child = !direct && sim_nearest_selected_ancestor(s, i) >= 0;
    if (node.visible && !sim_node_locked(s, node.id) && (direct || child)) {
      node.transform.translation.x += delta.x;
      node.transform.translation.y += delta.y;
      if (fabsf(node.transform.translation.x) < 1e-7f)
        node.transform.translation.x = 0.0f;
      if (fabsf(node.transform.translation.y) < 1e-7f)
        node.transform.translation.y = 0.0f;
      moved = true;
    }
    if (mt_editor_scene_add(&next, node) != MT_SUCCESS) {
      mt_editor_scene_free(&next);
      return false;
    }
  }
  if (!moved ||
      mt_editor_history_push(s->app.history, &next, 0) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    return false;
  }
  for (size_t i = 0; i < next.count && i < s->app.scene.count; ++i) {
    const MtVec2 a = s->app.scene.nodes[i].transform.translation;
    const MtVec2 b = next.nodes[i].transform.translation;
    if (fabsf(a.x - b.x) > 1e-5f || fabsf(a.y - b.y) > 1e-5f)
      sim_mark_prefab_override(s, next.nodes[i].id, PREFAB_OVR_POS);
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next;
  return true;
}

static bool compute_reorder_perm(const Studio *s, StudioZOrderOp op,
                                 size_t *perm, bool *out_changed) {
  if (out_changed)
    *out_changed = false;
  if (!s || s->app.playing || s->app.scene.count < 2 ||
      op < STUDIO_ZORDER_BACK || op > STUDIO_ZORDER_FRONT)
    return false;
  const MtEditorScene *sc = &s->app.scene;
  const size_t n = sc->count;
  bool stack_mov[256] = {0};
  bool *mov = n <= 256 ? stack_mov : (bool *)SDL_calloc(n, sizeof(bool));
  if (!mov)
    return false;

  int mov_count = 0;
  if (s->multi_sel_count > 1) {
    for (size_t i = 0; i < n; ++i) {
      const MtEditorNode *nd = &sc->nodes[i];
      if (nd->visible && !sim_node_locked(s, nd->id) &&
          studio_is_selected(s, nd->id)) {
        mov[i] = true;
        ++mov_count;
      }
    }
  } else if (s->app.selected < n) {
    const MtEditorNode *nd = &sc->nodes[s->app.selected];
    if (!sim_node_locked(s, nd->id)) {
      mov[s->app.selected] = true;
      mov_count = 1;
    }
  }

  if (mov_count <= 0 || mov_count == (int)n) {
    if (mov != stack_mov)
      SDL_free(mov);
    return false;
  }

  size_t stack_perm[256];
  size_t *p =
      perm ? perm
           : (n <= 256 ? stack_perm : (size_t *)SDL_calloc(n, sizeof(size_t)));
  if (!p) {
    if (mov != stack_mov)
      SDL_free(mov);
    return false;
  }
  for (size_t i = 0; i < n; ++i)
    p[i] = i;

  if (op == STUDIO_ZORDER_BACK) {
    size_t dst = 0;
    for (size_t i = 0; i < n; ++i)
      if (mov[i])
        p[dst++] = i;
    for (size_t i = 0; i < n; ++i)
      if (!mov[i])
        p[dst++] = i;
  } else if (op == STUDIO_ZORDER_FRONT) {
    size_t dst = 0;
    for (size_t i = 0; i < n; ++i)
      if (!mov[i])
        p[dst++] = i;
    for (size_t i = 0; i < n; ++i)
      if (mov[i])
        p[dst++] = i;
  } else if (op == STUDIO_ZORDER_BACKWARD) {
    for (size_t i = 1; i < n; ++i) {
      if (mov[p[i]] && !mov[p[i - 1]]) {
        const size_t tmp = p[i];
        p[i] = p[i - 1];
        p[i - 1] = tmp;
      }
    }
  } else {
    for (size_t i = n - 1; i > 0; --i) {
      if (mov[p[i - 1]] && !mov[p[i]]) {
        const size_t tmp = p[i];
        p[i] = p[i - 1];
        p[i - 1] = tmp;
      }
    }
  }

  bool changed = false;
  for (size_t i = 0; i < n; ++i) {
    if (p[i] != i) {
      changed = true;
      break;
    }
  }
  if (out_changed)
    *out_changed = changed;
  if (p != perm && p != stack_perm)
    SDL_free(p);
  if (mov != stack_mov)
    SDL_free(mov);
  return true;
}

bool studio_can_reorder_selected(const Studio *s, StudioZOrderOp op) {
  bool changed = false;
  return compute_reorder_perm(s, op, NULL, &changed) && changed;
}

bool studio_reorder_selected(Studio *s, StudioZOrderOp op) {
  if (!s || s->app.scene.count < 2)
    return false;
  const size_t n = s->app.scene.count;
  size_t stack_perm[256];
  size_t *perm =
      n <= 256 ? stack_perm : (size_t *)SDL_calloc(n, sizeof(size_t));
  if (!perm)
    return false;
  bool changed = false;
  const bool ok = compute_reorder_perm(s, op, perm, &changed);
  if (!ok || !changed) {
    if (perm != stack_perm)
      SDL_free(perm);
    return false;
  }
  const uint64_t primary_id =
      s->app.selected < n ? s->app.scene.nodes[s->app.selected].id : 0U;
  MtEditorScene next = {0};
  mt_editor_scene_init(&next);
  for (size_t i = 0; i < n; ++i) {
    if (mt_editor_scene_add(&next, s->app.scene.nodes[perm[i]]) != MT_SUCCESS) {
      mt_editor_scene_free(&next);
      if (perm != stack_perm)
        SDL_free(perm);
      return false;
    }
  }
  if (perm != stack_perm)
    SDL_free(perm);
  if (mt_editor_history_push(s->app.history, &next, 0U) != MT_SUCCESS) {
    mt_editor_scene_free(&next);
    return false;
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = next;
  if (primary_id != 0U) {
    for (size_t i = 0; i < s->app.scene.count; ++i) {
      if (s->app.scene.nodes[i].id == primary_id) {
        s->app.selected = i;
        break;
      }
    }
  }
  return true;
}

int studio_layers_load(Studio *s, const char *scene_path) {
  if (!s || !scene_path || !scene_path[0])
    return -1;
  char path[1100];
  if (SDL_snprintf(path, sizeof(path), "%s.layers", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    if (errno != ENOENT)
      return -1;
    s->layer_count = 0;
    s->locked_count = 0;
    s->node_meta_count = 0;
    return 0;
  }
  char hdr[32] = {0};
  int count = 0;
  if (fscanf(fp, "%31s\nlayers=%d\n", hdr, &count) != 2 ||
      SDL_strcmp(hdr, "mathot-layers-v1") != 0 || count < 0) {
    fclose(fp);
    return -1;
  }
  StudioLayer *next_layers = NULL;
  size_t layer_cap = 0;
  for (int i = 0; i < count; ++i) {
    int ord = 0, vis = 1, lck = 0;
    char row[160];
    int off = 0;
    if (!fgets(row, sizeof row, fp) ||
        sscanf(row, "layer|%d|%d|%d|%n", &ord, &vis, &lck, &off) != 3 || !off ||
        strcspn(row + off, "\r\n") >= sizeof next_layers[0].name) {
      SDL_free(next_layers);
      fclose(fp);
      return -1;
    }
    if ((size_t)i == layer_cap) {
      layer_cap = layer_cap ? layer_cap * 2 : 8;
      StudioLayer *more =
          layer_cap <= SIZE_MAX / sizeof *more
              ? SDL_realloc(next_layers, layer_cap * sizeof *more)
              : NULL;
      if (!more) {
        SDL_free(next_layers);
        fclose(fp);
        return -1;
      }
      next_layers = more;
    }
    StudioLayer *l = &next_layers[i];
    *l = (StudioLayer){.order = ord};
    l->visible = vis != 0;
    l->locked = lck != 0;
    l->prev_visible = l->visible;
    row[off + strcspn(row + off, "\r\n")] = 0;
    SDL_strlcpy(l->name, row + off, sizeof(l->name));
  }
  uint64_t *next_locked = NULL;
  size_t capacity = 0;
  int next_locked_count = 0;
  StudioNodeMeta *next_meta = NULL;
  size_t meta_cap = 0;
  int next_meta_count = 0;
  char line[160];
  while (fgets(line, sizeof(line), fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '\0')
      continue;
    if (SDL_strncmp(line, "locked=", 7) == 0) {
      char *end = NULL;
      const unsigned long long id = SDL_strtoull(line + 7, &end, 10);
      if (id == 0 || end == line + 7 ||
          (*end != '\n' && *end != '\r' && *end != '\0')) {
        SDL_free(next_meta);
        SDL_free(next_locked);
        SDL_free(next_layers);
        fclose(fp);
        return -1;
      }
      if (!studio_reserve_ids(&next_locked, &capacity,
                              (size_t)next_locked_count + 1)) {
        SDL_free(next_meta);
        SDL_free(next_locked);
        SDL_free(next_layers);
        fclose(fp);
        return -1;
      }
      next_locked[next_locked_count++] = (uint64_t)id;
    } else if (SDL_strncmp(line, "meta|", 5) == 0) {
      unsigned long long nid = 0;
      int li = -1;
      int off = 0;
      if (sscanf(line, "meta|%llu|%d|%n", &nid, &li, &off) != 2 || !off ||
          nid == 0 || strcspn(line + off, "\r\n") >= sizeof(next_meta[0].tag)) {
        SDL_free(next_meta);
        SDL_free(next_locked);
        SDL_free(next_layers);
        fclose(fp);
        return -1;
      }
      if ((size_t)next_meta_count == meta_cap) {
        meta_cap = meta_cap ? meta_cap * 2 : 16;
        StudioNodeMeta *more =
            meta_cap <= SIZE_MAX / sizeof(*more)
                ? SDL_realloc(next_meta, meta_cap * sizeof(*more))
                : NULL;
        if (!more) {
          SDL_free(next_meta);
          SDL_free(next_locked);
          SDL_free(next_layers);
          fclose(fp);
          return -1;
        }
        next_meta = more;
      }
      StudioNodeMeta *m = &next_meta[next_meta_count++];
      *m = (StudioNodeMeta){.node_id = (uint64_t)nid, .layer_index = li};
      line[off + strcspn(line + off, "\r\n")] = 0;
      SDL_strlcpy(m->tag, line + off, sizeof(m->tag));
    } else {
      SDL_free(next_meta);
      SDL_free(next_locked);
      SDL_free(next_layers);
      fclose(fp);
      return -1;
    }
  }
  if (ferror(fp) || !studio_reserve_layers(s, (size_t)count) ||
      !studio_reserve_ids(&s->locked_ids, &s->locked_ids_capacity,
                          (size_t)next_locked_count) ||
      !studio_reserve_meta(s, (size_t)next_meta_count)) {
    SDL_free(next_meta);
    SDL_free(next_layers);
    SDL_free(next_locked);
    fclose(fp);
    return -1;
  }
  fclose(fp);
  s->layer_count = count;
  for (int i = 0; i < count; ++i)
    s->layers[i] = next_layers[i];
  SDL_free(next_layers);
  s->locked_count = 0;
  for (int i = 0; i < next_locked_count; ++i)
    studio_set_locked(s, next_locked[i], true);
  SDL_free(next_locked);
  s->node_meta_count = next_meta_count;
  for (int i = 0; i < next_meta_count; ++i)
    s->node_meta[i] = next_meta[i];
  if (s->node_meta_count > 1) {
    qsort(s->node_meta, (size_t)s->node_meta_count, sizeof(StudioNodeMeta),
          cmp_node_meta_id);
  }
  SDL_free(next_meta);
  return 1;
}

bool studio_node_meta_set(Studio *s, uint64_t node_id, int layer_index,
                          const char *tag) {
  if (!s || node_id == 0U)
    return false;
  int lo = 0;
  int hi = s->node_meta_count;
  while (lo < hi) {
    const int mid = lo + (hi - lo) / 2;
    if (s->node_meta[mid].node_id < node_id)
      lo = mid + 1;
    else
      hi = mid;
  }
  if (lo < s->node_meta_count && s->node_meta[lo].node_id == node_id) {
    s->node_meta[lo].layer_index = layer_index;
    if (tag)
      SDL_strlcpy(s->node_meta[lo].tag, tag, sizeof s->node_meta[lo].tag);
    return true;
  }
  if (!studio_reserve_meta(s, (size_t)s->node_meta_count + 1U))
    return false;
  if (lo < s->node_meta_count) {
    SDL_memmove(&s->node_meta[lo + 1], &s->node_meta[lo],
                (size_t)(s->node_meta_count - lo) * sizeof(StudioNodeMeta));
  }
  s->node_meta[lo] =
      (StudioNodeMeta){.node_id = node_id, .layer_index = layer_index};
  if (tag)
    SDL_strlcpy(s->node_meta[lo].tag, tag, sizeof s->node_meta[lo].tag);
  s->node_meta_count++;
  return true;
}

bool studio_node_layer_locked(const Studio *s, uint64_t node_id) {
  if (!s)
    return false;
  const StudioNodeMeta *m = studio_node_meta_find_const(s, node_id);
  if (!m)
    return false;
  const int li = m->layer_index;
  return li >= 0 && li < s->layer_count && s->layers[li].locked;
}

void studio_layer_solo(Studio *s, int layer_index) {
  if (!s || s->layer_count <= 0)
    return;
  if (layer_index < 0) {
    if (!s->solo_active)
      return;
    for (int i = 0; i < s->layer_count; ++i)
      s->layers[i].visible = s->layers[i].prev_visible;
    s->solo_active = false;
    return;
  }
  if (!s->solo_active) {
    for (int i = 0; i < s->layer_count; ++i)
      s->layers[i].prev_visible = s->layers[i].visible;
    s->solo_active = true;
  }
  for (int i = 0; i < s->layer_count; ++i)
    s->layers[i].visible = (i == layer_index);
}

int studio_search_nodes(const Studio *s, const char *name_q, const char *tag_q,
                        uint64_t *out_ids, int cap) {
  if (!s || !out_ids || cap <= 0)
    return 0;
  int found = 0;
  for (size_t i = 0; i < s->app.scene.count && found < cap; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (name_q && name_q[0] && !SDL_strstr(n->name, name_q))
      continue;
    if (tag_q && tag_q[0]) {
      const StudioNodeMeta *m = studio_node_meta_find_const(s, n->id);
      if (!m || !SDL_strstr(m->tag, tag_q))
        continue;
    }
    out_ids[found++] = n->id;
  }
  return found;
}

uint64_t studio_pick_overlap_next(Studio *s, MtVec2 world_pos) {
  if (!s)
    return 0;
  uint64_t pick = 0;
  size_t hcount = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i) {
    const MtEditorNode *n = &s->app.scene.nodes[i];
    if (!n->visible || !studio_node_layer_visible(s, n->id))
      continue;
    const float hx = fabsf(n->transform.scale.x) * 0.5f;
    const float hy = fabsf(n->transform.scale.y) * 0.5f;
    if (fabsf(world_pos.x - n->transform.translation.x) <= hx &&
        fabsf(world_pos.y - n->transform.translation.y) <= hy) {
      if (hcount == s->overlap_cursor || hcount == 0)
        pick = n->id;
      ++hcount;
    }
  }
  if (hcount == 0)
    return 0;
  if (s->overlap_cursor >= hcount)
    s->overlap_cursor = 0;
  s->overlap_cursor = (s->overlap_cursor + 1) % hcount;
  return pick;
}
