#pragma once
#include "draw.h"

typedef enum {
  BTN_DEFAULT = 0,
  BTN_PRIMARY,
  BTN_PLAY,
  BTN_PAUSE,
  BTN_STOP,
  BTN_TAB,
  BTN_GHOST
} ButtonVariant;

enum { ARROW_UP = -2, ARROW_DOWN = -3, ARROW_LEFT = -4, ARROW_RIGHT = -5 };

void studio_ui_rounded_framed_alpha(Studio *s, MtRect r, float radius,
                                    uint32_t bg, uint32_t edge, float bg_alpha);
void studio_ui_rounded_framed(Studio *s, MtRect r, float radius, uint32_t bg,
                              uint32_t edge);
void studio_ui_focus_ring(Studio *s, MtRect r);
void studio_ui_focus_framed(Studio *s, MtRect r, float radius, uint32_t bg);
void studio_ui_left_accent_bar(Studio *s, MtRect r, uint32_t rgb);
void studio_ui_icon_md(Studio *s, int i, float x, float y, uint32_t tint);
void studio_ui_icon_sm(Studio *s, int i, float x, float y, uint32_t tint);
void studio_ui_lock_icon(Studio *s, float x, float y, bool locked,
                         uint32_t tint);
void studio_ui_copy_icon(Studio *s, float x, float y, uint32_t tint);
void studio_ui_chevron_icon(Studio *s, float x, float y, bool expanded,
                            uint32_t tint);
void studio_ui_search_icon(Studio *s, float x, float y, uint32_t tint);
void studio_ui_label_ui(Studio *s, float x, float y, int font, uint32_t tint,
                        const char *text, float limit);
void studio_ui_label_right(Studio *s, float right_x, float y, int font,
                           uint32_t tint, const char *text, float limit);
void studio_ui_label_right_ui(Studio *s, float right_x, float y, int font,
                              uint32_t tint, const char *text, float limit);
void studio_ui_label_numeric(Studio *s, float right_x, float y, int font,
                             uint32_t tint, const char *text, float limit);
void studio_ui_stroke(Studio *s, MtVec2 from, MtVec2 to, float thickness,
                      uint32_t rgb);
bool studio_ui_hot(Studio *s, MtRect r, Action a, int i);
bool studio_ui_hot_disabled(Studio *s, MtRect r, Action a, int i);
void studio_ui_ui_button(Studio *s, MtRect r, Action a, int i, int glyph,
                         const char *name, bool active, bool disabled,
                         ButtonVariant variant);
void studio_ui_button(Studio *s, MtRect r, Action a, int i, int glyph,
                      const char *name, bool active);
void studio_ui_ghost_button(Studio *s, MtRect r, Action a, int i, int glyph,
                            const char *name, bool active);
