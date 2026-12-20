#include <SDL3/SDL.h>
#include <math.h>
#include <mathot/mathot.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void fmt_float1(float val, char *dst, size_t cap) {
  size_t pos = 0;
  float v = val;
  if (v < 0.0F && pos + 1U < cap) {
    dst[pos++] = '-';
    v = -v;
  }
  const int scaled = (int)lroundf(v * 10.0F);
  int whole = scaled / 10;
  const int frac = scaled % 10;
  char rev[16];
  size_t rlen = 0;
  if (whole == 0) {
    rev[rlen++] = '0';
  } else {
    while (whole > 0 && rlen < sizeof(rev)) {
      rev[rlen++] = (char)('0' + (whole % 10));
      whole /= 10;
    }
  }
  while (rlen > 0U && pos + 1U < cap) {
    dst[pos++] = rev[--rlen];
  }
  if (pos + 2U < cap) {
    dst[pos++] = '.';
    dst[pos++] = (char)('0' + frac);
  }
  dst[pos] = '\0';
}

static void append_str(char *dst, size_t cap, const char *src) {
  size_t pos = strlen(dst);
  size_t i = 0;
  while (src[i] != '\0' && pos + 1U < cap) {
    dst[pos++] = src[i++];
  }
  dst[pos] = '\0';
}

