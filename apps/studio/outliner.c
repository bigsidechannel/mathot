#include "outliner.h"
#include <limits.h>
#include <math.h>

/* Sıfır boş yuvadır. En fazla yarı dolu tabloda doğrusal sondalama. */
static int *locate(TreeWorkspace *work, const MtEditorScene *scene,
                   uint64_t id) {
  size_t slots = 2 * scene->count;
  size_t pos = (size_t)((id ^ (id >> 32)) % slots);
  for (;;) {
    int *slot = &work[pos / 2].slots[pos % 2];
    if (!*slot || scene->nodes[*slot - 1].id == id)
      return slot;
    pos = (pos + 1) % slots;
  }
}

/* Kalıcı çalışma alanı, kare başına ek tahsis ve özyineleme gerektirmez. */
int studio_tree_order(Studio *s, const MtEditorScene *scene,
                      bool respect_collapse) {
  size_t n = scene->count;
  if (!n)
    return 0;
  if (n > INT_MAX || n > SIZE_MAX / sizeof(TreeWorkspace))
    return -1;
  if (n > s->tree_capacity) {
    TreeWorkspace *next = SDL_realloc(s->tree_workspace, n * sizeof *next);
    if (!next)
      return -1;
    s->tree_workspace = next;
    s->tree_capacity = n;
  }
  TreeWorkspace *w = s->tree_workspace;
  SDL_memset(w, 0, n * sizeof *w);
  for (int i = 0; i < (int)n; i++) {
    int *slot = locate(w, scene, scene->nodes[i].id);
    if (*slot)
      return -1;
    *slot = i + 1;
    w[i].first = -1;
  }
  int root = -1;
  for (int i = (int)n - 1; i >= 0; i--) {
    uint64_t pid = scene->nodes[i].parent_id;
    int parent = pid ? *locate(w, scene, pid) - 1 : -1;
    int *first = parent < 0 ? &root : &w[parent].first;
    w[i].parent = parent;
    w[i].next = *first;
    *first = i;
  }
  int count = 0;
  for (int i = root; i >= 0;) {
    TreeWorkspace *item = &w[i];
    bool last = item->next < 0;
    w[count++].row =
        (TreeRow){i, item->depth, item->first >= 0, last, item->mask};
    if (item->first >= 0 && (!respect_collapse || !studio_tree_is_collapsed(
                                                      s, scene->nodes[i].id))) {
      int child = item->first;
      w[child].depth = item->depth + 1;
      w[child].mask = item->mask;
      if (!last && item->depth < 8)
        w[child].mask |= (uint8_t)(1u << item->depth);
      i = child;
    } else {
      while (i >= 0 && w[i].next < 0)
        i = w[i].parent;
      if (i < 0)
        break;
      int sibling = w[i].next;
      w[sibling].depth = w[i].depth;
      w[sibling].mask = w[i].mask;
      i = sibling;
    }
  }
  return count;
}

int studio_tree_rows(Studio *s, const MtEditorScene *scene) {
  if (s->active_layer_filter >= s->layer_count)
    s->active_layer_filter = -1;
  const bool filtered =
      s->tree_filter[0] != '\0' || s->active_layer_filter >= 0;
  const int count = studio_tree_order(s, scene, !filtered);
  if (!filtered || count < 0)
    return count;
  int total = 0;
  TreeWorkspace *order = s->tree_workspace;
  for (int i = 0; i < count; ++i) {
    const TreeRow row = order[i].row;
    if (studio_node_matches_query(s, &scene->nodes[row.index], s->tree_filter,
                                  s->active_layer_filter))
      order[total++].row = row;
  }
  return total;
}

bool studio_outliner_row_layout(MtRect row_rect, int depth, bool has_children,
                                bool filtered, const StudioMetrics *m,
                                StudioOutlinerRowGeom *out) {
  if (!out)
    return false;
  const MtRect item = studio_metric_snap_rect(row_rect);
  if (item.width < 96.0f || item.height < 18.0f)
    return false;

  const StudioMetrics *sm = m ? m : studio_metrics_current(nullptr);
  const float btn_h = fminf(item.height - 2.0f, sm->control_compact_h);
  const float btn_y = floorf(item.y + (item.height - btn_h) * 0.5f);
  const float vis_w = fminf(24.0f, fmaxf(18.0f, btn_h));
  const float lock_w = fminf(22.0f, fmaxf(18.0f, btn_h - 2.0f));
  const float btn_gap = 2.0f;
  const float right_pad = 2.0f;

  const float vis_x = item.x + item.width - right_pad - vis_w;
  const float lock_x = vis_x - btn_gap - lock_w;

  const bool show_chev = has_children && !filtered;
  const bool ultra_narrow = item.width < 156.0f;
  const float base_left = ultra_narrow ? 6.0f : 8.0f;
  const float chev_w = show_chev ? 14.0f : 0.0f;
  const float chev_gap = show_chev ? 2.0f : (ultra_narrow ? 2.0f : 4.0f);
  const float thumb_sz =
      fminf(item.height - 6.0f, ultra_narrow ? 16.0f : 22.0f);
  const float thumb_gap = ultra_narrow ? 4.0f : 5.0f;
  const float name_right_gap = 4.0f;
  const float min_name_w = 24.0f;

  const int eff_depth = filtered ? 0 : SDL_clamp(depth, 0, 4);
  const float fixed_left = base_left + chev_w + chev_gap + thumb_sz + thumb_gap;
  const float max_indent = fmaxf(0.0f, (lock_x - name_right_gap - min_name_w) -
                                           (item.x + fixed_left));
  const float base_step = ultra_narrow ? 8.0f : 14.0f;
  float step = base_step;
  float indent = 0.0f;
  if (eff_depth > 0 && max_indent > 0.0f) {
    step = fminf(base_step, floorf(max_indent / (float)eff_depth));
    if (step < 4.0f && max_indent >= (float)eff_depth * 3.0f)
      step = 3.0f;
    indent = fminf(max_indent, (float)eff_depth * step);
  }

  float cx = item.x + base_left + indent;
  MtRect chevron = {0};
  if (show_chev) {
    const float chev_h = fminf(item.height - 4.0f, 18.0f);
    chevron = studio_metric_snap_rect((MtRect){
        cx, floorf(item.y + (item.height - chev_h) * 0.5f), chev_w, chev_h});
    cx = chevron.x + chevron.width + chev_gap;
  } else {
    cx += chev_gap;
  }

  const MtRect thumb = studio_metric_snap_rect(
      (MtRect){cx, floorf(item.y + (item.height - thumb_sz) * 0.5f), thumb_sz,
               thumb_sz});
  const float name_x = thumb.x + thumb.width + thumb_gap;
  const float name_w = fmaxf(16.0f, (lock_x - name_right_gap) - name_x);
  const MtRect name =
      studio_metric_snap_rect((MtRect){name_x, item.y, name_w, item.height});
  const MtRect lock_btn =
      studio_metric_snap_rect((MtRect){lock_x, btn_y, lock_w, btn_h});
  const MtRect vis_btn =
      studio_metric_snap_rect((MtRect){vis_x, btn_y, vis_w, btn_h});

  *out = (StudioOutlinerRowGeom){
      .row = item,
      .chevron = chevron,
      .thumb = thumb,
      .name = name,
      .lock_btn = lock_btn,
      .vis_btn = vis_btn,
      .show_chevron = show_chev,
      .indent_px = indent,
      .indent_step = step,
  };
  return true;
}
