#include <mathot/mathot.h>
#include "check.h"
#include <limits.h>

int main(void) {
  MtMenu menu = {.count = 3, .previous = 0, .next = 1, .confirm = 2};
  MtStep step = {.end_ns = 10};
  bool confirmed = true;
  step.actions[0].presses = 1;
  CHECK(mt_ui_menu_step(&menu, &step, &confirmed) == MT_SUCCESS);
  CHECK(menu.selected == 2 && !confirmed);
  step.actions[0].presses = 0;
  step.actions[1].presses = 2;
  step.actions[2].presses = 1;
  CHECK(mt_ui_menu_step(&menu, &step, &confirmed) == MT_SUCCESS);
  CHECK(menu.selected == 1 && confirmed);
  step.actions[0].presses = UINT_MAX;
  step.actions[1].presses = UINT_MAX;
  step.actions[2] = (MtAction){.held = true};
  CHECK(mt_ui_menu_step(&menu, &step, &confirmed) == MT_SUCCESS);
  CHECK(menu.selected == 1 && !confirmed);
  menu.confirm = menu.previous;
  CHECK(mt_ui_menu_step(&menu, &step, &confirmed) == MT_ERROR_INVALID_ARGUMENT);
  menu.confirm = MT_ACTIONS;
  CHECK(mt_ui_menu_step(&menu, &step, &confirmed) == MT_ERROR_INVALID_ARGUMENT);
  menu.count = 0;
  menu.confirm = 2;
  CHECK(mt_ui_menu_step(&menu, &step, &confirmed) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(menu.selected == 1 && !confirmed);
  return 0;
}
