#include <mathot/ui.h>
#include <stddef.h>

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
#endif
