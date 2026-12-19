#ifndef MATHOT_EXAMPLE_OVERLAY_H
#define MATHOT_EXAMPLE_OVERLAY_H
#include "view.h"

#ifdef MATHOT_HAS_DEBUG
typedef struct {
  MtConsole *console;
  char input[72];
  bool editing;
} Overlay;

bool overlay_key(Overlay *overlay, uint32_t key);
bool overlay_draw(const Overlay *overlay, Canvas canvas);
#endif
#endif
