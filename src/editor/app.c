#include <math.h>
#include <mathot/editor_app.h>
#include <string.h>

extern void mt_editor_history_break_coalesce(MtEditorHistory *history);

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
  const char *prefix = "Object_";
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
  const float side = fminf(floorf(w * 0.21f), 228);
  const float right = fminf(floorf(w * 0.25f), 282);
  const float top = 56, status = 28;
  const float bottom = h >= 600 ? 172 : 0;
  const float vh = h - top - status - bottom;
  out->toolbar = (MtRect){0, 0, w, top};
  out->hierarchy = (MtRect){0, top, side, vh};
  out->inspector = (MtRect){w - right, top, right, h - top - status};
  out->viewport = (MtRect){side, top + 40, w - side - right, vh - 40};
  out->statusbar = (MtRect){0, h - status, w, status};
  if (width >= 920) {
    out->buttons[0] = (MtRect){144, 11, 104, 34};
    out->buttons[1] = (MtRect){270, 11, 34, 34};
    out->buttons[2] = (MtRect){308, 11, 34, 34};
    out->buttons[3] = (MtRect){w - 266, 11, 94, 34};
    out->buttons[4] = (MtRect){floorf(w / 2) - 54, 11, 108, 34};
    out->buttons[5] = (MtRect){w - 112, 11, 96, 34};
  } else {
    const float bw = floorf(w / MT_EDITOR_TOOLBAR_BTNS);
    for (size_t i = 0; i < MT_EDITOR_TOOLBAR_BTNS; ++i)
      out->buttons[i] = (MtRect){(float)i * bw, 11, bw, 34};
  }
  return MT_SUCCESS;
}

static MtResult app_init_common(MtEditorApp *app, uint32_t width,
                                uint32_t height, bool seed_nodes) {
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
      .next_id = seed_nodes ? 4U : 1U,
      .tool = MT_ETOOL_SELECT,
  };
  set_msg(app->save_path, sizeof(app->save_path), "editor_scene.mtscene");
  set_msg(app->export_path, sizeof(app->export_path), "export_manifest.txt");
  mt_editor_scene_init(&app->scene);
  const MtResult hr = mt_editor_history_create(32U, &app->history);
  if (hr != MT_SUCCESS) {
    return hr;
  }

  if (!seed_nodes) {
    /* Empty session: zero nodes, history holds the empty scene. */
    if (mt_editor_history_push(app->history, &app->scene, 0U) != MT_SUCCESS) {
      mt_editor_app_shutdown(app);
      return MT_ERROR_OUT_OF_MEMORY;
    }
    set_msg(app->status, sizeof(app->status),
            "Empty scene. Create or open a project to start.");
    return MT_SUCCESS;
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
          "Editör hazır: Sol tık seç, 1/2/3 araç, Boşluk oynat, E dışa aktar.");
  return MT_SUCCESS;
}

MtResult mt_editor_app_init(MtEditorApp *app, uint32_t width, uint32_t height) {
  return app_init_common(app, width, height, true);
}

