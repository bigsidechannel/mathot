#include "nova_swarm.h"
#include <math.h>
#include <stdio.h>

int main(void) {
  NsGame game;
  ns_game_init(&game, 0xC0FFEE42ULL);

  const float dt = 1.0f / 60.0f;
  for (int frame = 0; frame < 360 && game.player_hp > 0; ++frame) {
    const float t = (float)frame * dt;
    MtVec2 nearest_aim = {cosf(t * 2.5f), sinf(t * 2.5f)};
    float best_d2 = 1e12f;
    for (uint32_t i = 0; i < NS_MAX_ENEMIES; ++i) {
      if (!game.enemies[i].active)
        continue;
      const float dx = game.enemies[i].agent.position.x - game.player_pos.x;
      const float dy = game.enemies[i].agent.position.y - game.player_pos.y;
      const float d2 = dx * dx + dy * dy;
      if (d2 < best_d2) {
        best_d2 = d2;
        nearest_aim = (MtVec2){dx, dy};
      }
    }
    NsInput in = {
        .move = {cosf(t * 1.4f), sinf(t * 1.4f)},
        .aim = nearest_aim,
        .fire = true,
        .nova_pulse = (frame % 140) == 20,
    };
    ns_game_step(&game, in, dt);
  }

  if (game.kills < 4U || game.score < 200U) {
    fprintf(stderr,
            "nova_swarm: combat progression failed (kills=%u, score=%u)\n",
            game.kills, game.score);
    ns_game_destroy(&game);
    return 1;
  }

  MtSoft2D *fb = NULL;
  if (mt_soft2d_create(480U, 320U, &fb) != MT_SUCCESS) {
    fprintf(stderr, "nova_swarm: soft2d create failed\n");
    ns_game_destroy(&game);
    return 1;
  }
  ns_game_render(&game, fb);

  const uint8_t *pixels = mt_soft2d_pixels(fb);
  const uint32_t total = mt_soft2d_width(fb) * mt_soft2d_height(fb);
  uint32_t non_bg = 0U;
  for (uint32_t i = 0; i < total; ++i) {
    const uint8_t *px = &pixels[(size_t)i * 4U];
    if (px[0] != 14U || px[1] != 16U || px[2] != 28U)
      non_bg++;
  }
  mt_soft2d_destroy(fb);
  ns_game_destroy(&game);

  if (non_bg < 1000U) {
    fprintf(stderr, "nova_swarm: render check failed (non_bg=%u)\n", non_bg);
    return 1;
  }
  printf("NOVA_SWARM_OK wave=%u kills=%u score=%u hp=%d pixels=%u\n", game.wave,
         game.kills, game.score, game.player_hp, non_bg);
  return 0;
}
