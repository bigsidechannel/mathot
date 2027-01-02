/* Phase 2.5 public C23 SDK ABI & backward-compatibility test.
 * Exercises both legacy 1.x / 2.0.0 call patterns unchanged and the new
 * window, multi-device input, and custom/fallback font APIs. */
#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>

static_assert(MT_ACTIONS == 32, "MT_ACTIONS frozen");
static_assert(MT_BINDINGS == 64, "MT_BINDINGS frozen");
static_assert(MT_INPUT_EVENTS == 256, "MT_INPUT_EVENTS frozen");
static_assert(MT_GAMEPADS == 8, "MT_GAMEPADS frozen");
static_assert(MT_KEY_UNKNOWN == 0, "MT_KEY_UNKNOWN frozen");
static_assert(MT_KEY_A == 4, "MT_KEY_A frozen");
static_assert(MT_KEY_SPACE == 44, "MT_KEY_SPACE frozen");
static_assert(MT_KEY_COUNT == 512, "MT_KEY_COUNT frozen");
static_assert(MT_FONT_MAX_BYTES == 32 * 1024 * 1024,
              "MT_FONT_MAX_BYTES frozen");
static_assert(MT_FONT_MAX_PIXEL_HEIGHT == 256,
              "MT_FONT_MAX_PIXEL_HEIGHT frozen");

#ifdef MATHOT_HAS_GRAPHICS
static_assert(MT_EVENT_CLOSE == 0, "MT_EVENT_CLOSE frozen");
static_assert(MT_EVENT_RESIZE == 1, "MT_EVENT_RESIZE frozen");
static_assert(MT_EVENT_MINIMIZE == 2, "MT_EVENT_MINIMIZE frozen");
static_assert(MT_EVENT_RESTORE == 3, "MT_EVENT_RESTORE frozen");
static_assert(MT_EVENT_KEY_DOWN == 4, "MT_EVENT_KEY_DOWN frozen");
static_assert(MT_EVENT_KEY_UP == 5, "MT_EVENT_KEY_UP frozen");
static_assert(MT_EVENT_MOUSE_MOVE == 6, "MT_EVENT_MOUSE_MOVE frozen");
static_assert(MT_EVENT_MOUSE_BUTTON_DOWN == 7,
              "MT_EVENT_MOUSE_BUTTON_DOWN frozen");
static_assert(MT_EVENT_MOUSE_BUTTON_UP == 8, "MT_EVENT_MOUSE_BUTTON_UP frozen");
static_assert(MT_EVENT_MOUSE_WHEEL == 9, "MT_EVENT_MOUSE_WHEEL frozen");
static_assert(MT_EVENT_TEXT_INPUT == 10, "MT_EVENT_TEXT_INPUT frozen");
static_assert(MT_EVENT_GAMEPAD_CONNECTED == 11,
              "MT_EVENT_GAMEPAD_CONNECTED frozen");
static_assert(MT_EVENT_GAMEPAD_DISCONNECTED == 12,
              "MT_EVENT_GAMEPAD_DISCONNECTED frozen");
static_assert(MT_EVENT_GAMEPAD_BUTTON_DOWN == 13,
              "MT_EVENT_GAMEPAD_BUTTON_DOWN frozen");
static_assert(MT_EVENT_GAMEPAD_BUTTON_UP == 14,
              "MT_EVENT_GAMEPAD_BUTTON_UP frozen");
static_assert(MT_EVENT_GAMEPAD_AXIS == 15, "MT_EVENT_GAMEPAD_AXIS frozen");
static_assert(MT_EVENT_TEXT_MAX == 64, "MT_EVENT_TEXT_MAX frozen");
static_assert(MT_VSYNC_DEFAULT == 0 && MT_VSYNC_ON == 1 && MT_VSYNC_OFF == 2 &&
                  MT_VSYNC_MAILBOX == 3 && MT_VSYNC_ADAPTIVE == 4,
              "MtVsyncMode frozen");
#endif

