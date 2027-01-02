#ifndef MT_RENDERER_HOOKS_H
#define MT_RENDERER_HOOKS_H
#include <mathot/renderer.h>

typedef struct MtRendererCleanup {
  void (*fn)(MtRenderer *renderer, void *ctx);
  void *ctx;
  struct MtRendererCleanup *prev;
  struct MtRendererCleanup *next;
} MtRendererCleanup;

void mt_renderer_hook_attach(MtRenderer *renderer, MtRendererCleanup *node);
void mt_renderer_hook_detach(MtRenderer *renderer, MtRendererCleanup *node);
#endif