static bool draw_editor_frame(MtRenderer *r, const MtEditorApp *app) {
  MtEditorLayout lay = {0};
  if (mt_editor_app_layout(app->width, app->height, &lay) != MT_SUCCESS) {
    return false;
  }

  const MtColor c_bg = {0.06F, 0.08F, 0.12F, 1.0F};
  const MtColor c_panel = {0.10F, 0.13F, 0.19F, 1.0F};
  const MtColor c_bar = {0.08F, 0.10F, 0.15F, 1.0F};
  const MtColor c_btn = {0.16F, 0.22F, 0.32F, 1.0F};
  const MtColor c_btn_on = {0.15F, 0.56F, 0.42F, 1.0F};
  const MtColor c_sel = {0.18F, 0.34F, 0.52F, 1.0F};
  const MtColor c_text = {0.92F, 0.95F, 0.99F, 1.0F};
  const MtColor c_dim = {0.62F, 0.70F, 0.82F, 1.0F};
  const MtColor c_mint = {0.35F, 0.92F, 0.72F, 1.0F};
  const MtColor c_amber = {0.98F, 0.70F, 0.35F, 1.0F};
  const MtColor c_grid = {0.15F, 0.20F, 0.28F, 1.0F};

  /* 1. 2D Viewport izgarasi ve sahne nesneleri */
  const MtCamera2 screen_cam = {.position = {0.0F, 0.0F}, .zoom = 1.0F};
  const uint32_t vp_w = (uint32_t)lay.viewport.width;
  const uint32_t vp_h = (uint32_t)lay.viewport.height;

  MtLine2 grid_lines[64];
  size_t gcount = 0;
  for (int i = -10; i <= 10 && gcount + 2U <= 64U; ++i) {
    const float wpos = (float)i;
    MtVec2 p0 = {0};
    MtVec2 p1 = {0};
    if (mt_camera2_world_to_screen(app->camera, vp_w, vp_h,
                                   (MtVec2){wpos, -10.0F}, &p0) == MT_SUCCESS &&
        mt_camera2_world_to_screen(app->camera, vp_w, vp_h,
                                   (MtVec2){wpos, 10.0F}, &p1) == MT_SUCCESS) {
      grid_lines[gcount++] = (MtLine2){
          .start = {lay.viewport.x + p0.x, lay.viewport.y + p0.y},
          .end = {lay.viewport.x + p1.x, lay.viewport.y + p1.y},
          .color = i == 0 ? c_amber : c_grid,
          .thickness = i == 0 ? 1.5F : 1.0F,
          .screen_space = true,
      };
    }
    if (mt_camera2_world_to_screen(app->camera, vp_w, vp_h,
                                   (MtVec2){-10.0F, wpos}, &p0) == MT_SUCCESS &&
        mt_camera2_world_to_screen(app->camera, vp_w, vp_h,
                                   (MtVec2){10.0F, wpos}, &p1) == MT_SUCCESS) {
      grid_lines[gcount++] = (MtLine2){
          .start = {lay.viewport.x + p0.x, lay.viewport.y + p0.y},
          .end = {lay.viewport.x + p1.x, lay.viewport.y + p1.y},
          .color = i == 0 ? c_mint : c_grid,
          .thickness = i == 0 ? 1.5F : 1.0F,
          .screen_space = true,
      };
    }
  }
  if (gcount > 0U &&
      mt_renderer_lines(r, screen_cam, grid_lines, gcount) != MT_SUCCESS) {
    return false;
  }

  /* Boyanan karolari ve carpisma kutularini ciz */
  for (int row = 0; row < MT_EDITOR_TILE_ROWS; ++row) {
    for (int col = 0; col < MT_EDITOR_TILE_COLS; ++col) {
      const uint8_t cell =
          app->tiles[((size_t)row * (size_t)MT_EDITOR_TILE_COLS) + (size_t)col];
      if (cell == 0U) {
        continue;
      }
      const float wx =
          ((float)col - ((float)MT_EDITOR_TILE_COLS * 0.5F)) + 0.5F;
      const float wy =
          ((float)row - ((float)MT_EDITOR_TILE_ROWS * 0.5F)) + 0.5F;
      MtVec2 sp = {0};
      if (mt_camera2_world_to_screen(app->camera, vp_w, vp_h, (MtVec2){wx, wy},
                                     &sp) == MT_SUCCESS) {
        const float sz = app->camera.zoom;
        const MtRect tr = {lay.viewport.x + sp.x - (sz * 0.5F),
                           lay.viewport.y + sp.y - (sz * 0.5F), sz, sz};
        const MtColor tc = cell == 2U ? (MtColor){0.92F, 0.35F, 0.25F, 0.55F}
                                      : (MtColor){0.25F, 0.65F, 0.55F, 0.45F};
        (void)mt_ui_rect(r, tr, tc);
      }
    }
  }

  /* Sahne dugumlerini ciz (oynatma kipinde onizleme kopyasini goster) */
  const MtEditorScene *active_scene =
      app->playing ? &app->preview.runtime : &app->scene;
  for (size_t i = 0; i < active_scene->count; ++i) {
    const MtEditorNode *n = &active_scene->nodes[i];
    MtVec2 sp = {0};
    if (mt_camera2_world_to_screen(app->camera, vp_w, vp_h,
                                   n->transform.translation,
                                   &sp) != MT_SUCCESS) {
      continue;
    }
    const float rw =
        fmaxf(14.0F, fabsf(n->transform.scale.x) * app->camera.zoom);
    const float rh =
        fmaxf(14.0F, fabsf(n->transform.scale.y) * app->camera.zoom);
    const MtRect nr = {
        lay.viewport.x + sp.x - (rw * 0.5F),
        lay.viewport.y + sp.y - (rh * 0.5F),
        rw,
        rh,
    };
    const bool is_sel = (!app->playing && i == app->selected);
    const MtColor fill = is_sel
                             ? c_mint
                             : (i == 0U ? (MtColor){0.28F, 0.36F, 0.48F, 0.9F}
                                        : (MtColor){0.32F, 0.55F, 0.92F, 0.9F});
    if (mt_ui_rect(r, nr, fill) != MT_SUCCESS) {
      return false;
    }
    (void)mt_ui_text(r, (MtVec2){nr.x + 4.0F, nr.y - 14.0F}, 1.5F, n->name,
                     is_sel ? c_amber : c_text);
  }

  /* 2. Paneller (ust, sol, sag, alt) */
  if (mt_ui_rect(r, lay.toolbar, c_bar) != MT_SUCCESS ||
      mt_ui_rect(r, lay.hierarchy, c_panel) != MT_SUCCESS ||
      mt_ui_rect(r, lay.inspector, c_panel) != MT_SUCCESS ||
      mt_ui_rect(r, lay.statusbar, c_bar) != MT_SUCCESS) {
    return false;
  }

  /* 3. Ust arac cubugu dugmeleri */
  const char *labels[MT_EDITOR_TOOLBAR_BTNS] = {
      "+ Nesne",
      "Geri Al",
      "Yinele",
      app->grid_snap ? "Izgara:Ac" : "Izgara:Kp",
      app->playing ? "Durdur" : "Oynat",
      "Kaydet",
  };
  for (size_t i = 0; i < MT_EDITOR_TOOLBAR_BTNS; ++i) {
    const bool active =
        (i == 3U && app->grid_snap) || (i == 4U && app->playing);
    if (mt_ui_rect(r, lay.buttons[i], active ? c_btn_on : c_btn) !=
        MT_SUCCESS) {
      return false;
    }
    (void)mt_ui_text(
        r, (MtVec2){lay.buttons[i].x + 10.0F, lay.buttons[i].y + 8.0F}, 1.5F,
        labels[i], c_text);
  }
  (void)mt_ui_text(r, (MtVec2){lay.toolbar.width - 210.0F, 14.0F}, 1.8F,
                   "mathot 2D Editor", c_mint);

  /* 4. Sol Sahne Hiyerarsisi */
  (void)mt_ui_text(r,
                   (MtVec2){lay.hierarchy.x + 12.0F, lay.hierarchy.y + 10.0F},
                   1.6F, "SAHNE AGACI", c_dim);
  for (size_t i = 0; i < active_scene->count; ++i) {
    const MtRect row = {
        lay.hierarchy.x + 8.0F,
        lay.hierarchy.y + 34.0F + ((float)i * 26.0F),
        lay.hierarchy.width - 16.0F,
        22.0F,
    };
    if (i == app->selected) {
      (void)mt_ui_rect(r, row, c_sel);
    }
    (void)mt_ui_text(r, (MtVec2){row.x + 8.0F, row.y + 5.0F}, 1.5F,
                     active_scene->nodes[i].name,
                     i == app->selected ? c_mint : c_text);
  }

  /* 5. Sag Ozellikler (Inspector) */
  const float ix = lay.inspector.x + 12.0F;
  const float iy = lay.inspector.y + 10.0F;
  (void)mt_ui_text(r, (MtVec2){ix, iy}, 1.6F, "OZELLIKLER", c_dim);
  if (app->selected < active_scene->count) {
    const MtEditorNode *n = &active_scene->nodes[app->selected];
    char line[96];
    char num[24];
    (void)mt_ui_text(r, (MtVec2){ix, iy + 28.0F}, 1.8F, n->name, c_mint);

    line[0] = '\0';
    append_str(line, sizeof(line), "X: ");
    fmt_float1(n->transform.translation.x, num, sizeof(num));
    append_str(line, sizeof(line), num);
    append_str(line, sizeof(line), "  Y: ");
    fmt_float1(n->transform.translation.y, num, sizeof(num));
    append_str(line, sizeof(line), num);
    (void)mt_ui_text(r, (MtVec2){ix, iy + 58.0F}, 1.5F, line, c_text);

    line[0] = '\0';
    append_str(line, sizeof(line), "Olcek: ");
    fmt_float1(n->transform.scale.x, num, sizeof(num));
    append_str(line, sizeof(line), num);
    append_str(line, sizeof(line), " x ");
    fmt_float1(n->transform.scale.y, num, sizeof(num));
    append_str(line, sizeof(line), num);
    (void)mt_ui_text(r, (MtVec2){ix, iy + 84.0F}, 1.5F, line, c_text);

    (void)mt_ui_text(r, (MtVec2){ix, iy + 116.0F}, 1.4F, "Varlik:", c_dim);
    (void)mt_ui_text(r, (MtVec2){ix, iy + 136.0F}, 1.3F, n->asset, c_text);
  } else {
    (void)mt_ui_text(r, (MtVec2){ix, iy + 32.0F}, 1.5F, "Secili dugum yok",
                     c_dim);
  }
  (void)mt_ui_text(r, (MtVec2){ix, iy + 190.0F}, 1.4F, "KISAYOLLAR:", c_dim);
  (void)mt_ui_text(r, (MtVec2){ix, iy + 212.0F}, 1.3F, "N: Yeni  Del: Sil",
                   c_text);
  (void)mt_ui_text(r, (MtVec2){ix, iy + 232.0F}, 1.3F, "Z/Y: Geri/Ileri",
                   c_text);
  (void)mt_ui_text(r, (MtVec2){ix, iy + 252.0F}, 1.3F, "Bosluk: Oynat", c_text);
  (void)mt_ui_text(r, (MtVec2){ix, iy + 272.0F}, 1.3F, "G: Izgara  S: Kaydet",
                   c_text);
  (void)mt_ui_text(r, (MtVec2){ix, iy + 292.0F}, 1.3F, "1/2/3: Sec/Karo/Carps",
                   c_text);
  (void)mt_ui_text(r, (MtVec2){ix, iy + 312.0F}, 1.3F, "B: +Kural  E: DisaAkt",
                   c_text);
  (void)mt_ui_text(r, (MtVec2){ix, iy + 332.0F}, 1.3F, "L: Yukle  SagTik: Pan",
                   c_text);
  {
    char info[64];
    char num[24];
    info[0] = '\0';
    append_str(info, sizeof(info), "Kurallar: ");
    fmt_float1((float)app->rule_count, num, sizeof(num));
    append_str(info, sizeof(info), num);
    (void)mt_ui_text(r, (MtVec2){ix, iy + 364.0F}, 1.4F, info, c_mint);

    info[0] = '\0';
    append_str(info, sizeof(info), "Puan: ");
    fmt_float1((float)app->preview_score, num, sizeof(num));
    append_str(info, sizeof(info), num);
    (void)mt_ui_text(r, (MtVec2){ix, iy + 388.0F}, 1.4F, info, c_amber);
  }

  /* 6. Alt durum cubugu */
  (void)mt_ui_text(r, (MtVec2){12.0F, lay.statusbar.y + 9.0F}, 1.4F,
                   app->status, app->playing ? c_amber : c_text);

  return mt_renderer_present(r, c_bg) == MT_SUCCESS;
}

