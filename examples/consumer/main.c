#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>

static void mark_ready(void *context) { *(bool *)context = true; }

static bool verify_phase25_input(void) {
  if (!mt_key_valid(MT_KEY_SPACE) || mt_key_valid(MT_KEY_UNKNOWN))
    return false;
  const uint32_t space_sc = mt_key_to_scancode(MT_KEY_SPACE);
  if (space_sc == 0U || mt_key_from_scancode(space_sc) != MT_KEY_SPACE ||
      mt_key_from_scancode(99999U) != MT_KEY_UNKNOWN ||
      strcmp(mt_key_name(MT_KEY_SPACE), "Space") != 0)
    return false;

  MtInput *input = NULL;
  if (mt_input_create(10, &input) != MT_SUCCESS)
    return false;
  bool ok =
      mt_input_bind_action(input, 0, mt_binding_key(MT_KEY_SPACE)) ==
          MT_SUCCESS &&
      mt_input_bind_action(input, 0, mt_binding_mouse(MT_MOUSE_BUTTON_LEFT)) ==
          MT_SUCCESS &&
      mt_input_bind_action(input, 0, mt_binding_gamepad_button(MT_PAD_SOUTH)) ==
          MT_SUCCESS &&
      mt_input_bind_action(
          input, 0,
          mt_binding_gamepad_axis(MT_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                  MT_AXIS_POSITIVE, 0.5f)) == MT_SUCCESS &&
      mt_input_list_bindings(input, NULL, 0) == 4U &&
      mt_input_gamepad_connect(input, 1U) == MT_SUCCESS &&
      mt_input_push_key(input, 2, MT_KEY_SPACE, true) == MT_SUCCESS &&
      mt_input_push_mouse(input,
                          (MtMouseButtonEvent){.time_ns = 4,
                                               .button = MT_MOUSE_BUTTON_LEFT,
                                               .down = true}) == MT_SUCCESS &&
      mt_input_push_gamepad(input, (MtGamepadEvent){.time_ns = 6,
                                                    .device_id = 1U,
                                                    .button = MT_PAD_SOUTH,
                                                    .down = true}) ==
          MT_SUCCESS &&
      mt_input_push_gamepad_axis(
          input, (MtGamepadAxisEvent){.time_ns = 8,
                                      .device_id = 1U,
                                      .axis = MT_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                      .value = 0.8f}) == MT_SUCCESS;
  MtStep step;
  ok = ok && mt_input_step(input, 10, &step) && step.actions[0].held &&
       step.actions[0].presses == 1U;
  ok = ok &&
       mt_input_rebind_action(
           input, (MtActionRebind){.old_binding = mt_binding_key(MT_KEY_SPACE),
                                   .new_binding = mt_binding_key(MT_KEY_RETURN),
                                   .action = 0}) == MT_SUCCESS &&
       mt_input_unbind_action(input, mt_binding_mouse(MT_MOUSE_BUTTON_LEFT)) ==
           MT_SUCCESS &&
       mt_input_step(input, 20, &step) && step.actions[0].held &&
       mt_input_gamepad_disconnect(
           input, (MtGamepadDisconnect){.device_id = 1U, .time_ns = 25}) ==
           MT_SUCCESS &&
       mt_input_step(input, 30, &step) && !step.actions[0].held;
  mt_input_destroy(input);
  return ok;
}

