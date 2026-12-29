#include "outliner.h"
#include <limits.h>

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
