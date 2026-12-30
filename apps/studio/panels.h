#pragma once
#include "studio.h"

void panel_thumbnail_tex(Studio *s, MtTexture tex, float aspect, MtRect r);
void panel_thumbnail_region(Studio *s, MtTexture tex, MtVec2 uv0, MtVec2 uv1,
                            float aspect, MtRect r);
void panel_thumbnail(Studio *s, Media *m, MtRect r);
int panel_find_node_index(const MtEditorScene *scene, uint64_t id);
void panel_tree(Studio *s, MtEditorScene *scene);
void panel_inspector(Studio *s, MtEditorScene *scene);
void drawer_timeline_browser(Studio *s, float rx, float ry, float rw, float rh);
void drawer_anim_browser(Studio *s, float rx, float ry, float rw, float rh);
void drawer_lighting_browser(Studio *s, float rx, float ry, float rw, float rh);
void drawer_particles_browser(Studio *s, float rx, float ry, float rw,
                              float rh);
void drawer_systems_browser(Studio *s, float rx, float ry, float rw, float rh);
void panel_browser(Studio *s);
void panel_output_log(Studio *s);
float bottom_panel_header(Studio *s, float y, float w);
