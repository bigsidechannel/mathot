#ifndef MATHOT_STUDIO_SIM_INTERNAL_H
#define MATHOT_STUDIO_SIM_INTERNAL_H

#include "studio.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

MtEditorNode *studio_sim_find_node_by_id(MtEditorScene *scene, uint64_t id);

static inline int sim_open_side(const char *scene, const char *suffix,
                                FILE **fp) {
  char path[1100];
  if (!scene || !scene[0] ||
      SDL_snprintf(path, sizeof(path), "%s%s", scene, suffix) >=
          (int)sizeof(path))
    return -1;
  *fp = fopen(path, "rb");
  if (!*fp)
    return errno == ENOENT ? 0 : -1;
  return 1;
}

static inline int sim_next_nonspace(FILE *fp) {
  int ch;
  do {
    ch = fgetc(fp);
  } while (ch != EOF && SDL_isspace(ch));
  return ch;
}

static inline bool sim_read_uint(FILE *fp, const char *prefix, uint64_t max,
                                 uint64_t *value) {
  int ch = sim_next_nonspace(fp);
  for (; *prefix; ++prefix) {
    if (ch != *prefix)
      return false;
    ch = fgetc(fp);
  }
  if (ch < '0' || ch > '9')
    return false;
  uint64_t n = 0;
  do {
    const uint64_t digit = (uint64_t)(ch - '0');
    if (n > max / 10 || (n == max / 10 && digit > max % 10))
      return false;
    n = n * 10 + digit;
    ch = fgetc(fp);
  } while (ch >= '0' && ch <= '9');
  if (ch != EOF && !SDL_isspace(ch))
    return false;
  *value = n;
  return true;
}

static inline bool sim_finish_read(FILE *fp) {
  const bool complete = sim_next_nonspace(fp) == EOF && !ferror(fp);
  return fclose(fp) == 0 && complete;
}


bool studio_sim_rule_target_removed(const Studio *s, uint64_t id);
bool studio_sim_parse_poly_line_delim(char *body, char delim,
                                      unsigned long long *out_nid,
                                      int *out_count,
                                      MtVec2 out_verts[STUDIO_COLLIDER_MAX_VERTS]);
bool studio_sim_collider_basic_valid(const StudioCollider *c);
bool studio_sim_prefab_physics_valid(const StudioCollider *c);
bool studio_sim_switch_runtime_scene(Studio *s, const char *payload);
uint64_t studio_sim_phys_fnv(uint64_t h, const void *data, size_t n);
void studio_step_engine_systems(Studio *s, uint64_t step_ns);

#endif
