#include "sky_jumper.h"
#include <stdio.h>
#include <stdlib.h>

int main(void) {
  SjGame game;
  sj_game_init(&game, 0U);

  const float dt = 1.0f / 60.0f;
  bool jumped_once = false;
  for (int frame = 0; frame < 420 && !game.won; ++frame) {
    SjInput in = {.move_x = 1.0f, .jump_held = true};
    if (game.grounded && (frame == 12 || frame == 48 || frame == 110 ||
                          frame == 175 || frame == 240 || frame == 310)) {
      in.jump_pressed = true;
      jumped_once = true;
    }
    if (frame == 70 || frame == 210)
      in.dash_pressed = true;
    sj_game_step(&game, in, dt);
  }

  if (!jumped_once || game.score < 100U) {
    fprintf(stderr, "sky_jumper: progression failed (score=%u, level=%u)\n",
            game.score, game.level_index);
    sj_game_destroy(&game);
    return 1;
  }

  MtSoft2D *fb = NULL;
  if (mt_soft2d_create(480U, 320U, &fb) != MT_SUCCESS) {
    fprintf(stderr, "sky_jumper: soft2d create failed\n");
    sj_game_destroy(&game);
    return 1;
  }
  sj_game_render(&game, fb);

  const uint8_t *pixels = mt_soft2d_pixels(fb);
  const uint32_t total = mt_soft2d_width(fb) * mt_soft2d_height(fb);
  uint32_t non_bg = 0U;
  for (uint32_t i = 0; i < total; ++i) {
    const uint8_t *px = &pixels[(size_t)i * 4U];
    if (px[0] != 24U || px[1] != 34U || px[2] != 62U)
      non_bg++;
  }
  mt_soft2d_destroy(fb);
  sj_game_destroy(&game);

  if (non_bg < 2000U) {
    fprintf(stderr, "sky_jumper: render check failed (non_bg=%u)\n", non_bg);
    return 1;
  }
  printf("SKY_JUMPER_OK score=%u level=%u won=%d pixels=%u\n", game.score,
         game.level_index + 1U, game.won ? 1 : 0, non_bg);
  return 0;
}
