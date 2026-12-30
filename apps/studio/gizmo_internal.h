#ifndef MATHOT_STUDIO_GIZMO_INTERNAL_H
#define MATHOT_STUDIO_GIZMO_INTERNAL_H

#include "studio.h"
#include "widgets.h"
#include <math.h>
#include <stdio.h>

static const float kGizmoPi = 3.14159265358979323846f;
static const float kGizmoRadToDeg = 57.2957795130823208768f;

static inline float gizmo_clampf(float v, float lo, float hi) {
  return v < lo ? lo : (v > hi ? hi : v);
}

float studio_gizmo_window_density(const Studio *s);
const MtEditorNode *studio_gizmo_primary_node(const Studio *s);
const MtEditorNode *studio_gizmo_primary_for_drag(const Studio *s);
MtVec2 studio_gizmo_normalize_or(MtVec2 v, MtVec2 fallback);
bool studio_gizmo_world_axis_screen_dir(const Studio *s, MtVec2 origin_world,
                                        MtVec2 origin_screen, MtVec2 dir_world,
                                        MtVec2 fallback_screen, MtVec2 *out);

#endif
