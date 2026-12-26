#include "studio.h"
#include <stdio.h>

static bool rects_overlap(MtRect a, MtRect b) {
  return a.x < b.x + b.width && a.x + a.width > b.x && a.y < b.y + b.height &&
         a.y + a.height > b.y;
}

static bool hits_in_bounds(const Studio *s) {
  if (s->hit_count <= 0)
    return false;
  const float w = (float)s->app.width;
  const float h = (float)s->app.height;
  for (int i = 0; i < s->hit_count; ++i) {
    const MtRect r = s->hits[i].area;
    if (r.width <= 0.0f || r.height <= 0.0f || r.x < -1.0f || r.y < -1.0f ||
        r.x + r.width > w + 1.0f || r.y + r.height > h + 1.0f)
      return false;
  }
  return true;
}

static bool check_no_overlap_for(const Studio *s, const Action *acts,
                                 int act_count, int expected_min) {
  MtRect rects[32];
  int n = 0;
  for (int i = 0; i < s->hit_count; ++i) {
    bool match = false;
    for (int k = 0; k < act_count; ++k) {
      if (s->hits[i].action == acts[k]) {
        match = true;
        break;
      }
    }
    if (!match)
      continue;
    const MtRect r = s->hits[i].area;
    for (int j = 0; j < n; ++j)
      if (rects_overlap(r, rects[j]))
        return false;
    if (n < 32)
      rects[n++] = r;
  }
  return n >= expected_min;
}

bool studio_check_theme(Studio *s, int step, bool compact) {
  const StudioTheme *th = studio_theme_current();
  if (!studio_theme_validate(th))
    return false;
  if (!hits_in_bounds(s) || s->ui_clipped_count > 0)
    return false;

  switch (step) {
  case 0: {
    /* 5 üst menü, 7 alt sekme ve durdurulmuşken devre dışı Pause kontrolü. */
    static const Action kMenuActs[1] = {SHELL_MENU};
    static const Action kTabActs[1] = {FILTER};
    if (!check_no_overlap_for(s, kMenuActs, 1, 5) ||
        !check_no_overlap_for(s, kTabActs, 1, 7) || !s->focus_visible ||
        !studio_test_hit(s, COMMAND, MT_ECMD_TOGGLE_PLAY, NULL) ||
        studio_test_hit(s, PREVIEW_PAUSE, 0, NULL))
      return false;
    return studio_test_click(s, SHELL_MENU, 1);
  }
  case 1:
    return s->shell_menu == 1 && studio_test_click(s, SHELL_MENU, 2);
  case 2:
    return s->shell_menu == 2 && studio_test_click(s, SHELL_MENU, 3);
  case 3:
    return s->shell_menu == 3 && studio_test_click(s, SHELL_MENU, 4);
  case 4:
    return s->shell_menu == 4 && studio_test_click(s, SHELL_MENU, 5);
  case 5:
    return s->shell_menu == 5 && studio_test_click(s, SHELL_HELP, 2);
  case 6:
    if (s->shell_menu != 0 ||
        SDL_strstr(s->app.status, "Obsidian Dark") == NULL)
      return false;
    return studio_test_click(s, FILTER, 3);
  case 7:
    return s->filter == 3 && studio_test_click(s, FILTER, 4);
  case 8: {
    static const Action kAnimRow1[3] = {ANIM_ADD_PNG, ANIM_BIND_PNG,
                                        ANIM_NEXT_PNG};
    static const Action kAnimRow2[5] = {ANIM_ADD_ATLAS, ANIM_BIND_ATLAS,
                                        ANIM_NEXT_ATLAS, ANIM_NEXT_ATLAS_FRAME,
                                        ANIM_RELOAD_ATLAS};
    if (s->filter != 4 || !check_no_overlap_for(s, kAnimRow1, 3, 3) ||
        !check_no_overlap_for(s, kAnimRow2, 5, 5))
      return false;
    return studio_test_click(s, FILTER, 5);
  }
  case 9:
    return s->filter == 5 && studio_test_click(s, FILTER, 6);
  case 10: {
    static const Action kRuleBtns[7] = {RULE_ADD_MOVE,
                                        RULE_ADD_COLLIDE_AUDIO,
                                        RULE_ADD_COLLIDE_SCORE,
                                        RULE_ADD_TIMER_SCENE,
                                        RULE_CLEAR,
                                        RULE_UNDO,
                                        RULE_TRACE_TOGGLE};
    if (s->filter != 6 || !check_no_overlap_for(s, kRuleBtns, 7, 7))
      return false;
    return studio_test_click(s, SHELL_LOG, 0);
  }
  case 11:
    if (!s->show_log || s->hide_bottom)
      return false;
    return studio_test_click(s, SHELL_LOG, 0) && studio_test_key(SDLK_F2);
  case 12:
    if (s->show_log || !s->editing || s->edit_field != -1)
      return false;
    return studio_test_key(SDLK_ESCAPE) &&
           studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  case 13:
    if (!s->app.playing || !studio_test_hit(s, PREVIEW_PAUSE, 0, NULL) ||
        !studio_test_hit(s, PREVIEW_STEP, 0, NULL))
      return false;
    return studio_test_click(s, PREVIEW_PAUSE, 0);
  case 14:
    if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PAUSED)
      return false;
    return studio_test_click(s, COMMAND, MT_ECMD_TOGGLE_PLAY);
  case 15:
    if (s->app.playing)
      return false;
    printf("THEME_TEST_OK compact=%d size=%ux%u menus=5 tabs=7 clipped=%d "
           "tokens_ok=1\n",
           compact ? 1 : 0, s->app.width, s->app.height, s->ui_clipped_count);
    fflush(stdout);
    return true;
  default:
    return false;
  }
}
