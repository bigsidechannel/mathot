#ifndef MT_UI_INTERNAL_H
#define MT_UI_INTERNAL_H
#include <stdbool.h>
#include <stdint.h>

bool mt_ui_decode_utf8(const char **cursor, uint32_t *out);
bool mt_ui_embedded_has_glyph(uint32_t cp);
#endif
