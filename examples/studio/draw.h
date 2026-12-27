#pragma once
#include "studio.h"

MtRect studio_ui_area(float x, float y, float w, float h);
void studio_ui_box_alpha(Studio *s, MtRect r, uint32_t rgb, float alpha);
void studio_ui_box(Studio *s, MtRect r, uint32_t rgb);
MtLine2 studio_ui_rect_line(MtRect r, MtColor color);
void studio_ui_submit_lines(Studio *s, const MtLine2 *lines, size_t count);
void studio_ui_submit_sprites(Studio *s, const MtSprite *sprites, size_t count);
void studio_ui_rounded_box_alpha(Studio *s, MtRect r, float radius,
                                 uint32_t rgb, float alpha);
void studio_ui_image(Studio *s, MtTexture tex, MtRect r, uint32_t tint);
float studio_ui_text_width(const Studio *s, int font, const char *text);

void studio_ui_label_draw(Studio *s, float x, float y, int font, uint32_t tint,
                          const char *text, float limit, bool ellipsize,
                          bool strict_ui);
void studio_ui_label(Studio *s, float x, float y, int font, uint32_t tint,
                     const char *text, float limit);
void studio_render_world(Studio *s, MtEditorScene *scene, MtRect v,
                         bool draw_grid_and_sel);