static bool verify_phase25_font_and_window(void) {
#ifdef MATHOT_HAS_GRAPHICS
  static_assert(MT_EVENT_CLOSE == 0 && MT_EVENT_RESIZE == 1 &&
                    MT_EVENT_MINIMIZE == 2 && MT_EVENT_RESTORE == 3 &&
                    MT_EVENT_KEY_DOWN == 4 && MT_EVENT_KEY_UP == 5,
                "MtEventType legacy values must remain frozen");
  MtFontMetrics metrics = {0};
  MtVec2 font_size = {0};
  MtVec2 ui_size = {0};
  MtFont *bad_font = NULL;
  if (mt_font_metrics(NULL, &metrics) != MT_SUCCESS ||
      metrics.line_height <= 0.0f ||
      mt_font_measure(NULL, 1.0f, "Mathot", &font_size) != MT_SUCCESS ||
      mt_ui_text_measure("Mathot", 1.0f, &ui_size) != MT_SUCCESS ||
      font_size.x != ui_size.x || font_size.y != ui_size.y ||
      !mt_font_has_glyph(NULL, 'M') ||
      mt_font_load_memory("bad", 3, (MtFontConfig){.pixel_height = 16.0f},
                          &bad_font) != MT_ERROR_INVALID_ARGUMENT ||
      bad_font != NULL ||
      mt_ui_draw_text(NULL, NULL, (MtVec2){0, 0}, 1.0f, "Hi",
                      (MtColor){1, 1, 1, 1}) != MT_ERROR_INVALID_ARGUMENT ||
      mt_ui_draw_text_wrapped(NULL, NULL, (MtRect){0, 0, 64, 24}, 1.0f, "Hi",
                              (MtColor){1, 1, 1, 1}) !=
          MT_ERROR_INVALID_ARGUMENT)
    return false;
  mt_font_destroy(NULL);

  const MtWindowConfig legacy_cfg = {
      .title = "Mathot", .width = 640, .height = 360};
  if (legacy_cfg.fullscreen || legacy_cfg.vsync != MT_VSYNC_DEFAULT ||
      legacy_cfg.high_dpi || legacy_cfg.min_width != 0 ||
      legacy_cfg.min_height != 0 || legacy_cfg.icon.rgba != NULL)
    return false;
  MtWindow *win = NULL;
  const MtWindowConfig invalid_cfg = {.title = "Mathot",
                                      .width = 0,
                                      .height = 360,
                                      .fullscreen = true,
                                      .vsync = MT_VSYNC_MAILBOX,
                                      .high_dpi = true,
                                      .min_width = 320,
                                      .min_height = 240};
  if (mt_window_create(invalid_cfg, &win) != MT_ERROR_INVALID_ARGUMENT ||
      win != NULL || mt_window_fullscreen(NULL) || mt_window_high_dpi(NULL) ||
      mt_window_vsync(NULL) != MT_VSYNC_DEFAULT ||
      mt_window_text_input_active(NULL))
    return false;

  MtInput *win_input = NULL;
  if (mt_input_create(10, &win_input) != MT_SUCCESS)
    return false;
  bool ok =
      mt_input_bind_mouse(win_input, MT_MOUSE_BUTTON_RIGHT, 1) == MT_SUCCESS &&
      mt_input_bind_gamepad_axis(win_input, MT_GAMEPAD_AXIS_LEFT_X,
                                 MT_AXIS_POSITIVE, 0.4f, 2) == MT_SUCCESS &&
      mt_input_push_window_event(
          win_input, 100,
          (MtEvent){.type = MT_EVENT_MOUSE_BUTTON_DOWN,
                    .time_ns = 102,
                    .mouse_button = MT_MOUSE_BUTTON_RIGHT}) == MT_SUCCESS &&
      mt_input_push_window_event(win_input, 100,
                                 (MtEvent){.type = MT_EVENT_GAMEPAD_CONNECTED,
                                           .time_ns = 104,
                                           .gamepad_id = 3U}) == MT_SUCCESS &&
      mt_input_push_window_event(
          win_input, 100,
          (MtEvent){.type = MT_EVENT_GAMEPAD_AXIS,
                    .time_ns = 106,
                    .gamepad_id = 3U,
                    .gamepad_axis = MT_GAMEPAD_AXIS_LEFT_X,
                    .axis_value = 0.9f}) == MT_SUCCESS &&
      mt_input_push_window_event(win_input, 100,
                                 (MtEvent){.type = MT_EVENT_TEXT_INPUT,
                                           .time_ns = 108,
                                           .text = "A"}) == MT_SUCCESS;
  MtStep step;
  ok = ok && mt_input_step(win_input, 10, &step) && step.actions[1].held &&
       step.actions[2].held;
  mt_input_destroy(win_input);
  return ok;
#else
  MtFont *no_font = NULL;
  MtFontMetrics metrics = {.pixel_height = 7.0f};
  MtVec2 size = {3.0f, 4.0f};
  if (mt_font_load_memory("x", 1, (MtFontConfig){.pixel_height = 16.0f},
                          &no_font) != MT_ERROR_UNSUPPORTED ||
      no_font != NULL ||
      mt_font_metrics(NULL, &metrics) != MT_ERROR_UNSUPPORTED ||
      metrics.pixel_height != 7.0f ||
      mt_font_measure(NULL, 1.0f, "Hi", &size) != MT_ERROR_UNSUPPORTED ||
      size.x != 3.0f || size.y != 4.0f || mt_font_has_glyph(NULL, 'A'))
    return false;
  mt_font_destroy(NULL);
  return true;
#endif
}

