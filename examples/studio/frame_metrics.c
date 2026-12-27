#if defined(__linux__)
#define _GNU_SOURCE
#include <dlfcn.h>
#endif
#include "studio.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#include <psapi.h>
#endif

/** @brief LD_PRELOAD bellek tahsis probu anlık görüntüsü (yalnız test). */
typedef struct {
  uint64_t malloc_calls;
  uint64_t calloc_calls;
  uint64_t realloc_calls;
  uint64_t free_calls;
  uint64_t alloc_bytes;
  uint64_t proc_allocs;
  uint64_t proc_reallocs;
} StudioAllocSnapshot;

#if defined(__linux__)
typedef void (*AllocProbeResetFn)(void);
typedef void (*AllocProbeReadFn)(StudioAllocSnapshot *out);

static AllocProbeResetFn g_probe_reset = NULL;
static AllocProbeReadFn g_probe_read = NULL;
static bool g_probe_checked = false;

static void alloc_probe_resolve(void) {
  if (g_probe_checked)
    return;
  g_probe_checked = true;
  void *s_reset = dlsym(RTLD_DEFAULT, "mt_alloc_probe_reset");
  void *s_read = dlsym(RTLD_DEFAULT, "mt_alloc_probe_read");
  if (s_reset && s_read) {
    memcpy(&g_probe_reset, &s_reset, sizeof(g_probe_reset));
    memcpy(&g_probe_read, &s_read, sizeof(g_probe_read));
  }
}
#endif

static bool alloc_probe_available(void) {
#if defined(__linux__)
  alloc_probe_resolve();
  return g_probe_reset != NULL && g_probe_read != NULL;
#else
  return false;
#endif
}

static void alloc_probe_reset(void) {
#if defined(__linux__)
  alloc_probe_resolve();
  if (g_probe_reset)
    g_probe_reset();
#endif
}

static StudioAllocSnapshot alloc_probe_read(void) {
  StudioAllocSnapshot snap = {0};
#if defined(__linux__)
  alloc_probe_resolve();
  if (g_probe_read)
    g_probe_read(&snap);
#endif
  return snap;
}

