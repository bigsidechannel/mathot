#include <mathot/ui.h>
#include <math.h>
#include <stddef.h>

static bool finite_rect(MtRect r) {
  return isfinite(r.x) && isfinite(r.y) && isfinite(r.width) &&
         isfinite(r.height) && r.width > 0 && r.height > 0;
}

MtResult mt_ui_menu_step(MtMenu *menu, const MtStep *step, bool *confirmed) {
  if (!menu || !step || !confirmed || menu->selected >= menu->count ||
      menu->previous >= MT_ACTIONS || menu->next >= MT_ACTIONS ||
      menu->confirm >= MT_ACTIONS || menu->previous == menu->next ||
      menu->confirm == menu->previous || menu->confirm == menu->next)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "menu_step",
                   "Invalid menu, actions or step");
  uint64_t selected =
      (uint64_t)menu->selected + step->actions[menu->next].presses;
  selected += menu->count - step->actions[menu->previous].presses % menu->count;
  menu->selected = (unsigned)(selected % menu->count);
  *confirmed = step->actions[menu->confirm].presses != 0;
  return MT_SUCCESS;
}

static bool valid_align(MtAlign align) {
  return align == MT_ALIGN_START || align == MT_ALIGN_CENTER ||
         align == MT_ALIGN_END;
}

typedef struct {
  float origin;
  float span;
  float length;
  float margin;
  MtAlign align;
} AxisLayout;

static float align_axis(AxisLayout axis) {
  if (axis.align == MT_ALIGN_CENTER)
    return axis.origin + (axis.span - axis.length) * 0.5f + axis.margin;
  if (axis.align == MT_ALIGN_END)
    return axis.origin + axis.span - axis.length - axis.margin;
  return axis.origin + axis.margin;
}

MtResult mt_ui_anchor_rect(MtRect viewport, MtVec2 size, MtAlign horizontal,
                           MtAlign vertical, MtVec2 margin, MtRect *out) {
  if (!out || !finite_rect(viewport) || !isfinite(size.x) ||
      !isfinite(size.y) || size.x <= 0 || size.y <= 0 ||
      !valid_align(horizontal) || !valid_align(vertical) ||
      !isfinite(margin.x) || !isfinite(margin.y))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "anchor_rect",
                   "Invalid viewport, size, alignment or margin");
  const float x = align_axis(
      (AxisLayout){viewport.x, viewport.width, size.x, margin.x, horizontal});
  const float y = align_axis(
      (AxisLayout){viewport.y, viewport.height, size.y, margin.y, vertical});
  if (!isfinite(x) || !isfinite(y))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "anchor_rect",
                   "Non-finite anchored coordinates");
  *out = (MtRect){x, y, size.x, size.y};
  return MT_SUCCESS;
}

#ifdef MATHOT_HAS_GRAPHICS
MtResult mt_ui_panel(MtRenderer *renderer, MtTexture texture, MtRect bounds,
                     MtColor tint) {
  MtSprite panel = {.texture = texture,
                    .center = {bounds.x + bounds.width * 0.5f,
                               bounds.y + bounds.height * 0.5f},
                    .size = {bounds.width, bounds.height},
                    .tint = tint,
                    .screen_space = true};
  return mt_renderer_sprites(renderer, (MtCamera2){.zoom = 1}, &panel, 1);
}

MtResult mt_ui_rect(MtRenderer *renderer, MtRect bounds, MtColor color) {
  if (!finite_rect(bounds))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "rect",
                   "Invalid rectangle bounds");
  const MtLine2 bar = {
      .start = {bounds.x, bounds.y + bounds.height * 0.5f},
      .end = {bounds.x + bounds.width, bounds.y + bounds.height * 0.5f},
      .color = color,
      .thickness = bounds.height,
      .screen_space = true};
  return mt_renderer_lines(renderer, (MtCamera2){.zoom = 1}, &bar, 1);
}
#endif
