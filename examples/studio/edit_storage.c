#include "studio.h"
#include <limits.h>

/* Her başarılı büyütmede yeni alanı sıfırla. Hata halinde eski alanı koru. */
static void *grow(void *data, size_t *cap, size_t n, size_t stride) {
  if (n <= *cap)
    return data;
  if (n > INT_MAX || n > SIZE_MAX / stride)
    return NULL;
  size_t next = *cap ? *cap : 8;
  while (next < n)
    next *= 2;
  if (next > INT_MAX || next > SIZE_MAX / stride)
    next = n;
  unsigned char *out = SDL_realloc(data, next * stride);
  if (!out)
    return NULL;
  SDL_memset(out + *cap * stride, 0, (next - *cap) * stride);
  *cap = next;
  return out;
}

bool studio_reserve_layers(Studio *s, size_t count) {
  if (count <= s->layers_capacity)
    return true;
  void *next = grow(s->layers, &s->layers_capacity, count, sizeof *s->layers);
  if (!next)
    return false;
  s->layers = next;
  return true;
}

bool studio_reserve_prefabs(Studio *s, size_t count) {
  if (count <= s->prefab_refs_capacity)
    return true;
  void *next = grow(s->prefab_refs, &s->prefab_refs_capacity, count,
                    sizeof *s->prefab_refs);
  if (!next)
    return false;
  s->prefab_refs = next;
  return true;
}

bool studio_reserve_meta(Studio *s, size_t count) {
  if (count <= s->node_meta_capacity)
    return true;
  void *next =
      grow(s->node_meta, &s->node_meta_capacity, count, sizeof *s->node_meta);
  if (!next)
    return false;
  s->node_meta = next;
  return true;
}

/* Bu depolar yalnız editör tarafından oluşturulur. */
bool studio_edit_init(Studio *s) {
  s->tile_hist = SDL_calloc(32, sizeof *s->tile_hist);
  s->rule_hist = SDL_calloc(16, sizeof *s->rule_hist);
  return s->tile_hist && s->rule_hist && studio_reserve_layers(s, 3) &&
         studio_reserve_prefabs(s, 3) && studio_reserve_meta(s, 1);
}

void studio_edit_free(Studio *s) {
  SDL_free(s->tile_hist);
  SDL_free(s->rule_hist);
  SDL_free(s->node_meta);
  SDL_free(s->layers);
  SDL_free(s->prefab_refs);
}
