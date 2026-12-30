#include <mathot/mathot.h>
#include "check.h"
#include <math.h>

static bool near_f(float a, float b) { return fabsf(a - b) < 1e-4f; }

static void check_focus_and_disabled(void) {
  const MtUiWidget widgets[4] = {
      {.id = 10, .bounds = {0, 0, 100, 30}, .enabled = false},
      {.id = 20, .bounds = {0, 40, 100, 30}, .enabled = true},
      {.id = 30, .bounds = {0, 80, 100, 30}, .enabled = false},
      {.id = 40, .bounds = {0, 120, 100, 30}, .enabled = true},
  };
  MtUiFocus focus = {.focused = 0, .previous = 0, .next = 1, .confirm = 2};
  MtStep step = {.end_ns = 10000000ULL};
  MtUiEvent ev = {0};

  /* Başlangıçta devre dışı (0) -> ilk etkin (1) seçilmeli. */
  CHECK(mt_ui_focus_step(&focus, widgets, 4, &step, &ev) == MT_SUCCESS);
  CHECK(focus.focused == 1 && ev.focused_index == 1 && !ev.activated);

  /* İleri -> devre dışı (2) atlanıp (3) seçilmeli. */
  step.actions[1].presses = 1;
  CHECK(mt_ui_focus_step(&focus, widgets, 4, &step, &ev) == MT_SUCCESS);
  CHECK(focus.focused == 3 && ev.focused_index == 3 && !ev.activated);

  /* Tekrar ileri -> başa sarıp devre dışı (0) atlanarak (1) seçilmeli ve onay.
   */
  step.actions[1].presses = 1;
  step.actions[2].presses = 1;
  CHECK(mt_ui_focus_step(&focus, widgets, 4, &step, &ev) == MT_SUCCESS);
  CHECK(focus.focused == 1 && ev.activated && ev.activated_index == 1 &&
        ev.activated_id == 20);

  /* Geri -> (3) seçilmeli. */
  step.actions[1].presses = 0;
  step.actions[2].presses = 0;
  step.actions[0].presses = 1;
  CHECK(mt_ui_focus_step(&focus, widgets, 4, &step, &ev) == MT_SUCCESS);
  CHECK(focus.focused == 3 && !ev.activated);

  /* Tümü devre dışıysa MT_UI_NO_FOCUS ve onay yok. */
  const MtUiWidget all_disabled[2] = {
      {.id = 1, .bounds = {0, 0, 50, 20}, .enabled = false},
      {.id = 2, .bounds = {0, 30, 50, 20}, .enabled = false},
  };
  step.actions[0].presses = 0;
  step.actions[2].presses = 1;
  CHECK(mt_ui_focus_step(&focus, all_disabled, 2, &step, &ev) == MT_SUCCESS);
  CHECK(focus.focused == MT_UI_NO_FOCUS && ev.focused_index == MT_UI_NO_FOCUS);
  CHECK(!ev.activated && ev.activated_index == MT_UI_NO_FOCUS &&
        ev.activated_id == 0);
}

static void check_pointer_and_scaling(void) {
  const MtVec2 padding = {8.0f, 4.0f};
  const MtVec2 origin = {10.0f, 20.0f};
  MtRect r1 = {0};
  MtRect r2 = {0};
  MtRect r15 = {0};
  CHECK(mt_ui_control_rect("Başlat", 1.0f, padding, origin, &r1) == MT_SUCCESS);
  CHECK(mt_ui_control_rect("Başlat", 1.5f, padding, origin, &r15) ==
        MT_SUCCESS);
  CHECK(mt_ui_control_rect("Başlat", 2.0f, padding, origin, &r2) == MT_SUCCESS);

  /* Farklı ölçeklerde etkileşim alanları ölçekle orantılı büyümeli. */
  CHECK(near_f(r15.width, r1.width * 1.5f));
  CHECK(near_f(r15.height, r1.height * 1.5f));
  CHECK(near_f(r2.width, r1.width * 2.0f));
  CHECK(near_f(r2.height, r1.height * 2.0f));
  CHECK(r2.x == origin.x && r2.y == origin.y);

  const MtUiWidget widgets[2] = {
      {.id = 100, .bounds = r1, .enabled = false},
      {.id = 200, .bounds = r2, .enabled = true},
  };
  MtUiFocus focus = {
      .focused = MT_UI_NO_FOCUS, .previous = 0, .next = 1, .confirm = 2};
  MtUiEvent ev = {0};

  /* Devre dışı (0) alanına tıklama etkinleştirme üretmemeli, etkin (1)
   * yakalamalı. */
  const MtVec2 inside_r2_only = {r1.x + r1.width + 2.0f, r1.y + 2.0f};
  CHECK(mt_ui_pointer_hit(widgets, 2, inside_r2_only, true, &focus, &ev) ==
        MT_SUCCESS);
  CHECK(ev.activated && ev.activated_index == 1 && ev.activated_id == 200);
  CHECK(focus.focused == 1 && ev.focused_index == 1);

  /* Basılı değilken etkinleşme olmamalı. */
  CHECK(mt_ui_pointer_hit(widgets, 2, inside_r2_only, false, &focus, &ev) ==
        MT_SUCCESS);
  CHECK(!ev.activated && ev.activated_index == MT_UI_NO_FOCUS);
}

