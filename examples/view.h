#ifndef MATHOT_EXAMPLE_VIEW_H
#define MATHOT_EXAMPLE_VIEW_H
#include <mathot/mathot.h>

// Yalnız sahne örneğinin çizim yardımcıları.
MtResult landscape(MtRenderer *renderer, bool night, MtTexture *out);

typedef struct {
  MtRenderer *renderer;
  MtTexture pixel;
} Canvas;

bool label(Canvas canvas, MtVec2 position, float scale, const char *text,
           MtColor color);
#endif
