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

#endif
