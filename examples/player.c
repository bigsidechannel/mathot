#include "studio/studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv) {
  if (argc != 6) {
    fprintf(stderr,
            "Kullanim: mathot-player <scene> <input> <state> <w> <h>\n");
    return EXIT_FAILURE;
  }
  const uint32_t width = (uint32_t)atoi(argv[4]);
  const uint32_t height = (uint32_t)atoi(argv[5]);
  if (width < 320 || height < 240)
    return EXIT_FAILURE;

  MtWindow *window = NULL;
  Studio s = {.drag_asset = -1, .field = -1, .edit_field = -1, .sky = true};
  bool ok = mt_editor_app_init(&s.app, width, height) == MT_SUCCESS &&
            mt_window_create(
                (MtWindowConfig){"mathot   ·   Bağımsız Oyuncu", width, height},
                &window) == MT_SUCCESS &&
            mt_renderer_create(window, &s.renderer) == MT_SUCCESS &&
            studio_load(&s);
  if (ok) {
    MtEditorScene loaded = {0};
    mt_editor_scene_init(&loaded);
    ok = mt_editor_scene_load(argv[1], &loaded) == MT_SUCCESS;
    if (ok) {
      mt_editor_scene_free(&s.app.scene);
      s.app.scene = loaded;
      s.app.selected = s.app.scene.count > 0 ? 0 : SIZE_MAX;
      s.home_zoom = fminf((float)width / 16.0f, (float)height / 9.0f);
      s.app.camera = (MtCamera2){.zoom = s.home_zoom};
      ok = mt_editor_app_command(&s.app, MT_ECMD_ADD_RULE) == MT_SUCCESS &&
           mt_editor_app_command(&s.app, MT_ECMD_TOGGLE_PLAY) == MT_SUCCESS &&
           mt_editor_preview_pause(&s.app.preview) == MT_SUCCESS;
    } else {
      mt_editor_scene_free(&loaded);
    }
  }
  if (ok) {
    FILE *fp = fopen(argv[2], "r");
    ok = fp != NULL;
    unsigned long long step_ns = 0;
    int dx = 0, dy = 0;
    while (ok && fscanf(fp, "%llu %d %d", &step_ns, &dx, &dy) == 3)
      ok = studio_sim_step(&s.app, (uint64_t)step_ns, dx, dy);
    if (fp)
      fclose(fp);
  }
  if (ok) {
    FILE *out = fopen(argv[3], "w");
    ok = out != NULL;
    if (out) {
      fprintf(out, "viewport 0 0 %u %u\n", width, height);
      fprintf(out, "score %lld\n", (long long)s.app.preview_score);
      fprintf(out, "steps %llu\n",
              (unsigned long long)s.app.preview.step_count);
      for (size_t i = 0; i < s.app.preview.runtime.count; ++i) {
        const MtEditorNode *n = &s.app.preview.runtime.nodes[i];
        fprintf(out, "node %llu %.6f %.6f %.6f %.6f %.6f\n",
                (unsigned long long)n->id, (double)n->transform.translation.x,
                (double)n->transform.translation.y,
                (double)n->transform.scale.x, (double)n->transform.scale.y,
                (double)n->transform.radians);
      }
      fclose(out);
    }
  }
  int frames = 0;
  bool running = true;
  const MtRect full = {0, 0, (float)width, (float)height};
  while (ok && running) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT ||
          ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        running = false;
    }
    if (!running)
      break;
    ok = studio_draw_scene_only(&s, &s.app.preview.runtime, full) &&
         mt_renderer_present(s.renderer, (MtColor){.009f, .012f, .018f, 1}) ==
             MT_SUCCESS;
    if (ok && frames == 2) {
      printf("PLAYER_READY 0 0 %u %u\n", width, height);
      fflush(stdout);
    }
    if (++frames >= 180)
      break;
    SDL_Delay(16);
  }
  studio_unload(&s);
  mt_editor_app_shutdown(&s.app);
  mt_renderer_destroy(s.renderer);
  mt_window_destroy(window);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
