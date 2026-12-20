#include "studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

static double now_ms(void) {
  return (double)SDL_GetPerformanceCounter() * 1000.0 /
         (double)SDL_GetPerformanceFrequency();
}

static size_t current_rss_kb(void) {
#ifdef _WIN32
  PROCESS_MEMORY_COUNTERS pmc = {0};
  if (K32GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
    return (size_t)(pmc.WorkingSetSize / 1024U);
  return 0;
#else
  FILE *fp = fopen("/proc/self/status", "r");
  if (!fp)
    return 0;
  char line[256];
  size_t kb = 0;
  while (fgets(line, sizeof(line), fp)) {
    unsigned long long v = 0;
    if (sscanf(line, "VmRSS: %llu kB", &v) == 1) {
      kb = (size_t)v;
      break;
    }
  }
  fclose(fp);
  return kb;
#endif
}

static int cmp_double(const void *a, const void *b) {
  const double da = *(const double *)a;
  const double db = *(const double *)b;
  return (da > db) - (da < db);
}

bool studio_check_perf(Studio *s, int step, const char *proj_dir, int count) {
  if (count < 1 || count > 2048)
    return false;
  if (step == 0) {
    if (!studio_new_project(s, proj_dir, "Perf Sahne"))
      return false;
    const char *assets[3] = {"sprites/player.png", "sprites/box.png",
                             "sprites/goal.png"};
    const int cols = 16;
    for (int i = 0; i < count; ++i) {
      const float x = (float)(i % cols - cols / 2) * 0.9f;
      const float y = (float)(i / cols - count / (cols * 2)) * 0.9f;
      MtEditorNode n = {
          .id = s->app.next_id++,
          .visible = true,
          .transform = {.translation = {x, y}, .scale = {0.75f, 0.75f}},
      };
      SDL_snprintf(n.name, sizeof(n.name), "Nesne_%d", i + 1);
      SDL_strlcpy(n.asset, assets[i % 3], sizeof(n.asset));
      if (mt_editor_scene_add(&s->app.scene, n) != MT_SUCCESS)
        return false;
    }
    return mt_editor_scene_save(&s->app.scene, s->scene_path) == MT_SUCCESS &&
           studio_tiles_save(&s->tiles, s->scene_path) &&
           studio_rules_save(s->studio_rules, s->studio_rule_count,
                             s->scene_path);
  }
  if (step == 1) {
    const double t0 = now_ms();
    if (!studio_open_project(s, proj_dir))
      return false;
    const double open_ms = now_ms() - t0;

    const double s0 = now_ms();
    const int picks = 100;
    for (int i = 0; i < picks; ++i) {
      const MtEditorNode *n =
          &s->app.scene.nodes[(size_t)i % s->app.scene.count];
      const MtVec2 scr = {
          s->layout.viewport.x + s->layout.viewport.width * 0.5f +
              (n->transform.translation.x - s->app.camera.position.x) *
                  s->app.camera.zoom,
          s->layout.viewport.y + s->layout.viewport.height * 0.5f -
              (n->transform.translation.y - s->app.camera.position.y) *
                  s->app.camera.zoom,
      };
      mt_editor_app_click(&s->app, scr);
    }
    const double select_ms = (now_ms() - s0) / (double)picks;

    const double w0 = now_ms();
    const bool saved =
        mt_editor_scene_save(&s->app.scene, s->scene_path) == MT_SUCCESS &&
        studio_tiles_save(&s->tiles, s->scene_path) &&
        studio_rules_save(s->studio_rules, s->studio_rule_count, s->scene_path);
    const double save_ms = now_ms() - w0;
    if (!saved)
      return false;

    double frame_ms[60] = {0};
    for (int i = 0; i < 60; ++i) {
      const double f0 = now_ms();
      if (!studio_draw(s) ||
          mt_renderer_present(s->renderer, (MtColor){.010f, .012f, .016f, 1}) !=
              MT_SUCCESS)
        return false;
      frame_ms[i] = now_ms() - f0;
    }
    qsort(frame_ms, 60, sizeof(double), cmp_double);
    const double p50 = frame_ms[30];
    const double p95 = frame_ms[57];
    const size_t rss_kb = current_rss_kb();
    printf("PERF_OK nodes=%zu open_ms=%.3f select_ms=%.4f save_ms=%.3f "
           "frame_p50_ms=%.3f frame_p95_ms=%.3f rss_mb=%.2f\n",
           s->app.scene.count, open_ms, select_ms, save_ms, p50, p95,
           (double)rss_kb / 1024.0);
    fflush(stdout);
    return true;
  }
  return true;
}