static int test_legacy_input_and_ui(void) {
  MtInput *input = nullptr;
  if (mt_input_create(10, &input) != MT_SUCCESS)
    return 1;
  if (mt_input_bind(input, 4U, 0) != MT_SUCCESS) {
    mt_input_destroy(input);
    return 2;
  }
  MtKeyBinding legacy_list[4];
  if (mt_input_get_bindings(input, legacy_list, 4) != 1U ||
      legacy_list[0].key != 4U || legacy_list[0].action != 0U) {
    mt_input_destroy(input);
    return 3;
  }
  const MtKeyEvent press = {.time_ns = 5, .key = 4U, .down = true};
  MtStep step = {0};
  if (mt_input_push(input, press) != MT_SUCCESS ||
      !mt_input_step(input, 10, &step) || !step.actions[0].held ||
      step.actions[0].presses != 1U) {
    mt_input_destroy(input);
    return 4;
  }
  if (mt_input_rebind(
          input, (MtKeyRebind){.old_key = 4U, .new_key = 7U, .action = 0U}) !=
          MT_SUCCESS ||
      mt_input_unbind(input, 7U) != MT_SUCCESS ||
      mt_input_get_bindings(input, nullptr, 0) != 0U) {
    mt_input_destroy(input);
    return 5;
  }
  mt_input_destroy(input);

  MtVec2 measured = {0};
  char wrapped[64] = {0};
  MtUiTextLayout layout = {0};
  MtRect ctrl = {0};
  if (mt_ui_text_measure("Hello", 1.0f, &measured) != MT_SUCCESS ||
      measured.x <= 0.0f || measured.y <= 0.0f ||
      mt_ui_text_wrap(
          "Hello Mathot",
          (MtUiTextWrapSpec){.scale = 1.0f, .max_width = 48.0f, .max_lines = 2},
          wrapped, sizeof(wrapped), &layout) != MT_SUCCESS ||
      layout.line_count < 1U ||
      mt_ui_control_rect("OK", 1.0f, (MtVec2){2, 2}, (MtVec2){0, 0}, &ctrl) !=
          MT_SUCCESS ||
      ctrl.width <= 0.0f)
    return 6;
  return 0;
}

static int test_phase25_input_ergonomics(void) {
  if (!mt_key_valid(MT_KEY_W) || mt_key_valid(MT_KEY_UNKNOWN) ||
      mt_key_from_scancode(mt_key_to_scancode(MT_KEY_ESCAPE)) !=
          MT_KEY_ESCAPE ||
      mt_key_from_scancode(0U) != MT_KEY_UNKNOWN ||
      mt_key_from_scancode(1024U) != MT_KEY_UNKNOWN ||
      strcmp(mt_key_name(MT_KEY_ESCAPE), "Escape") != 0 ||
      strcmp(mt_key_name(MT_KEY_UNKNOWN), "Unknown") != 0)
    return 10;

  MtInput *input = nullptr;
  if (mt_input_create(10, &input) != MT_SUCCESS)
    return 11;

  const MtInputBinding k = mt_binding_key(MT_KEY_W);
  const MtInputBinding m = mt_binding_mouse(MT_MOUSE_BUTTON_LEFT);
  const MtInputBinding gb = mt_binding_gamepad_button(MT_PAD_SOUTH);
  const MtInputBinding ga =
      mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_LEFT_Y, MT_AXIS_NEGATIVE, 0.5f);
  if (mt_input_bind_action(input, 2, k) != MT_SUCCESS ||
      mt_input_bind_action(input, 2, m) != MT_SUCCESS ||
      mt_input_bind_action(input, 2, gb) != MT_SUCCESS ||
      mt_input_bind_action(input, 2, ga) != MT_SUCCESS) {
    mt_input_destroy(input);
    return 12;
  }
  /* Conflict & invalid binding must preserve existing bindings. */
  if (mt_input_bind_action(input, 3, k) != MT_ERROR_INVALID_ARGUMENT ||
      mt_input_bind_action(input, 2, (MtInputBinding){0}) !=
          MT_ERROR_INVALID_ARGUMENT ||
      mt_input_bind_gamepad_axis(input, MT_GAMEPAD_AXIS_LEFT_TRIGGER,
                                 MT_AXIS_NEGATIVE, 0.5f,
                                 2) != MT_ERROR_INVALID_ARGUMENT ||
      mt_input_list_bindings(input, nullptr, 0) != 4U) {
    mt_input_destroy(input);
    return 13;
  }
  MtActionBinding listed[4] = {0};
  if (mt_input_list_bindings(input, listed, 4) != 4U) {
    mt_input_destroy(input);
    return 14;
  }
  if (mt_input_gamepad_connect(input, 7U) != MT_SUCCESS ||
      mt_input_push_key(input, 2, MT_KEY_W, true) != MT_SUCCESS ||
      mt_input_push_mouse(input,
                          (MtMouseButtonEvent){.time_ns = 3,
                                               .button = MT_MOUSE_BUTTON_LEFT,
                                               .down = true}) != MT_SUCCESS ||
      mt_input_push_gamepad(input, (MtGamepadEvent){.time_ns = 4,
                                                    .device_id = 7U,
                                                    .button = MT_PAD_SOUTH,
                                                    .down = true}) !=
          MT_SUCCESS ||
      mt_input_push_gamepad_axis(
          input, (MtGamepadAxisEvent){.time_ns = 5,
                                      .device_id = 7U,
                                      .axis = MT_GAMEPAD_AXIS_LEFT_Y,
                                      .value = -0.75f}) != MT_SUCCESS) {
    mt_input_destroy(input);
    return 15;
  }
  MtStep step = {0};
  if (!mt_input_step(input, 10, &step) || !step.actions[2].held ||
      step.actions[2].presses != 1U) {
    mt_input_destroy(input);
    return 16;
  }
  if (mt_input_unbind_action(input, k) != MT_SUCCESS ||
      mt_input_unbind_action(input, m) != MT_SUCCESS ||
      !mt_input_step(input, 20, &step) || !step.actions[2].held ||
      mt_input_gamepad_disconnect(
          input, (MtGamepadDisconnect){.device_id = 7U, .time_ns = 22}) !=
          MT_SUCCESS ||
      !mt_input_step(input, 30, &step) || step.actions[2].held) {
    mt_input_destroy(input);
    return 17;
  }
  mt_input_destroy(input);
  return 0;
}

