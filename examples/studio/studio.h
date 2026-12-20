#ifndef MATHOT_STUDIO_H
#define MATHOT_STUDIO_H
#include <SDL3/SDL.h>
#include <mathot/mathot.h>

enum { LIB_MAX = 64, GLYPHS = 128, ICONS = 24, HIT_MAX = 256 };
typedef struct {
  char path[MT_SCENE_ASSET_PATH_MAX], name[MT_SCENE_ASSET_PATH_MAX];
  MtTexture texture;
  float aspect;
  bool audio, broken;
} Media;

typedef enum {
  COMMAND,
  TOOL,
  SELECT,
  VISIBLE,
  PROPERTY,
  CENTER,
  GRID,
  FILTER,
  ASSET,
  BACKDROP,
  BROWSER_PREV,
  BROWSER_NEXT,
  RENAME,
  PARENT_PICK,
  PARENT_CLEAR
} Action;
typedef struct {
  MtRect area;
  Action action;
  int index;
} Hit;
typedef struct {
  MtEditorApp app;
  MtRenderer *renderer;
  SDL_Window *window;
  MtEditorLayout layout;
  MtVec2 mouse, grab;
  bool pan, grid, sky, ok, editing, opened, picking_parent, dragged_field;
  char input[MT_SCENE_NODE_NAME_MAX];
  MtTexture glyph[3][GLYPHS], icons[ICONS], valley;
  int advances[3][GLYPHS];
  Media media[LIB_MAX];
  int count, filter, offset, row, drag_asset, field, edit_field;
  float start_x, start_value, home_zoom;
  uint64_t gesture;
  SDL_AudioStream *sound;
  Hit hits[HIT_MAX];
  int hit_count;
  int expected_density;
} Studio;

bool studio_load(Studio *s);
void studio_unload(Studio *s);
int studio_glyph(Uint32 ch);
Media *studio_find(Studio *s, const char *path);
void studio_import(Studio *s, const char *path);
bool studio_listen(Studio *s, const Media *m);
bool studio_draw(Studio *s);
bool studio_inside(MtRect r, MtVec2 p);
void studio_status(Studio *s, const char *text);
bool studio_check_placement(const Studio *s, int step);
bool studio_check_inspector(const Studio *s, int step, bool reload);
bool studio_check_history(const Studio *s, int step);
#endif
