#include <SDL3/SDL.h>
#include <math.h>
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void append_u32_str(uint32_t v, char *dst, size_t cap) {
  char rev[16];
  size_t rlen = 0;
  if (v == 0U) {
    rev[rlen++] = '0';
  } else {
    while (v > 0U && rlen < sizeof(rev)) {
      rev[rlen++] = (char)('0' + (v % 10U));
      v /= 10U;
    }
  }
  size_t pos = strlen(dst);
  while (rlen > 0U && pos + 1U < cap) {
    dst[pos++] = rev[--rlen];
  }
  dst[pos] = '\0';
}

int main(int argc, char **argv) {
  const bool test_mode = (argc == 2 && strcmp(argv[1], "--test") == 0);
  MtWindow *win = NULL;
  MtRenderer *ren = NULL;
  MtParticlePool2 *particles = NULL;

  bool ok =
      mt_window_create((MtWindowConfig){.title = "mathot | Star Hopper 2D",
                                        .width = 960,
                                        .height = 540},
                       &win) == MT_SUCCESS &&
      mt_renderer_create(win, &ren) == MT_SUCCESS &&
      mt_particles2_create((MtParticleConfig){128U, 42U}, &particles) ==
          MT_SUCCESS;

  MtBody2 player = {
      .position = {-4.0F, 0.5F},
      .velocity = {0.0F, 0.0F},
      .acceleration = {0.0F, -14.0F},
      .half_extents = {0.35F, 0.45F},
  };
  const MtAabb2 platforms[4] = {
      {{-8.0F, -3.5F}, {8.0F, -2.5F}},
      {{-5.5F, -1.2F}, {-2.0F, -0.7F}},
      {{-0.5F, 0.2F}, {3.0F, 0.7F}},
      {{3.8F, 1.5F}, {6.8F, 2.0F}},
  };
  const MtVec2 stars[4] = {
      {-3.8F, -0.1F},
      {1.2F, 1.3F},
      {5.2F, 2.6F},
      {0.0F, -1.9F},
  };
  bool star_taken[4] = {false, false, false, false};
  uint32_t score = 0U;

  MtStepper2 stepper = {0};
  (void)mt_stepper2_init(UINT64_C(10000000), &stepper);

  bool left_down = false;
  bool right_down = false;
  bool jump_req = false;
  bool closed = false;
  uint64_t last_ns = mt_time_ns();
  uint32_t frames = 0U;

  while (ok && !closed) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT ||
          ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        closed = true;
      } else if (ev.type == SDL_EVENT_KEY_DOWN) {
        if (ev.key.key == SDLK_ESCAPE) {
          closed = true;
        } else if (ev.key.key == SDLK_LEFT || ev.key.key == SDLK_A) {
          left_down = true;
        } else if (ev.key.key == SDLK_RIGHT || ev.key.key == SDLK_D) {
          right_down = true;
        } else if ((ev.key.key == SDLK_SPACE || ev.key.key == SDLK_UP ||
                    ev.key.key == SDLK_W) &&
                   !ev.key.repeat) {
          jump_req = true;
        }
      } else if (ev.type == SDL_EVENT_KEY_UP) {
        if (ev.key.key == SDLK_LEFT || ev.key.key == SDLK_A) {
          left_down = false;
        } else if (ev.key.key == SDLK_RIGHT || ev.key.key == SDLK_D) {
          right_down = false;
        }
      }
    }
    if (closed) {
      break;
    }

    if (test_mode) {
      right_down = true;
      if (frames == 1U) {
        jump_req = true;
      }
    }

    const uint64_t now_ns = mt_time_ns();
    uint64_t dt_ns = now_ns > last_ns ? (now_ns - last_ns) : UINT64_C(16000000);
    if (dt_ns > UINT64_C(50000000)) {
      dt_ns = UINT64_C(50000000);
    }
    last_ns = now_ns;

    player.velocity.x =
        ((right_down ? 1.0F : 0.0F) - (left_down ? 1.0F : 0.0F)) * 4.5F;
    if (jump_req && fabsf(player.velocity.y) < 0.05F) {
      player.velocity.y = 7.6F;
    }
    jump_req = false;

    size_t steps = 0U;
    bool collided = false;
    (void)mt_body2_advance(&stepper, dt_ns, &player, platforms, 4U, &steps,
                           &collided);
    (void)mt_particles2_step(particles, NULL, dt_ns);

    /* Yildiz toplama denetimi */
    for (size_t i = 0; i < 4U; ++i) {
      if (star_taken[i]) {
        continue;
      }
      const float dx = player.position.x - stars[i].x;
      const float dy = player.position.y - stars[i].y;
      if ((dx * dx) + (dy * dy) < 0.65F) {
        star_taken[i] = true;
        score += 100U;
        const MtEmitter2 em = {
            .origin = stars[i],
            .velocity_min = {-2.5F, 0.5F},
            .velocity_max = {2.5F, 3.5F},
            .acceleration = {0.0F, -4.0F},
            .lifetime_min_ns = UINT64_C(250000000),
            .lifetime_max_ns = UINT64_C(550000000),
            .size = 0.16F,
            .emit_interval_ns = 0U,
        };
        (void)mt_particles2_burst(particles, em, 18U, NULL);
      }
    }

    const MtCamera2 cam = {.position = {player.position.x * 0.35F, 0.0F},
                           .radians = 0.0F,
                           .zoom = 56.0F};
    const MtColor bg = {0.04F, 0.07F, 0.14F, 1.0F};

    /* Platformlar */
    for (size_t i = 0; i < 4U && ok; ++i) {
      MtVec2 p0 = {0};
      MtVec2 p1 = {0};
      if (mt_camera2_world_to_screen(cam, 960U, 540U, platforms[i].min, &p0) ==
              MT_SUCCESS &&
          mt_camera2_world_to_screen(cam, 960U, 540U, platforms[i].max, &p1) ==
              MT_SUCCESS) {
        const MtRect pr = {p0.x, p1.y, p1.x - p0.x, p0.y - p1.y};
        ok = mt_ui_rect(ren, pr, (MtColor){0.20F, 0.30F, 0.44F, 1.0F}) ==
             MT_SUCCESS;
      }
    }

    /* Yildizlar */
    for (size_t i = 0; i < 4U && ok; ++i) {
      if (star_taken[i]) {
        continue;
      }
      MtVec2 sp = {0};
      if (mt_camera2_world_to_screen(cam, 960U, 540U, stars[i], &sp) ==
          MT_SUCCESS) {
        ok = mt_ui_rect(ren, (MtRect){sp.x - 10.0F, sp.y - 10.0F, 20.0F, 20.0F},
                        (MtColor){1.0F, 0.85F, 0.25F, 1.0F}) == MT_SUCCESS;
      }
    }

    /* Oyuncu */
    if (ok) {
      MtVec2 pp = {0};
      if (mt_camera2_world_to_screen(cam, 960U, 540U, player.position, &pp) ==
          MT_SUCCESS) {
        const float pw = player.half_extents.x * 2.0F * cam.zoom;
        const float ph = player.half_extents.y * 2.0F * cam.zoom;
        ok = mt_ui_rect(
                 ren, (MtRect){pp.x - (pw * 0.5F), pp.y - (ph * 0.5F), pw, ph},
                 (MtColor){0.35F, 0.94F, 0.72F, 1.0F}) == MT_SUCCESS;
      }
    }

    /* Parcaciklar */
    size_t pcount = 0U;
    const MtParticle2 *plist = mt_particles2_items(particles, &pcount);
    for (size_t i = 0; i < pcount && ok; ++i) {
      MtVec2 pp = {0};
      if (mt_camera2_world_to_screen(cam, 960U, 540U, plist[i].position, &pp) ==
          MT_SUCCESS) {
        const float sz = fmaxf(3.0F, plist[i].size * cam.zoom);
        const float alpha =
            1.0F - ((float)plist[i].age_ns / (float)plist[i].lifetime_ns);
        ok = mt_ui_rect(
                 ren, (MtRect){pp.x - (sz * 0.5F), pp.y - (sz * 0.5F), sz, sz},
                 (MtColor){1.0F, 0.88F, 0.30F, fmaxf(0.1F, alpha)}) ==
             MT_SUCCESS;
      }
    }

    /* HUD */
    if (ok) {
      char hud[64] = "Star Hopper 2D  |  Puan: ";
      append_u32_str(score, hud, sizeof(hud));
      (void)mt_ui_text(ren, (MtVec2){16.0F, 14.0F}, 1.8F, hud,
                       (MtColor){0.94F, 0.97F, 1.0F, 1.0F});
      (void)mt_ui_text(ren, (MtVec2){16.0F, 40.0F}, 1.3F,
                       "A/D veya Oklar: Hareket  |  Bosluk: Zipla  |  Esc: Cik",
                       (MtColor){0.64F, 0.74F, 0.86F, 1.0F});
      ok = mt_renderer_present(ren, bg) == MT_SUCCESS;
    }

    if (test_mode && ++frames >= 6U) {
      break;
    }
    mt_delay_ms(16);
  }

  mt_particles2_destroy(particles);
  mt_renderer_destroy(ren);
  mt_window_destroy(win);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