static double now_us(void) {
  return (double)SDL_GetPerformanceCounter() * 1e6 /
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

static int cmp_u64(const void *a, const void *b) {
  const uint64_t ua = *(const uint64_t *)a;
  const uint64_t ub = *(const uint64_t *)b;
  return (ua > ub) - (ua < ub);
}

static uint64_t fnv1a_bytes(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static uint64_t compute_state_hash(const Studio *s, bool play_mode) {
  const MtEditorScene *sc = play_mode ? &s->app.preview.runtime : &s->app.scene;
  uint64_t h = 14695981039346656037ULL;
  h = fnv1a_bytes(h, &sc->count, sizeof(sc->count));
  for (size_t i = 0; i < sc->count; ++i) {
    const MtEditorNode *n = &sc->nodes[i];
    h = fnv1a_bytes(h, &n->id, sizeof(n->id));
    h = fnv1a_bytes(h, &n->visible, sizeof(n->visible));
    h = fnv1a_bytes(h, &n->transform, sizeof(n->transform));
  }
  if (play_mode) {
    h = fnv1a_bytes(h, &s->app.preview_score, sizeof(s->app.preview_score));
    h = fnv1a_bytes(h, &s->app.preview.step_count,
                    sizeof(s->app.preview.step_count));
    h = fnv1a_bytes(h, &s->app.preview.elapsed_ns,
                    sizeof(s->app.preview.elapsed_ns));
    h = fnv1a_bytes(h, &s->anim_runtime_count, sizeof(s->anim_runtime_count));
    for (int i = 0; i < s->anim_runtime_count; ++i) {
      const StudioAnimRuntime *rt = &s->anim_runtime[i];
      h = fnv1a_bytes(h, &rt->node_id, sizeof(rt->node_id));
      h = fnv1a_bytes(h, &rt->state.current, sizeof(rt->state.current));
      h = fnv1a_bytes(h, &rt->state.frame_elapsed_ns,
                      sizeof(rt->state.frame_elapsed_ns));
      h = fnv1a_bytes(h, &rt->state.finished, sizeof(rt->state.finished));
    }
  }
  return h;
}

static bool save_capture_png(Studio *s, bool (*draw_editor)(Studio *),
                             MtRect full, MtColor clear_bg, const char *path) {
  if (!path || !path[0])
    return true;
  MtImage img = {0};
  for (int attempt = 0; attempt < 8; ++attempt) {
    const bool drawn =
        draw_editor ? draw_editor(s)
                    : studio_draw_scene_only(s, &s->app.preview.runtime, full);
    if (!drawn)
      return false;
    const MtResult res = mt_renderer_capture(s->renderer, clear_bg, &img);
    if (res != MT_SUCCESS) {
      fprintf(stderr, "frame_perf capture err: attempt=%d res=%d\n", attempt,
              (int)res);
      mt_image_free(&img);
      return false;
    }
    if (img.rgba && img.width > 0 && img.height > 0)
      break;
    mt_image_free(&img);
    SDL_PumpEvents();
    SDL_Delay(16);
  }
  if (!img.rgba || img.width == 0 || img.height == 0) {
    mt_image_free(&img);
    return false;
  }
  SDL_Surface *surf = SDL_CreateSurfaceFrom((int)img.width, (int)img.height,
                                            SDL_PIXELFORMAT_RGBA32, img.rgba,
                                            (int)img.width * 4);
  const bool saved = surf && SDL_SavePNG(surf, path);
  SDL_DestroySurface(surf);
  mt_image_free(&img);
  return saved;
}

bool studio_run_frame_perf(Studio *s, bool (*draw_editor)(Studio *),
                           bool play_mode, const char *shot_png) {
  const bool is_player = !draw_editor;
  enum { WARMUP = 15, MEASURED = 120 };
  if (!s || !s->renderer)
    return false;

  /* Test-only kamera hizalaması: iki süreçte aynı sahne kadrajı. */
  const MtRect full = {0.0f, 0.0f, (float)s->app.width, (float)s->app.height};
  const MtRect vp = is_player ? full : s->layout.viewport;
  s->home_zoom = fminf(vp.width / 16.0f, vp.height / 9.0f);
  s->app.camera = (MtCamera2){.zoom = s->home_zoom};

  if (play_mode && !s->app.playing) {
    if (mt_editor_app_command(&s->app, MT_ECMD_TOGGLE_PLAY) != MT_SUCCESS)
      return false;
    studio_anim_runtime_start(s);
  }
  const MtColor clear_bg =
      (is_player || play_mode)
          ? (MtColor){.009f, .012f, .018f, 1.0f}
          : studio_theme_color(studio_theme_current()->background, 1.0f);

  /* Isınma kareleri: ilk kare tampon/pool kurulumları ölçümden ayrılır. */
  for (int w = 0; w < WARMUP; ++w) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT ||
          ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        fprintf(stderr, "frame_perf fail: quit event during warmup w=%d\n", w);
        return false;
      }
    }
    if (play_mode && !studio_project_advance(s, STUDIO_TICK_NS, 0, 0)) {
      fprintf(stderr, "frame_perf fail: advance during warmup w=%d\n", w);
      return false;
    }
    const bool drawn =
        draw_editor ? draw_editor(s)
                    : studio_draw_scene_only(s, &s->app.preview.runtime, full);
    if (!drawn || mt_renderer_present(s->renderer, clear_bg) != MT_SUCCESS) {
      fprintf(stderr,
              "frame_perf fail: draw/present during warmup w=%d drawn=%d\n", w,
              drawn ? 1 : 0);
      return false;
    }
  }

  const size_t rss_before_kb = current_rss_kb();
  const uint64_t tex_destroyed_before =
      mt_renderer_stats(s->renderer).textures_destroyed;

  double step_us[MEASURED] = {0};
  double draw_us[MEASURED] = {0};
  double cpu_us[MEASURED] = {0};
  double present_us[MEASURED] = {0};
  double total_us[MEASURED] = {0};
  uint64_t draw_calls[MEASURED] = {0};
  uint64_t frame_allocs[MEASURED] = {0};
  uint64_t frame_reallocs[MEASURED] = {0};

  uint64_t malloc_sum = 0, calloc_sum = 0, realloc_sum = 0, free_sum = 0;
  uint64_t bytes_sum = 0, proc_allocs_sum = 0, proc_reallocs_sum = 0;
  uint64_t step_alloc_sum = 0, draw_alloc_sum = 0, present_alloc_sum = 0;
  uint64_t step_realloc_sum = 0, draw_realloc_sum = 0, present_realloc_sum = 0;

  for (int f = 0; f < MEASURED; ++f) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT ||
          ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
        return false;
    }
    const int dx = (f < MEASURED / 2) ? 1 : -1;

    alloc_probe_reset();
    const double t0 = now_us();
    if (play_mode && !studio_project_advance(s, STUDIO_TICK_NS, dx, 0))
      return false;
    const double t1 = now_us();
    const StudioAllocSnapshot a_step = alloc_probe_read();

    alloc_probe_reset();
    const double t2 = now_us();
    const bool drawn =
        draw_editor ? draw_editor(s)
                    : studio_draw_scene_only(s, &s->app.preview.runtime, full);
    const double t3 = now_us();
    const StudioAllocSnapshot a_draw = alloc_probe_read();
    if (!drawn)
      return false;

    alloc_probe_reset();
    const double t4 = now_us();
    const MtResult pres = mt_renderer_present(s->renderer, clear_bg);
    const double t5 = now_us();
    const StudioAllocSnapshot a_pres = alloc_probe_read();
    if (pres != MT_SUCCESS) {
      fprintf(stderr, "frame_perf fail: present f=%d res=%d\n", f, (int)pres);
      return false;
    }

    step_us[f] = t1 - t0;
    draw_us[f] = t3 - t2;
    cpu_us[f] = step_us[f] + draw_us[f];
    present_us[f] = t5 - t4;
    total_us[f] = cpu_us[f] + present_us[f];
    draw_calls[f] = mt_renderer_stats(s->renderer).draw_calls;

    const uint64_t s_a =
        a_step.malloc_calls + a_step.calloc_calls + a_step.realloc_calls;
    const uint64_t d_a =
        a_draw.malloc_calls + a_draw.calloc_calls + a_draw.realloc_calls;
    const uint64_t p_a =
        a_pres.malloc_calls + a_pres.calloc_calls + a_pres.realloc_calls;

    frame_allocs[f] = s_a + d_a + p_a;
    frame_reallocs[f] =
        a_step.realloc_calls + a_draw.realloc_calls + a_pres.realloc_calls;

    step_alloc_sum += s_a;
    draw_alloc_sum += d_a;
    present_alloc_sum += p_a;
    step_realloc_sum += a_step.realloc_calls;
    draw_realloc_sum += a_draw.realloc_calls;
    present_realloc_sum += a_pres.realloc_calls;

    malloc_sum +=
        a_step.malloc_calls + a_draw.malloc_calls + a_pres.malloc_calls;
    calloc_sum +=
        a_step.calloc_calls + a_draw.calloc_calls + a_pres.calloc_calls;
    realloc_sum += frame_reallocs[f];
    free_sum += a_step.free_calls + a_draw.free_calls + a_pres.free_calls;
    bytes_sum += a_step.alloc_bytes + a_draw.alloc_bytes + a_pres.alloc_bytes;
    proc_allocs_sum +=
        a_step.proc_allocs + a_draw.proc_allocs + a_pres.proc_allocs;
    proc_reallocs_sum +=
        a_step.proc_reallocs + a_draw.proc_reallocs + a_pres.proc_reallocs;
  }

  const size_t rss_after_kb = current_rss_kb();
  const uint64_t tex_destroyed_after =
      mt_renderer_stats(s->renderer).textures_destroyed;
  const uint64_t tex_destroyed_delta =
      tex_destroyed_after - tex_destroyed_before;
  const uint64_t state_hash = compute_state_hash(s, play_mode);
  const int clipped = s->ui_clipped_count;
  const bool missing_drawn = s->non_color_error_drawn;
  if (missing_drawn) {
    fprintf(stderr, "frame_perf fail: missing sprite drawn\n");
    return false;
  }

  if (shot_png && shot_png[0]) {
    if (!save_capture_png(s, draw_editor, full, clear_bg, shot_png)) {
      fprintf(stderr, "frame_perf fail: save_capture_png path=%s\n", shot_png);
      return false;
    }
  }

  qsort(step_us, MEASURED, sizeof(double), cmp_double);
  qsort(draw_us, MEASURED, sizeof(double), cmp_double);
  qsort(cpu_us, MEASURED, sizeof(double), cmp_double);
  qsort(present_us, MEASURED, sizeof(double), cmp_double);
  qsort(total_us, MEASURED, sizeof(double), cmp_double);
  qsort(draw_calls, MEASURED, sizeof(uint64_t), cmp_u64);
  qsort(frame_allocs, MEASURED, sizeof(uint64_t), cmp_u64);
  qsort(frame_reallocs, MEASURED, sizeof(uint64_t), cmp_u64);

  const int idx50 = MEASURED / 2;
  const int idx95 = (MEASURED * 95) / 100;
  const char *role = is_player   ? "player_play"
                     : play_mode ? "editor_play"
                                 : "editor_edit";
  const size_t ncount =
      play_mode ? s->app.preview.runtime.count : s->app.scene.count;

  printf("FRAME_PERF_OK role=%s size=%ux%u nodes=%zu clips=%d warmup=%d "
         "frames=%d probe=%d "
         "draw_calls_p50=%llu draw_calls_p95=%llu draw_calls_max=%llu "
         "step_p50_us=%.1f step_p95_us=%.1f "
         "draw_p50_us=%.1f draw_p95_us=%.1f "
         "cpu_p50_us=%.1f cpu_p95_us=%.1f "
         "present_p50_us=%.1f present_p95_us=%.1f "
         "total_p50_us=%.1f total_p95_us=%.1f "
         "malloc_sum=%llu calloc_sum=%llu realloc_sum=%llu free_sum=%llu "
         "alloc_bytes_sum=%llu "
         "alloc_p50=%llu alloc_p95=%llu realloc_p50=%llu realloc_p95=%llu "
         "step_alloc_sum=%llu draw_alloc_sum=%llu present_alloc_sum=%llu "
         "step_realloc_sum=%llu draw_realloc_sum=%llu present_realloc_sum=%llu "
         "proc_allocs_sum=%llu proc_reallocs_sum=%llu "
         "rss_before_mb=%.2f rss_after_mb=%.2f tex_destroyed_delta=%llu "
         "clipped=%d score=%lld state_hash=%016llx\n",
         role, s->app.width, s->app.height, ncount, s->anim_bank.count, WARMUP,
         MEASURED, alloc_probe_available() ? 1 : 0,
         (unsigned long long)draw_calls[idx50],
         (unsigned long long)draw_calls[idx95],
         (unsigned long long)draw_calls[MEASURED - 1], step_us[idx50],
         step_us[idx95], draw_us[idx50], draw_us[idx95], cpu_us[idx50],
         cpu_us[idx95], present_us[idx50], present_us[idx95], total_us[idx50],
         total_us[idx95], (unsigned long long)malloc_sum,
         (unsigned long long)calloc_sum, (unsigned long long)realloc_sum,
         (unsigned long long)free_sum, (unsigned long long)bytes_sum,
         (unsigned long long)frame_allocs[idx50],
         (unsigned long long)frame_allocs[idx95],
         (unsigned long long)frame_reallocs[idx50],
         (unsigned long long)frame_reallocs[idx95],
         (unsigned long long)step_alloc_sum, (unsigned long long)draw_alloc_sum,
         (unsigned long long)present_alloc_sum,
         (unsigned long long)step_realloc_sum,
         (unsigned long long)draw_realloc_sum,
         (unsigned long long)present_realloc_sum,
         (unsigned long long)proc_allocs_sum,
         (unsigned long long)proc_reallocs_sum, (double)rss_before_kb / 1024.0,
         (double)rss_after_kb / 1024.0, (unsigned long long)tex_destroyed_delta,
         clipped, (long long)s->app.preview_score,
         (unsigned long long)state_hash);
  fflush(stdout);
  return tex_destroyed_delta == 0;
}