MtResult mt_editor_app_init_empty(MtEditorApp *app, uint32_t width,
                                  uint32_t height) {
  return app_init_common(app, width, height, false);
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

MtResult mt_editor_app_set_tool(MtEditorApp *app, MtEditorTool tool) {
  if (!app || (tool != MT_ETOOL_SELECT && tool != MT_ETOOL_TILE_PAINT &&
               tool != MT_ETOOL_COLLIDER_PAINT)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  app->tool = tool;
  app->dragging = false;
  if (tool == MT_ETOOL_SELECT) {
    set_msg(app->status, sizeof(app->status), "Araç: Seçim / Taşıma.");
  } else if (tool == MT_ETOOL_TILE_PAINT) {
    set_msg(app->status, sizeof(app->status), "Araç: Karo Boyama Fırçası.");
  } else {
    set_msg(app->status, sizeof(app->status), "Araç: Çarpışma Boyama Fırçası.");
  }
  return MT_SUCCESS;
}

MtResult mt_editor_app_paint_at(MtEditorApp *app, MtVec2 world_pos) {
  if (!app || !isfinite(world_pos.x) || !isfinite(world_pos.y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const int col =
      (int)floorf(world_pos.x + ((float)MT_EDITOR_TILE_COLS * 0.5F));
  const int row =
      (int)floorf(world_pos.y + ((float)MT_EDITOR_TILE_ROWS * 0.5F));
  if (col < 0 || col >= MT_EDITOR_TILE_COLS || row < 0 ||
      row >= MT_EDITOR_TILE_ROWS) {
    return MT_SUCCESS;
  }
  const size_t idx = ((size_t)row * (size_t)MT_EDITOR_TILE_COLS) + (size_t)col;
  app->tiles[idx] = (app->tool == MT_ETOOL_COLLIDER_PAINT) ? 2U : 1U;
  return MT_SUCCESS;
}

MtResult mt_editor_app_add_rule(MtEditorApp *app, MtBehaviorRule rule) {
  if (!app || app->rule_count >= MT_EDITOR_MAX_RULES) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtRuleEntry entry = {0};
  if (mt_rules_from_behavior(&rule, &entry) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  app->rule_entries[app->rule_count] = entry;
  app->rules[app->rule_count++] = rule;
  set_msg(app->status, sizeof(app->status), "Kodsuz davranış kuralı eklendi.");
  return MT_SUCCESS;
}

MtResult mt_editor_app_add_rule_entry(MtEditorApp *app,
                                      const MtRuleEntry *rule) {
  if (!app || !rule || app->rule_count >= MT_EDITOR_MAX_RULES) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtBehaviorRule beh = {0};
  if (mt_rules_validate_entry(rule) != MT_SUCCESS ||
      mt_rules_to_behavior(rule, &beh) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  app->rule_entries[app->rule_count] = *rule;
  app->rules[app->rule_count++] = beh;
  set_msg(app->status, sizeof(app->status), "Kodsuz davranış kuralı eklendi.");
  return MT_SUCCESS;
}

MtResult mt_editor_app_nudge(MtEditorApp *app, MtEditorNudgeSpec spec) {
  if (!app || !isfinite(spec.delta_pos.x) || !isfinite(spec.delta_pos.y) ||
      !isfinite(spec.delta_scale.x) || !isfinite(spec.delta_scale.y)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (app->playing || app->selected >= app->scene.count) {
    return MT_SUCCESS;
  }
  MtEditorNode *n = &app->scene.nodes[app->selected];
  n->transform.translation.x += spec.delta_pos.x;
  n->transform.translation.y += spec.delta_pos.y;
  n->transform.scale.x = fmaxf(0.2F, n->transform.scale.x + spec.delta_scale.x);
  n->transform.scale.y = fmaxf(0.2F, n->transform.scale.y + spec.delta_scale.y);
  (void)mt_editor_history_push(app->history, &app->scene, n->id);
  set_msg(app->status, sizeof(app->status), "Seçili düğüm güncellendi.");
  return MT_SUCCESS;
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
      app->preview_score = 0;
      for (size_t i = 0; i < app->rule_count; ++i) {
        app->rules[i].elapsed_ns = 0U;
      }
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

  if (cmd == MT_ECMD_LOAD_SCENE) {
    if (app->playing) {
      return MT_SUCCESS;
    }
    MtEditorScene loaded = {0};
    mt_editor_scene_init(&loaded);
    const MtResult r = mt_editor_scene_load(app->save_path, &loaded);
    if (r == MT_SUCCESS) {
      mt_editor_scene_free(&app->scene);
      app->scene = loaded;
      app->selected = app->scene.count > 0U ? 0U : SIZE_MAX;
      (void)mt_editor_history_push(app->history, &app->scene, 0U);
      set_msg(app->status, sizeof(app->status), "Sahne diskten yüklendi.");
    } else {
      mt_editor_scene_free(&loaded);
    }
    return r;
  }

  if (cmd == MT_ECMD_EXPORT_MANIFEST) {
    const MtResult r = mt_editor_export_manifest(&app->scene, app->export_path);
    if (r == MT_SUCCESS) {
      set_msg(app->status, sizeof(app->status),
              "Dağıtım manifesti dışa aktarıldı.");
    }
    return r;
  }

  if (app->playing) {
    set_msg(app->status, sizeof(app->status),
            "Önizleme açıkken sahne değiştirilemez.");
    return MT_SUCCESS;
  }

  if (cmd == MT_ECMD_ADD_RULE) {
    const uint64_t target =
        app->selected < app->scene.count
            ? app->scene.nodes[app->selected].id
            : (app->scene.count > 0U ? app->scene.nodes[0].id : 1U);
    MtRuleEntry entry = {0};
    const MtResult br = mt_rules_build_preset(
        MT_RULE_PRESET_TIMER_SCORE,
        (MtRulePresetSpec){.source_id = target, .interval_ms = 250U}, &entry);
    if (br != MT_SUCCESS) {
      return br;
    }
    return mt_editor_app_add_rule_entry(app, &entry);
  }

  if (cmd == MT_ECMD_ADD_NODE) {
    // Yükleme ve geri alma, sayacın önceden verdiği kimlikleri geri
    // getirebilir.
    uint64_t new_id = app->next_id ? app->next_id : 1;
    size_t i = 0;
    while (i < app->scene.count) {
      if (app->scene.nodes[i++].id == new_id) {
        new_id = new_id == UINT64_MAX ? 1 : new_id + 1;
        i = 0;
      }
    }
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
      app->next_id = new_id == UINT64_MAX ? 1 : new_id + 1;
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

MtResult mt_editor_app_pan(MtEditorApp *app, MtVec2 delta_px) {
  if (!app || !isfinite(delta_px.x) || !isfinite(delta_px.y) ||
      app->camera.zoom <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  app->camera.position.x -= delta_px.x / app->camera.zoom;
  app->camera.position.y += delta_px.y / app->camera.zoom;
  return MT_SUCCESS;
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
    const float local_y = pointer.y - (lay.hierarchy.y + 44.0F);
    if (local_y >= 0.0F) {
      const size_t row = (size_t)(local_y / 32.0F);
      if (row < app->scene.count) {
        app->selected = row;
        set_msg(app->status, sizeof(app->status),
                "Hiyerarşiden düğüm seçildi.");
      }
    }
    return MT_SUCCESS;
  }

  /* 3. Orta 2D viewport: arac moduna gore boya veya sec */
  if (rect_contains(lay.viewport, pointer) && !app->playing) {
    const MtVec2 local = {pointer.x - lay.viewport.x,
                          pointer.y - lay.viewport.y};
    if (app->tool != MT_ETOOL_SELECT) {
      MtVec2 world = {0};
      if (mt_camera2_screen_to_world(app->camera, (uint32_t)lay.viewport.width,
                                     (uint32_t)lay.viewport.height, local,
                                     &world) == MT_SUCCESS) {
        app->dragging = true;
        return mt_editor_app_paint_at(app, world);
      }
      return MT_SUCCESS;
    }

    const MtEditorPickQuery q = {
        .camera = app->camera,
        .width = (uint32_t)lay.viewport.width,
        .height = (uint32_t)lay.viewport.height,
        .screen = local,
        .half_size = 0.5F,
    };
    uint64_t picked_id = 0U;
    if (mt_editor_scene_pick(&app->scene, q, &picked_id) == MT_SUCCESS &&
        picked_id != 0U) {
      for (size_t i = 0; i < app->scene.count; ++i) {
        if (app->scene.nodes[i].id == picked_id) {
          app->selected = i;
          app->dragging = true;
          mt_editor_history_break_coalesce(app->history);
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
  if (!app->dragging || app->playing) {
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
    if (app->tool != MT_ETOOL_SELECT) {
      return mt_editor_app_paint_at(app, world);
    }
    if (app->selected >= app->scene.count) {
      return MT_SUCCESS;
    }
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
  const uint64_t ns = step_ns > 0U ? step_ns : 1U;
  const MtResult r =
      mt_editor_preview_step(&app->preview, ns, (MtVec2){1.5F, 0.0F});
  if (r != MT_SUCCESS) {
    return r;
  }
  if (app->rule_count > 0U) {
    MtRuleContext ctx = {
        .rules = app->rules,
        .count = app->rule_count,
        .score = app->preview_score,
    };
    const MtStep empty_step = {0};
    (void)mt_editor_rules_step(&ctx, &app->preview.runtime, &empty_step, ns);
    app->preview_score = ctx.score;
  }
  return MT_SUCCESS;
}