static void check_invalid_inputs(void) {
  MtUiFocus bad_focus = {.previous = 1, .next = 1, .confirm = 2};
  MtStep step = {0};
  MtUiEvent ev = {.activated = true, .activated_id = 99};
  CHECK(mt_ui_focus_step(&bad_focus, NULL, 0, &step, &ev) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(ev.activated && ev.activated_id == 99);

  MtRect rect = {1, 2, 3, 4};
  CHECK(mt_ui_control_rect("Test", 0.0f, (MtVec2){4, 4}, (MtVec2){0, 0},
                           &rect) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_control_rect("Test", 1.0f, (MtVec2){-1, 4}, (MtVec2){0, 0},
                           &rect) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_ui_control_rect("", 1.0f, (MtVec2){0, 0}, (MtVec2){0, 0}, &rect) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(rect.width == 3 && rect.height == 4);
}

static void check_mouse_to_keyboard_handoff(void) {
  const MtUiWidget widgets[4] = {
      {.id = 1, .bounds = {10, 10, 100, 30}, .enabled = false},
      {.id = 2, .bounds = {10, 50, 100, 30}, .enabled = true},
      {.id = 3, .bounds = {10, 90, 100, 30}, .enabled = true},
      {.id = 4, .bounds = {10, 130, 100, 30}, .enabled = true},
  };
  MtUiFocus focus = {
      .focused = MT_UI_NO_FOCUS, .previous = 0, .next = 1, .confirm = 2};
  MtUiEvent ev = {0};

  /* Fareyle denetim 2 uzerine gel -> odak=2, etkinlesme yok. */
  CHECK(mt_ui_pointer_hover(widgets, 4, (MtVec2){20, 100}, &focus, &ev) ==
        MT_SUCCESS);
  CHECK(focus.focused == 2 && ev.focused_index == 2 && !ev.activated);

  /* Bos alana ve devre disi denetime (0) gecis odagi bozmamali. */
  CHECK(mt_ui_pointer_hover(widgets, 4, (MtVec2){300, 300}, &focus, &ev) ==
        MT_SUCCESS);
  CHECK(focus.focused == 2 && ev.focused_index == 2 && !ev.activated);
  CHECK(mt_ui_pointer_hover(widgets, 4, (MtVec2){20, 20}, &focus, &ev) ==
        MT_SUCCESS);
  CHECK(focus.focused == 2 && ev.focused_index == 2 && !ev.activated);

  /* Klavye ileri -> 3. */
  MtStep step = {.end_ns = 10000000ULL};
  step.actions[1].presses = 1;
  CHECK(mt_ui_focus_step(&focus, widgets, 4, &step, &ev) == MT_SUCCESS);
  CHECK(focus.focused == 3 && ev.focused_index == 3);

  /* Fareyle 1'e tikla -> etkinlesir ve odak=1. */
  CHECK(mt_ui_pointer_hit(widgets, 4, (MtVec2){20, 60}, true, &focus, &ev) ==
        MT_SUCCESS);
  CHECK(ev.activated && ev.activated_index == 1 && ev.activated_id == 2 &&
        focus.focused == 1);

  /* Bos alana tiklama odagi korur. */
  CHECK(mt_ui_pointer_hit(widgets, 4, (MtVec2){400, 400}, true, &focus, &ev) ==
        MT_SUCCESS);
  CHECK(!ev.activated && focus.focused == 1 && ev.focused_index == 1);

  /* Klavye geri -> devre disi (0) atlanip 3'e sarar. */
  step.actions[1].presses = 0;
  step.actions[0].presses = 1;
  CHECK(mt_ui_focus_step(&focus, widgets, 4, &step, &ev) == MT_SUCCESS);
  CHECK(focus.focused == 3 && ev.focused_index == 3);

  /* Gecersiz argumanlar odak ve ciktiyi korur. */
  MtUiEvent keep = {.activated = true, .activated_id = 77, .focused_index = 3};
  CHECK(mt_ui_pointer_hover(widgets, 4, (MtVec2){NAN, 0}, &focus, &keep) ==
        MT_ERROR_INVALID_ARGUMENT);
  CHECK(focus.focused == 3 && keep.activated && keep.activated_id == 77);
}

int main(void) {
  check_focus_and_disabled();
  check_pointer_and_scaling();
  check_invalid_inputs();
  check_mouse_to_keyboard_handoff();
  return 0;
}
