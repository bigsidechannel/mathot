#include <math.h>
#include <mathot/editor_app.h>
#include <string.h>

static void set_msg(char *dst, size_t cap, const char *src) {
  size_t i = 0;
  while (i + 1U < cap && src[i] != '\0') {
    dst[i] = src[i];
    ++i;
  }
  dst[i] = '\0';
}

static bool rect_contains(MtRect r, MtVec2 p) {
  return p.x >= r.x && p.x <= (r.x + r.width) && p.y >= r.y &&
         p.y <= (r.y + r.height);
}

static void format_node_name(MtEditorNode *node, uint64_t id) {
  char *dst = node->name;
  const size_t cap = sizeof(node->name);
  const char *prefix = "Nesne_";
  size_t pos = 0;
  while (prefix[pos] != '\0' && pos + 1U < cap) {
    dst[pos] = prefix[pos];
    ++pos;
  }
  char digits[24];
  size_t dcount = 0;
  uint64_t v = id;
  if (v == 0U) {
    digits[dcount++] = '0';
  } else {
    while (v > 0U && dcount < sizeof(digits)) {
      digits[dcount++] = (char)('0' + (v % 10U));
      v /= 10U;
    }
  }
  while (dcount > 0U && pos + 1U < cap) {
    dst[pos++] = digits[--dcount];
  }
  dst[pos] = '\0';
}

