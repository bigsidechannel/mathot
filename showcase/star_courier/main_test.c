#include "game.h"
#include <stdio.h>
#include <string.h>

static int check_save_roundtrip(int score) {
  MtSave *save = NULL;
  if (mt_save_create(&save) != MT_SUCCESS)
    return 1;
  if (mt_save_set(save, "best_score",
                  (MtSaveValue){.type = MT_SAVE_INT, .integer = score}) !=
      MT_SUCCESS) {
    mt_save_destroy(save);
    return 2;
  }
  const char *path = "star_courier_test.mtsave";
  if (mt_save_write_versioned(save, 2U, path) != MT_SUCCESS) {
    mt_save_destroy(save);
    return 3;
  }
  MtSave *loaded = NULL;
  uint32_t source_version = 0U;
  const MtSaveReadOptions opts = {
      .min_version = 1U,
      .target_version = 2U,
      .migrate = NULL,
      .user_data = NULL,
  };
  int64_t val = 0;
  const bool ok = mt_save_read_migrated(path, opts, &loaded, &source_version) ==
                      MT_SUCCESS &&
                  source_version == 2U &&
                  mt_save_get_int(loaded, "best_score", &val) == MT_SUCCESS &&
                  val == score && mt_save_equal((MtSavePair){save, loaded});
  (void)remove(path);
  mt_save_destroy(loaded);
  mt_save_destroy(save);
  return ok ? 0 : 4;
}

int main(void) {
  ScGame g = {0};
  if (!sc_game_init(&g))
    return 1;

  /* Verify title + bilingual EN/TR i18n */
  if (strcmp(sc_game_text(&g, "title"), "STAR COURIER") != 0)
    return 2;
  sc_game_step(&g, (ScInput){.lang_toggle = true}, 1.0f / 60.0f);
  if (strcmp(sc_game_text(&g, "title"), "YILDIZ KURYESI") != 0)
    return 3;
  sc_game_step(&g, (ScInput){0}, 1.0f / 60.0f);
  sc_game_step(&g, (ScInput){.lang_toggle = true}, 1.0f / 60.0f);

  /* Start game from title */
  sc_game_step(&g, (ScInput){.start_or_confirm = true}, 1.0f / 60.0f);
  if (g.state != SC_STATE_PLAYING || g.level != 0)
    return 4;

  /* Pause and resume */
  sc_game_step(&g, (ScInput){.pause_toggle = true}, 1.0f / 60.0f);
  if (g.state != SC_STATE_PAUSED)
    return 5;
  sc_game_step(&g, (ScInput){0}, 1.0f / 60.0f);
  sc_game_step(&g, (ScInput){.pause_toggle = true}, 1.0f / 60.0f);
  if (g.state != SC_STATE_PLAYING)
    return 6;

  /* Step gameplay with movement + jump + dash and verify core collection */
  for (int i = 0; i < 40; ++i) {
    sc_game_step(&g,
                 (ScInput){.right = true, .jump = (i == 2), .dash = (i == 10)},
                 1.0f / 60.0f);
  }
  /* Verify pure C23 Soft2D rendering of live game frame */
  MtSoft2D *fb = NULL;
  if (mt_soft2d_create(960, 540, &fb) != MT_SUCCESS)
    return 12;
  sc_game_render(&g, fb);
  if (mt_soft2d_draw_calls(fb) < 10) {
    mt_soft2d_destroy(fb);
    return 13;
  }
  mt_soft2d_destroy(fb);

  /* Clear all 3 sectors (including Mathot Script bonus) and reach Victory */
  for (int lvl = 0; lvl < SC_LEVEL_COUNT; ++lvl) {
    for (int i = 0; i < g.core_count; ++i) {
      g.player_pos = g.cores[i].pos;
      sc_game_step(&g, (ScInput){0}, 1.0f / 60.0f);
    }
    if (!g.portal_open || g.cores_collected != g.core_count)
      return 7;
    g.player_pos = g.portal_pos;
    sc_game_step(&g, (ScInput){0}, 1.0f / 60.0f);
  }
  if (g.state != SC_STATE_VICTORY || g.score < 1500)
    return 9;

  /* Verify deterministic replay hash & versioned save round-trip */
  const uint64_t rhash = mt_replay_hash(&g.replay);
  const uint64_t shash = sc_game_state_hash(&g);
  if (rhash == 0ULL || shash == 0ULL)
    return 10;
  if (check_save_roundtrip(g.score) != 0)
    return 11;

  printf("star_courier_ok score=%d levels=%d rhash=%016llx shash=%016llx\n",
         g.score, SC_LEVEL_COUNT, (unsigned long long)rhash,
         (unsigned long long)shash);
  sc_game_shutdown(&g);
  return 0;
}
