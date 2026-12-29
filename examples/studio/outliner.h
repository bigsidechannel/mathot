#pragma once
#include "studio.h"

typedef struct {
  int index;
  int depth;
  bool has_children;
  bool is_last;
  uint8_t ancestor_mask;
} TreeRow;

typedef struct TreeWorkspace {
  TreeRow row;
  int first, next, parent;
  int slots[2];
  int depth;
  uint8_t mask;
} TreeWorkspace;

int studio_tree_order(Studio *s, const MtEditorScene *scene,
                      bool respect_collapse);

// Panel ve klavye aynı satırları aynı sırada kullanır.
int studio_tree_rows(Studio *s, const MtEditorScene *scene);
