#include <mathot/mathot.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool run(MtWindow *window, MtRenderer *renderer, bool test,
                bool resize_only) {
  const uint64_t start = mt_time_ns();
  unsigned stage = 0;
  uint64_t before = 0;
  for (;;) {
    MtEvent event;
    while (mt_window_poll(window, &event)) {
      if (event.type == MT_EVENT_CLOSE)
        return !test;
    }
    const bool minimized = mt_window_minimized(window);
    if (mt_renderer_present(renderer, (MtColor){0.03f, 0.16f, 0.32f, 1.0f}) !=
        MT_SUCCESS)
      return false;
    if (minimized)
      mt_delay_ms(10);
    if (!test)
      continue;
    const MtFrameStats stats = mt_renderer_stats(renderer);
    if (mt_time_ns() - start > UINT64_C(15000000000)) {
      printf("Timed out at stage %u\n", stage);
      return false;
    }
    if (stage == 0 && stats.frames >= 3) {
      printf("Initial %u x %u\n", stats.width, stats.height);
      if (mt_window_resize(window, 800, 600) != MT_SUCCESS)
        return false;
      ++stage;
    } else if (stage == 1 && stats.width == 800 && stats.height == 600) {
      puts("Resized 800 x 600");
      if (resize_only)
        return true;
      if (mt_window_minimize(window, true) != MT_SUCCESS)
        return false;
      ++stage;
    } else if (stage == 2 && minimized) {
      before = stats.frames;
      ++stage;
    } else if (stage == 3 && minimized) {
      if (stats.frames != before)
        return false;
      const MtResult restore = mt_window_minimize(window, false);
      if (restore == MT_ERROR_UNSUPPORTED) {
        puts("Suspended while minimized");
        return true;
      }
      if (restore != MT_SUCCESS)
        return false;
      puts("Suspended while minimized");
      ++stage;
    } else if (stage == 4 && !minimized && stats.frames >= before + 3) {
      puts("Restored and presented");
      return true;
    }
  }
}

int main(int argc, char **argv) {
  MtWindow *window = NULL;
  MtRenderer *renderer = NULL;
  const bool resize_only = argc == 2 && strcmp(argv[1], "--resize") == 0;
  bool ok = mt_window_create((MtWindowConfig){.title = "mathot | Vulkan",
                                              .width = 640,
                                              .height = 480},
                             &window) == MT_SUCCESS &&
            mt_renderer_create(window, &renderer) == MT_SUCCESS &&
            run(window, renderer,
                resize_only || (argc == 2 && strcmp(argv[1], "--test") == 0),
                resize_only);
  mt_renderer_destroy(renderer);
  mt_window_destroy(window);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