int main(int argc, char **argv) {
  const bool test_mode = (argc == 2 && strcmp(argv[1], "--test") == 0);
  MtWindow *win = NULL;
  MtRenderer *ren = NULL;
  MtEditorApp app = {0};

  bool ok = mt_editor_app_init(&app, 1280U, 760U) == MT_SUCCESS &&
            mt_window_create((MtWindowConfig){"mathot 2D Editor", 1280, 760},
                             &win) == MT_SUCCESS &&
            mt_renderer_create(win, &ren) == MT_SUCCESS;

  bool closed = false;
  bool panning = false;
  uint64_t last_ns = mt_time_ns();
  uint32_t test_frames = 0;

  while (ok && !closed) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
      if (ev.type == SDL_EVENT_QUIT ||
          ev.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
        closed = true;
      } else if (ev.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
        if (ev.window.data1 >= 320 && ev.window.data2 >= 240) {
          app.width = (uint32_t)ev.window.data1;
          app.height = (uint32_t)ev.window.data2;
        }
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                 ev.button.button == SDL_BUTTON_LEFT) {
        (void)mt_editor_app_click(&app, (MtVec2){ev.button.x, ev.button.y});
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
                 ev.button.button == SDL_BUTTON_RIGHT) {
        panning = true;
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                 ev.button.button == SDL_BUTTON_LEFT) {
        app.dragging = false;
      } else if (ev.type == SDL_EVENT_MOUSE_BUTTON_UP &&
                 ev.button.button == SDL_BUTTON_RIGHT) {
        panning = false;
      } else if (ev.type == SDL_EVENT_MOUSE_MOTION && panning) {
        (void)mt_editor_app_pan(&app, (MtVec2){ev.motion.xrel, ev.motion.yrel});
      } else if (ev.type == SDL_EVENT_MOUSE_MOTION && app.dragging) {
        (void)mt_editor_app_drag(&app, (MtVec2){ev.motion.x, ev.motion.y});
      } else if (ev.type == SDL_EVENT_MOUSE_WHEEL) {
        (void)mt_editor_app_command(&app, ev.wheel.y > 0.0F ? MT_ECMD_ZOOM_IN
                                                            : MT_ECMD_ZOOM_OUT);
      } else if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
        switch (ev.key.key) {
        case SDLK_ESCAPE:
          closed = true;
          break;
        case SDLK_N:
          (void)mt_editor_app_command(&app, MT_ECMD_ADD_NODE);
          break;
        case SDLK_DELETE:
          (void)mt_editor_app_command(&app, MT_ECMD_DELETE_NODE);
          break;
        case SDLK_Z:
          (void)mt_editor_app_command(&app, MT_ECMD_UNDO);
          break;
        case SDLK_Y:
          (void)mt_editor_app_command(&app, MT_ECMD_REDO);
          break;
        case SDLK_SPACE:
          (void)mt_editor_app_command(&app, MT_ECMD_TOGGLE_PLAY);
          break;
        case SDLK_G:
          (void)mt_editor_app_command(&app, MT_ECMD_TOGGLE_SNAP);
          break;
        case SDLK_S:
          (void)mt_editor_app_command(&app, MT_ECMD_SAVE_SCENE);
          break;
        case SDLK_L:
          (void)mt_editor_app_command(&app, MT_ECMD_LOAD_SCENE);
          break;
        case SDLK_E:
          (void)mt_editor_app_command(&app, MT_ECMD_EXPORT_MANIFEST);
          break;
        case SDLK_B:
          (void)mt_editor_app_command(&app, MT_ECMD_ADD_RULE);
          break;
        case SDLK_1:
          (void)mt_editor_app_set_tool(&app, MT_ETOOL_SELECT);
          break;
        case SDLK_2:
          (void)mt_editor_app_set_tool(&app, MT_ETOOL_TILE_PAINT);
          break;
        case SDLK_3:
          (void)mt_editor_app_set_tool(&app, MT_ETOOL_COLLIDER_PAINT);
          break;
        default:
          break;
        }
      }
    }
    if (closed) {
      break;
    }

    const uint64_t now_ns = mt_time_ns();
    const float dt =
        fminf(0.05F, fmaxf(0.001F, (float)(now_ns - last_ns) * 1e-9F));
    last_ns = now_ns;

    if (test_mode) {
      if (test_frames == 1U) {
        (void)mt_editor_app_command(&app, MT_ECMD_ADD_NODE);
      } else if (test_frames == 2U) {
        (void)mt_editor_app_command(&app, MT_ECMD_TOGGLE_PLAY);
      } else if (test_frames == 4U) {
        (void)mt_editor_app_command(&app, MT_ECMD_TOGGLE_PLAY);
      }
    }

    (void)mt_editor_app_tick(&app, dt);
    if (!mt_window_minimized(win)) {
      ok = draw_editor_frame(ren, &app);
    } else {
      mt_delay_ms(20);
    }

    if (test_mode && ++test_frames >= 5U) {
      break;
    }
    mt_delay_ms(16);
  }

  mt_editor_app_shutdown(&app);
  mt_renderer_destroy(ren);
  mt_window_destroy(win);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