static int test_phase25_font_and_window(void) {
#ifdef MATHOT_HAS_GRAPHICS
  MtFontMetrics metrics = {0};
  MtVec2 fsize = {0};
  MtVec2 tsize = {0};
  MtFont *sentinel = nullptr;
  if (mt_font_metrics(nullptr, &metrics) != MT_SUCCESS ||
      metrics.line_height <= 0.0f ||
      mt_font_measure(nullptr, 1.5f, "Mathot\n2D", &fsize) != MT_SUCCESS ||
      mt_ui_text_measure("Mathot\n2D", 1.5f, &tsize) != MT_SUCCESS ||
      fsize.x != tsize.x || fsize.y != tsize.y ||
      !mt_font_has_glyph(nullptr, 'A'))
    return 20;
  /* Corrupt TTF, missing file, and invalid args must preserve outputs. */
  MtFontMetrics keep_metrics = {.pixel_height = 42.0f};
  MtVec2 keep_size = {9.0f, 11.0f};
  if (mt_font_load_memory("NOT_A_TTF", 9, (MtFontConfig){.pixel_height = 16.0f},
                          &sentinel) != MT_ERROR_INVALID_ARGUMENT ||
      sentinel != nullptr ||
      mt_font_load_file("/nonexistent/mathot/no_such_font.ttf",
                        (MtFontConfig){.pixel_height = 16.0f},
                        &sentinel) != MT_ERROR_IO ||
      sentinel != nullptr ||
      mt_font_measure(nullptr, 0.0f, "Hi", &keep_size) !=
          MT_ERROR_INVALID_ARGUMENT ||
      keep_size.x != 9.0f || keep_size.y != 11.0f ||
      mt_font_metrics(nullptr, nullptr) != MT_ERROR_INVALID_ARGUMENT ||
      keep_metrics.pixel_height != 42.0f ||
      mt_ui_draw_text(nullptr, nullptr, (MtVec2){0, 0}, 1.0f, "Hi",
                      (MtColor){1, 1, 1, 1}) != MT_ERROR_INVALID_ARGUMENT ||
      mt_ui_draw_text_wrapped(nullptr, nullptr, (MtRect){0, 0, 100, 32}, 1.0f,
                              "Hi", (MtColor){1, 1, 1, 1}) !=
          MT_ERROR_INVALID_ARGUMENT)
    return 21;
  mt_font_destroy(nullptr);

  /* Window config legacy zero-init defaults & pre-SDL validation. */
  const MtWindowConfig legacy_cfg = {
      .title = "Compat", .width = 320, .height = 240};
  if (legacy_cfg.fullscreen || legacy_cfg.vsync != MT_VSYNC_DEFAULT ||
      legacy_cfg.high_dpi || legacy_cfg.min_width != 0 ||
      legacy_cfg.min_height != 0 || legacy_cfg.icon.rgba != nullptr)
    return 22;
  MtWindow *win = nullptr;
  if (mt_window_create(
          (MtWindowConfig){
              .title = "Compat", .width = 320, .height = 240, .min_width = 400},
          &win) != MT_ERROR_INVALID_ARGUMENT ||
      win != nullptr ||
      mt_window_create(
          (MtWindowConfig){
              .title = "Compat",
              .width = 320,
              .height = 240,
              .icon = {.width = 16, .height = 16, .rgba = nullptr}},
          &win) != MT_ERROR_INVALID_ARGUMENT ||
      win != nullptr || mt_window_fullscreen(nullptr) ||
      mt_window_high_dpi(nullptr) ||
      mt_window_vsync(nullptr) != MT_VSYNC_DEFAULT ||
      mt_window_text_input_active(nullptr))
    return 23;

  /* Window event -> MtInput bridge across all new device classes. */
  MtInput *input = nullptr;
  if (mt_input_create(10, &input) != MT_SUCCESS)
    return 24;
  bool ok =
      mt_input_bind_key(input, MT_KEY_A, 0) == MT_SUCCESS &&
      mt_input_bind_mouse(input, MT_MOUSE_BUTTON_MIDDLE, 1) == MT_SUCCESS &&
      mt_input_bind_gamepad(input, MT_PAD_EAST, 2) == MT_SUCCESS &&
      mt_input_bind_gamepad_axis(input, MT_GAMEPAD_AXIS_RIGHT_X,
                                 MT_AXIS_POSITIVE, 0.5f, 3) == MT_SUCCESS &&
      mt_input_push_window_event(
          input, 1000,
          (MtEvent){.type = MT_EVENT_KEY_DOWN,
                    .time_ns = 1001,
                    .key = mt_key_to_scancode(MT_KEY_A)}) == MT_SUCCESS &&
      mt_input_push_window_event(
          input, 1000,
          (MtEvent){.type = MT_EVENT_MOUSE_BUTTON_DOWN,
                    .time_ns = 1002,
                    .mouse_button = MT_MOUSE_BUTTON_MIDDLE}) == MT_SUCCESS &&
      mt_input_push_window_event(input, 1000,
                                 (MtEvent){.type = MT_EVENT_GAMEPAD_CONNECTED,
                                           .time_ns = 1003,
                                           .gamepad_id = 5U}) == MT_SUCCESS &&
      mt_input_push_window_event(input, 1000,
                                 (MtEvent){.type = MT_EVENT_GAMEPAD_BUTTON_DOWN,
                                           .time_ns = 1004,
                                           .gamepad_id = 5U,
                                           .gamepad_button = MT_PAD_EAST}) ==
          MT_SUCCESS &&
      mt_input_push_window_event(
          input, 1000,
          (MtEvent){.type = MT_EVENT_GAMEPAD_AXIS,
                    .time_ns = 1005,
                    .gamepad_id = 5U,
                    .gamepad_axis = MT_GAMEPAD_AXIS_RIGHT_X,
                    .axis_value = 0.8f}) == MT_SUCCESS &&
      mt_input_push_window_event(input, 1000,
                                 (MtEvent){.type = MT_EVENT_MOUSE_MOVE,
                                           .time_ns = 1006,
                                           .mouse_x = 12.0f,
                                           .mouse_y = 24.0f}) == MT_SUCCESS &&
      mt_input_push_window_event(input, 1000,
                                 (MtEvent){.type = MT_EVENT_MOUSE_WHEEL,
                                           .time_ns = 1007,
                                           .wheel_y = 1.0f}) == MT_SUCCESS;
  MtStep step = {0};
  ok = ok && mt_input_step(input, 10, &step) && step.actions[0].held &&
       step.actions[1].held && step.actions[2].held && step.actions[3].held;
  mt_input_destroy(input);
  if (!ok)
    return 25;
  puts("ABI_COMPAT_PHASE25_OK graphics=1");
  return 0;
#else
  MtFont *no_font = nullptr;
  MtFontMetrics metrics = {.pixel_height = 13.0f};
  MtVec2 size = {5.0f, 6.0f};
  if (mt_font_load_file("x.ttf", (MtFontConfig){.pixel_height = 16.0f},
                        &no_font) != MT_ERROR_UNSUPPORTED ||
      no_font != nullptr ||
      mt_font_load_memory("x", 1, (MtFontConfig){.pixel_height = 16.0f},
                          &no_font) != MT_ERROR_UNSUPPORTED ||
      no_font != nullptr ||
      mt_font_metrics(nullptr, &metrics) != MT_ERROR_UNSUPPORTED ||
      metrics.pixel_height != 13.0f ||
      mt_font_measure(nullptr, 1.0f, "Hi", &size) != MT_ERROR_UNSUPPORTED ||
      size.x != 5.0f || size.y != 6.0f || mt_font_has_glyph(nullptr, 'A'))
    return 26;
  mt_font_destroy(nullptr);
  puts("ABI_COMPAT_PHASE25_OK graphics=0");
  return 0;
#endif
}

int main(void) {
  int rc = test_legacy_input_and_ui();
  if (rc != 0)
    return rc;
  rc = test_phase25_input_ergonomics();
  if (rc != 0)
    return rc;
  return test_phase25_font_and_window();
}
