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

static bool widgets_valid(const MtUiWidget *widgets, size_t count) {
  if (count > 0 && widgets == NULL)
    return false;
  for (size_t i = 0; i < count; ++i) {
    if (!finite_rect(widgets[i].bounds))
      return false;
  }
  return true;
}

static size_t first_enabled(const MtUiWidget *widgets, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    if (widgets[i].enabled)
      return i;
  }
  return MT_UI_NO_FOCUS;
}

static size_t step_enabled(const MtUiWidget *widgets, size_t count,
                           size_t start, int dir) {
  for (size_t offset = 1; offset <= count; ++offset) {
    const size_t idx = dir > 0 ? (start + offset) % count
                               : (start + count - (offset % count)) % count;
    if (widgets[idx].enabled)
      return idx;
  }
  return MT_UI_NO_FOCUS;
}

MtResult mt_ui_focus_step(MtUiFocus *focus, const MtUiWidget *widgets,
                          size_t count, const MtStep *step, MtUiEvent *out) {
  if (!focus || !step || !out || !widgets_valid(widgets, count) ||
      focus->previous >= MT_ACTIONS || focus->next >= MT_ACTIONS ||
      focus->confirm >= MT_ACTIONS || focus->previous == focus->next ||
      focus->confirm == focus->previous || focus->confirm == focus->next)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "focus_step",
                   "Invalid focus state, widgets or step");

  size_t current = focus->focused;
  if (current >= count || !widgets[current].enabled) {
    current = first_enabled(widgets, count);
  }
  if (current == MT_UI_NO_FOCUS) {
    focus->focused = MT_UI_NO_FOCUS;
    *out = (MtUiEvent){
        .activated = false,
        .activated_index = MT_UI_NO_FOCUS,
        .activated_id = 0,
        .focused_index = MT_UI_NO_FOCUS,
    };
    return MT_SUCCESS;
  }

  const unsigned next_p = step->actions[focus->next].presses;
  const unsigned prev_p = step->actions[focus->previous].presses;
  if (next_p > prev_p) {
    for (unsigned i = 0; i < next_p - prev_p; ++i)
      current = step_enabled(widgets, count, current, 1);
  } else if (prev_p > next_p) {
    for (unsigned i = 0; i < prev_p - next_p; ++i)
      current = step_enabled(widgets, count, current, -1);
  }

  focus->focused = current;
  const bool activated = step->actions[focus->confirm].presses != 0;
  *out = (MtUiEvent){
      .activated = activated,
      .activated_index = activated ? current : MT_UI_NO_FOCUS,
      .activated_id = activated ? widgets[current].id : 0,
      .focused_index = current,
  };
  return MT_SUCCESS;
}

MtResult mt_ui_pointer_hit(const MtUiWidget *widgets, size_t count,
                           MtVec2 pointer, bool pressed, MtUiFocus *focus,
                           MtUiEvent *out) {
  if (!out || !widgets_valid(widgets, count) || !isfinite(pointer.x) ||
      !isfinite(pointer.y))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "pointer_hit",
                   "Invalid widgets or pointer");

  size_t hit_index = MT_UI_NO_FOCUS;
  for (size_t i = 0; i < count; ++i) {
    if (!widgets[i].enabled)
      continue;
    const MtRect r = widgets[i].bounds;
    if (pointer.x >= r.x && pointer.x < r.x + r.width && pointer.y >= r.y &&
        pointer.y < r.y + r.height) {
      hit_index = i;
      break;
    }
  }

  size_t focused = focus ? focus->focused : MT_UI_NO_FOCUS;
  const bool activated = pressed && hit_index != MT_UI_NO_FOCUS;
  if (activated && focus) {
    focus->focused = hit_index;
    focused = hit_index;
  }
  *out = (MtUiEvent){
      .activated = activated,
      .activated_index = activated ? hit_index : MT_UI_NO_FOCUS,
      .activated_id = activated ? widgets[hit_index].id : 0,
      .focused_index = focused,
  };
  return MT_SUCCESS;
}

MtResult mt_ui_pointer_hover(const MtUiWidget *widgets, size_t count,
                             MtVec2 pointer, MtUiFocus *focus, MtUiEvent *out) {
  if (!out || !widgets_valid(widgets, count) || !isfinite(pointer.x) ||
      !isfinite(pointer.y))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "pointer_hover",
                   "Invalid widgets or pointer");

  size_t hit_index = MT_UI_NO_FOCUS;
  for (size_t i = 0; i < count; ++i) {
    if (!widgets[i].enabled)
      continue;
    const MtRect r = widgets[i].bounds;
    if (pointer.x >= r.x && pointer.x < r.x + r.width && pointer.y >= r.y &&
        pointer.y < r.y + r.height) {
      hit_index = i;
      break;
    }
  }

  if (hit_index != MT_UI_NO_FOCUS && focus)
    focus->focused = hit_index;
  *out = (MtUiEvent){
      .activated = false,
      .activated_index = MT_UI_NO_FOCUS,
      .activated_id = 0,
      .focused_index = focus ? focus->focused : MT_UI_NO_FOCUS,
  };
  return MT_SUCCESS;
}

MtResult mt_ui_control_rect(const char *utf8, float scale, MtVec2 padding,
                            MtVec2 origin, MtRect *out) {
  if (!out || !isfinite(padding.x) || !isfinite(padding.y) || padding.x < 0 ||
      padding.y < 0 || !isfinite(origin.x) || !isfinite(origin.y))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "control_rect",
                   "Invalid padding or origin");
  MtVec2 text_size = {0};
  const MtResult res = mt_ui_text_measure(utf8, scale, &text_size);
  if (res != MT_SUCCESS)
    return res;
  const float w = text_size.x + 2.0f * padding.x * scale;
  const float h = text_size.y + 2.0f * padding.y * scale;
  const MtRect rect = {origin.x, origin.y, w, h};
  if (!finite_rect(rect))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "ui", "control_rect",
                   "Control rectangle must have positive finite size");
  *out = rect;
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