uint64_t studio_count_live_textures(const Studio *s) {
  if (!s)
    return 0;
  uint64_t total = s->valley.id ? 1 : 0;
  for (int i = 0; i < ICONS; ++i)
    if (s->icons[i].id)
      ++total;
  for (int f = 0; f < 3; ++f)
    for (int i = 0; i < GLYPHS; ++i)
      if (s->glyph[f][i].id)
        ++total;
  for (int i = 0; i < s->count; ++i)
    if (s->media[i].texture.id)
      ++total;
  for (int a = 0; a < s->atlas_count; ++a) {
    if (!s->atlases[a].frames)
      continue;
    for (int k = 0; k < s->atlases[a].frame_count; ++k)
      if (s->atlases[a].frames[k].texture.id)
        ++total;
  }
  return total;
}

bool studio_log_frame_perf_lifetime(MtRenderer *r, uint64_t expected_released) {
  if (!r)
    return false;
  if (mt_renderer_wait(r) != MT_SUCCESS)
    return false;
  const uint64_t destroyed = mt_renderer_stats(r).textures_destroyed;
  const bool ok = destroyed >= expected_released;
  printf("FRAME_PERF_LIFETIME expected=%llu destroyed=%llu ok=%d\n",
         (unsigned long long)expected_released, (unsigned long long)destroyed,
         ok ? 1 : 0);
  fflush(stdout);
  return ok;
}