int main(int argc, char **argv) {
  (void)argc;
  (void)argv;
  if (strcmp(mt_version(), EXPECTED_VERSION) != 0)
    return 1;
  MtJobQueue *queue = NULL;
  bool ready = false;
  if (mt_job_queue_create(1, &queue) != MT_SUCCESS)
    return 1;
  MtResult queued = mt_job_queue_submit(queue, mark_ready, &ready);
  if (mt_job_queue_destroy(queue) != MT_SUCCESS || queued != MT_SUCCESS ||
      !ready)
    return 1;
  MtVec2 direction;
  if (mt_vec2_normalize((MtVec2){3, 4}, &direction) != MT_SUCCESS ||
      direction.x < 0.59f)
    return 1;
  const MtCamera2 camera = {.position = {10, 20}, .zoom = 2};
  MtVec2 pixel, world;
  if (mt_camera2_world_to_screen(camera, 640, 360, (MtVec2){15, 23}, &pixel) !=
          MT_SUCCESS ||
      pixel.x != 330 || pixel.y != 174 ||
      mt_camera2_screen_to_world(camera, 640, 360, pixel, &world) !=
          MT_SUCCESS ||
      world.x != 15 || world.y != 23)
    return 1;
  static const MtAnimFrame frames[] = {
      {.frame_index = 2, .duration_ns = 100000000ULL},
      {.frame_index = 5, .duration_ns = 100000000ULL},
  };
  const MtAnimClip clip = {
      .frames = frames, .frame_count = 2, .mode = MT_ANIM_LOOP};
  MtAnimState anim;
  uint32_t anim_frame = 0;
  if (mt_anim_init(clip, &anim) != MT_SUCCESS ||
      mt_anim_step(clip, &anim, 150000000ULL) != MT_SUCCESS ||
      mt_anim_current_frame(clip, &anim, &anim_frame) != MT_SUCCESS ||
      anim_frame != 5)
    return 1;
  MtHit2 hit;
  if (mt_collide_aabb2((MtAabb2){{0, 0}, {2, 2}}, (MtAabb2){{2, 0}, {4, 2}},
                       &hit) != MT_SUCCESS ||
      !hit.hit || !hit.touching)
    return 1;
  static const uint32_t tile_data[4] = {1, 2, 0, 3};
  const MtTilemap2 map = {.tiles = tile_data,
                          .columns = 2,
                          .rows = 2,
                          .origin = {0, 0},
                          .tile_size = {2, 2}};
  MtTileCoord cell;
  if (mt_tilemap_world_to_cell(map, (MtVec2){2.5f, 2.5f}, &cell) !=
          MT_SUCCESS ||
      cell.column != 1 || cell.row != 1)
    return 1;
  uint32_t generated[16], scratch[16];
  const MtProcGen2D generator = {.columns = 4, .rows = 4};
  const MtCaveSpec cave = {.scratch = {scratch, 16}, .wall_percent = 0};
  if (mt_procgen2d_cave(generator, cave, (MtProcGrid){generated, 16}) !=
          MT_SUCCESS ||
      generated[0] != 1 || generated[5] != 0)
    return 1;
  MtParticlePool2 *particles = NULL;
  if (mt_particles2_create((MtParticleConfig){.capacity = 4, .seed = 7},
                           &particles) != MT_SUCCESS)
    return 1;
  mt_particles2_destroy(particles);
  if (mt_particles2_live_bytes() != 0)
    return 1;
  MtRect ctrl;
  if (mt_ui_control_rect("Başlat", 1.5f, (MtVec2){4, 2}, (MtVec2){0, 0},
                         &ctrl) != MT_SUCCESS ||
      ctrl.width <= 0 || ctrl.height <= 0)
    return 1;
  if (!verify_phase25_input() || !verify_phase25_font_and_window())
    return 1;
  MtSave *save = NULL;
  int64_t val = 0;
  if (mt_save_create(&save) != MT_SUCCESS ||
      mt_save_set(save, "k",
                  (MtSaveValue){.type = MT_SAVE_INT, .integer = 7}) !=
          MT_SUCCESS ||
      mt_save_get_int(save, "k", &val) != MT_SUCCESS || val != 7)
    return 1;
  mt_save_destroy(save);
  printf("mathot %s\n", mt_version());
#ifdef MATHOT_HAS_GRAPHICS
  if (mt_renderer_stats(NULL).frames)
    return 1;
  puts("graphics");
#endif
#ifdef MATHOT_HAS_FILES
  if (argc == 2) {
    MtVfs *files = NULL;
    MtResources *resources = NULL;
    MtAsset asset;
    bool ok = mt_vfs_open_package(argv[1], &files) == MT_SUCCESS &&
              mt_resources_create(files, &resources) == MT_SUCCESS &&
              mt_asset_acquire(resources, "images/red.png", MT_ASSET_IMAGE,
                               &asset) == MT_SUCCESS &&
              mt_asset_image(resources, asset)->rgba[0] > 200;
#ifdef MATHOT_HAS_AUDIO
    MtAudio *audio = NULL;
    MtVoice voice;
    float pcm[512];
    ok = ok &&
         mt_audio_create(resources, MT_AUDIO_OFFLINE, &audio) == MT_SUCCESS &&
         mt_asset_acquire(resources, "audio/tone.flac", MT_ASSET_BYTES,
                          &asset) == MT_SUCCESS &&
         mt_audio_play(audio, asset, (MtPlayback){.volume = 1}, &voice) ==
             MT_SUCCESS &&
         mt_audio_mix(audio, pcm, 256) == MT_SUCCESS;
    mt_audio_destroy(audio);
    if (ok)
      puts("audio");
#endif
    mt_resources_destroy(resources);
    mt_vfs_close(files);
    if (!ok)
      return 1;
    puts("files");
  }
#endif
  return 0;
}