MtResult mt_editor_app_layout(uint32_t width, uint32_t height,
                              MtEditorLayout *out) {
  if (!out || width < 320U || height < 240U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float w = (float)width;
  const float h = (float)height;
  const float tb_h = 44.0F;
  const float sb_h = 30.0F;
  const float side_w = w >= 960.0F ? 220.0F : 160.0F;
  const float insp_w = w >= 960.0F ? 260.0F : 180.0F;
  const float mid_h = h - tb_h - sb_h;

  out->toolbar = (MtRect){0.0F, 0.0F, w, tb_h};
  out->hierarchy = (MtRect){0.0F, tb_h, side_w, mid_h};
  out->inspector = (MtRect){w - insp_w, tb_h, insp_w, mid_h};
  out->viewport = (MtRect){side_w, tb_h, w - side_w - insp_w, mid_h};
  out->statusbar = (MtRect){0.0F, h - sb_h, w, sb_h};

  const float btn_w = 104.0F;
  const float btn_h = 28.0F;
  for (size_t i = 0; i < MT_EDITOR_TOOLBAR_BTNS; ++i) {
    out->buttons[i] =
        (MtRect){12.0F + ((float)i * (btn_w + 8.0F)), 8.0F, btn_w, btn_h};
  }
  return MT_SUCCESS;
}

MtResult mt_editor_app_init(MtEditorApp *app, uint32_t width, uint32_t height) {
  if (!app || width < 320U || height < 240U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *app = (MtEditorApp){
      .camera = {.position = {0.0F, 0.0F}, .radians = 0.0F, .zoom = 40.0F},
      .width = width,
      .height = height,
      .selected = SIZE_MAX,
      .playing = false,
      .grid_snap = true,
      .dragging = false,
      .grid_size = 0.5F,
      .next_id = 4U,
  };
  set_msg(app->save_path, sizeof(app->save_path), "editor_scene.mtscene");
  mt_editor_scene_init(&app->scene);
  const MtResult hr = mt_editor_history_create(32U, &app->history);
  if (hr != MT_SUCCESS) {
    return hr;
  }

  const MtEditorNode ground = {
      .id = 1U,
      .parent_id = 0U,
      .name = "Zemin",
      .asset = "sprites/ground.png",
      .transform = {.scale = {10.0F, 1.0F},
                    .radians = 0.0F,
                    .translation = {0.0F, -3.0F}},
      .visible = true,
  };
  const MtEditorNode player = {
      .id = 2U,
      .parent_id = 0U,
      .name = "Oyuncu",
      .asset = "sprites/player.png",
      .transform = {.scale = {1.2F, 1.2F},
                    .radians = 0.0F,
                    .translation = {-2.5F, 0.0F}},
      .visible = true,
  };
  const MtEditorNode goal = {
      .id = 3U,
      .parent_id = 0U,
      .name = "Hedef",
      .asset = "sprites/goal.png",
      .transform = {.scale = {1.0F, 1.4F},
                    .radians = 0.0F,
                    .translation = {3.5F, -1.5F}},
      .visible = true,
  };
  if (mt_editor_scene_add(&app->scene, ground) != MT_SUCCESS ||
      mt_editor_scene_add(&app->scene, player) != MT_SUCCESS ||
      mt_editor_scene_add(&app->scene, goal) != MT_SUCCESS) {
    mt_editor_app_shutdown(app);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  (void)mt_editor_history_push(app->history, &app->scene, 0U);
  app->selected = 1U;
  set_msg(app->status, sizeof(app->status),
          "Editör hazır: Sol tık seç, sürükle taşı, Boşluk oynat.");
  return MT_SUCCESS;
}

void mt_editor_app_shutdown(MtEditorApp *app) {
  if (!app) {
    return;
  }
  if (app->playing) {
    mt_editor_preview_stop(&app->preview);
    app->playing = false;
  }
  mt_editor_history_destroy(app->history);
  app->history = NULL;
  mt_editor_scene_free(&app->scene);
}

MtResult mt_editor_app_command(MtEditorApp *app, MtEditorCmd cmd) {
  if (!app) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (cmd == MT_ECMD_TOGGLE_PLAY) {
    if (!app->playing) {
      const MtResult r = mt_editor_preview_start(&app->scene, &app->preview);
      if (r != MT_SUCCESS) {
        return r;
      }
      app->playing = true;
      app->dragging = false;
      set_msg(app->status, sizeof(app->status),
              "Canlı önizleme çalışıyor (düzenleme kilitli).");
    } else {
      mt_editor_preview_stop(&app->preview);
      app->playing = false;
      set_msg(app->status, sizeof(app->status),
              "Önizleme durduruldu, düzenleme sahnesi korundu.");
    }
    return MT_SUCCESS;
  }

  if (cmd == MT_ECMD_TOGGLE_SNAP) {
    app->grid_snap = !app->grid_snap;
    set_msg(app->status, sizeof(app->status),
            app->grid_snap ? "Izgara hizalama açıldı."
                           : "Izgara hizalama kapatıldı.");
    return MT_SUCCESS;
  }

  if (cmd == MT_ECMD_ZOOM_IN) {
    app->camera.zoom = fminf(160.0F, app->camera.zoom * 1.2F);
    set_msg(app->status, sizeof(app->status), "Kamera yakınlaştırıldı.");
    return MT_SUCCESS;
  }

  if (cmd == MT_ECMD_ZOOM_OUT) {
    app->camera.zoom = fmaxf(10.0F, app->camera.zoom / 1.2F);
    set_msg(app->status, sizeof(app->status), "Kamera uzaklaştırıldı.");
    return MT_SUCCESS;
  }

  if (cmd == MT_ECMD_SAVE_SCENE) {
    const MtResult r = mt_editor_scene_save(&app->scene, app->save_path);
    if (r == MT_SUCCESS) {
      set_msg(app->status, sizeof(app->status),
              "Sahne atomik olarak kaydedildi.");
    }
    return r;
  }

  if (app->playing) {
    set_msg(app->status, sizeof(app->status),
            "Önizleme açıkken sahne değiştirilemez.");
    return MT_SUCCESS;
  }

  if (cmd == MT_ECMD_ADD_NODE) {
    const uint64_t new_id = app->next_id++;
    MtEditorNode node = {
        .id = new_id,
        .parent_id = 0U,
        .asset = "sprites/box.png",
        .transform = {.scale = {1.0F, 1.0F},
                      .radians = 0.0F,
                      .translation = {0.0F, 1.0F}},
        .visible = true,
    };
    format_node_name(&node, new_id);
    const MtResult r = mt_editor_scene_add(&app->scene, node);
    if (r == MT_SUCCESS) {
      app->selected = app->scene.count - 1U;
      (void)mt_editor_history_push(app->history, &app->scene, 0U);
      set_msg(app->status, sizeof(app->status), "Yeni düğüm eklendi.");
    }
    return r;
  }

  if (cmd == MT_ECMD_DELETE_NODE) {
    if (app->selected >= app->scene.count) {
      return MT_SUCCESS;
    }
    const size_t del = app->selected;
    const uint64_t del_id = app->scene.nodes[del].id;
    for (size_t i = del + 1U; i < app->scene.count; ++i) {
      app->scene.nodes[i - 1U] = app->scene.nodes[i];
    }
    app->scene.count--;
    for (size_t i = 0; i < app->scene.count; ++i) {
      if (app->scene.nodes[i].parent_id == del_id) {
        app->scene.nodes[i].parent_id = 0U;
      }
    }
    app->selected = app->scene.count > 0U ? (app->scene.count - 1U) : SIZE_MAX;
    (void)mt_editor_history_push(app->history, &app->scene, 0U);
    set_msg(app->status, sizeof(app->status), "Seçili düğüm silindi.");
    return MT_SUCCESS;
  }

  if (cmd == MT_ECMD_UNDO) {
    bool applied = false;
    if (mt_editor_history_undo(app->history, &app->scene, &applied) ==
            MT_SUCCESS &&
        applied) {
      if (app->selected >= app->scene.count) {
        app->selected =
            app->scene.count > 0U ? (app->scene.count - 1U) : SIZE_MAX;
      }
      set_msg(app->status, sizeof(app->status), "Son işlem geri alındı.");
    }
    return MT_SUCCESS;
  }

  if (cmd == MT_ECMD_REDO) {
    bool applied = false;
    if (mt_editor_history_redo(app->history, &app->scene, &applied) ==
            MT_SUCCESS &&
        applied) {
      if (app->selected >= app->scene.count) {
        app->selected =
            app->scene.count > 0U ? (app->scene.count - 1U) : SIZE_MAX;
      }
      set_msg(app->status, sizeof(app->status), "İşlem yinelendi.");
    }
    return MT_SUCCESS;
  }

  return MT_ERROR_INVALID_ARGUMENT;
}

MtResult mt_editor_app_click(MtEditorApp *app, MtVec2 pointer) {
  if (!app || !isfinite(pointer.x) || !isfinite(pointer.y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtEditorLayout lay = {0};
  const MtResult lr = mt_editor_app_layout(app->width, app->height, &lay);
  if (lr != MT_SUCCESS) {
    return lr;
  }

  /* 1. Ust arac cubugu dugmeleri */
  const MtEditorCmd btn_cmds[MT_EDITOR_TOOLBAR_BTNS] = {
      MT_ECMD_ADD_NODE,    MT_ECMD_UNDO,        MT_ECMD_REDO,
      MT_ECMD_TOGGLE_SNAP, MT_ECMD_TOGGLE_PLAY, MT_ECMD_SAVE_SCENE,
  };
  for (size_t i = 0; i < MT_EDITOR_TOOLBAR_BTNS; ++i) {
    if (rect_contains(lay.buttons[i], pointer)) {
      return mt_editor_app_command(app, btn_cmds[i]);
    }
  }

  /* 2. Sol hiyerarsi listesi */
  if (rect_contains(lay.hierarchy, pointer)) {
    const float local_y = pointer.y - (lay.hierarchy.y + 34.0F);
    if (local_y >= 0.0F) {
      const size_t row = (size_t)(local_y / 26.0F);
      if (row < app->scene.count) {
        app->selected = row;
        set_msg(app->status, sizeof(app->status),
                "Hiyerarşiden düğüm seçildi.");
      }
    }
    return MT_SUCCESS;
  }

  /* 3. Orta 2D viewport nesne secimi */
  if (rect_contains(lay.viewport, pointer) && !app->playing) {
    const MtVec2 local = {pointer.x - lay.viewport.x,
                          pointer.y - lay.viewport.y};
    const MtEditorPickQuery q = {
        .camera = app->camera,
        .width = (uint32_t)lay.viewport.width,
        .height = (uint32_t)lay.viewport.height,
        .screen = local,
    };
    uint64_t picked_id = 0U;
    if (mt_editor_scene_pick(&app->scene, q, &picked_id) == MT_SUCCESS &&
        picked_id != 0U) {
      for (size_t i = 0; i < app->scene.count; ++i) {
        if (app->scene.nodes[i].id == picked_id) {
          app->selected = i;
          app->dragging = true;
          set_msg(app->status, sizeof(app->status),
                  "Viewport'tan düğüm seçildi.");
          break;
        }
      }
    } else {
      app->selected = SIZE_MAX;
      app->dragging = false;
    }
  }
  return MT_SUCCESS;
}

MtResult mt_editor_app_drag(MtEditorApp *app, MtVec2 pointer) {
  if (!app || !isfinite(pointer.x) || !isfinite(pointer.y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!app->dragging || app->playing || app->selected >= app->scene.count) {
    return MT_SUCCESS;
  }
  MtEditorLayout lay = {0};
  const MtResult lr = mt_editor_app_layout(app->width, app->height, &lay);
  if (lr != MT_SUCCESS) {
    return lr;
  }
  const MtVec2 local = {pointer.x - lay.viewport.x, pointer.y - lay.viewport.y};
  MtVec2 world = {0};
  if (mt_camera2_screen_to_world(app->camera, (uint32_t)lay.viewport.width,
                                 (uint32_t)lay.viewport.height, local,
                                 &world) == MT_SUCCESS) {
    if (app->grid_snap) {
      (void)mt_editor_snap_grid(world, app->grid_size, &world);
    }
    app->scene.nodes[app->selected].transform.translation = world;
    (void)mt_editor_history_push(app->history, &app->scene,
                                 app->scene.nodes[app->selected].id);
  }
  return MT_SUCCESS;
}

MtResult mt_editor_app_tick(MtEditorApp *app, float dt) {
  if (!app || !isfinite(dt) || dt <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!app->playing) {
    return MT_SUCCESS;
  }
  const uint64_t step_ns = (uint64_t)((double)dt * 1e9);
  return mt_editor_preview_step(&app->preview, step_ns > 0U ? step_ns : 1U,
                                (MtVec2){1.5F, 0.0F});
}
