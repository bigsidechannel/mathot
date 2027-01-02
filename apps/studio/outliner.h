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

typedef struct {
  MtRect row;
  MtRect chevron;
  MtRect thumb;
  MtRect name;
  MtRect lock_btn;
  MtRect vis_btn;
  bool show_chevron;
  float indent_px;
  float indent_step;
} StudioOutlinerRowGeom;

int studio_tree_order(Studio *s, const MtEditorScene *scene,
                      bool respect_collapse);

// Panel ve klavye aynı satırları aynı sırada kullanır.
int studio_tree_rows(Studio *s, const MtEditorScene *scene);

typedef struct {
  MtRect row_rect;
  int depth;
  bool has_children;
  bool filtered;
} StudioOutlinerRowSpec;

/**
 * @brief Compute pixel-snapped, non-overlapping sub-rectangles for an Outliner
 * row across normal and narrow widths and arbitrary nesting depths.
 * @param spec Row rect, depth, children flag, and filter state.
 * @param m Resolved StudioMetrics (NULL falls back to default 100% metrics).
 * @param out Destination row geometry (unchanged on failure).
 * @return True on success, false if out is NULL or row_rect is invalid/too
 * small.
 */
bool studio_outliner_row_layout(StudioOutlinerRowSpec spec,
                                const StudioMetrics *m,
                                StudioOutlinerRowGeom *out);
