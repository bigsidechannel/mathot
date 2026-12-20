#include "studio/studio.h"
#include "../src/platform/window.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static MtEditorNode *selection(Studio *s) {
  return s->app.selected < s->app.scene.count
             ? &s->app.scene.nodes[s->app.selected]
             : NULL;
}

static void frame_scene(Studio *s) {
  MtRect v = s->layout.viewport;
  s->home_zoom = fminf(v.width / 16, v.height / 9);
  s->app.camera = (MtCamera2){.zoom = s->home_zoom};
}

static bool initial_scene(Studio *s) {
  // Örnek içerik yalnız masaüstü uygulamasına aittir.
  MtEditorApp *a = &s->app;
  mt_editor_scene_free(&a->scene);
  mt_editor_scene_init(&a->scene);
  mt_editor_history_destroy(a->history);
  a->history = NULL;
  if (mt_editor_history_create(64, &a->history) != MT_SUCCESS)
    return false;
  static const struct {
    const char *name;
    int asset;
    float x, y, w, h;
  } nodes[] = {{"Çamlar", 1, -5.6f, .43f, 2.8f, 4.2f},
               {"Uzak çam", 1, 5.55f, 1.58f, 1.7f, 2.7f},
               {"Ana ada", 2, -3.75f, -2.58f, 7.7f, 2.9f},
               {"Üst geçit", 4, 4.65f, -.62f, 4.9f, 2.45f},
               {"Sandık", 5, -4.48f, -.95f, 1.12f, 1.12f},
               {"Kristal", 3, 3.95f, 1.31f, 1.48f, 1.86f},
               {"Gezgin", 0, -1.97f, -.61f, 1.56f, 1.64f}};
  for (size_t i = 0; i < SDL_arraysize(nodes); ++i) {
    MtEditorNode n = {.id = i + 1,
                      .visible = true,
                      .transform = {.scale = {nodes[i].w, nodes[i].h},
                                    .translation = {nodes[i].x, nodes[i].y}}};
    SDL_strlcpy(n.name, nodes[i].name, sizeof(n.name));
    SDL_strlcpy(n.asset, s->media[nodes[i].asset].path, sizeof(n.asset));
    if (mt_editor_scene_add(&a->scene, n) != MT_SUCCESS)
      return false;
  }
  a->next_id = a->scene.count + 1;
  a->selected = a->scene.count - 1;
  a->grid_snap = false;
  frame_scene(s);
  studio_status(
      s, "Gün batımı   ·   Nesneyi taşıyın veya raftan bir görsel sürükleyin.");
  return mt_editor_history_push(a->history, &a->scene, 0) == MT_SUCCESS;
}

static void record(Studio *s) {
  if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
    studio_status(s, "İşlem geçmişe eklenemedi.");
}

static void command(Studio *s, MtEditorCmd cmd) {
  if (cmd == MT_ECMD_SAVE_SCENE && !s->opened &&
      SDL_GetPathInfo(s->app.save_path, NULL)) {
    studio_status(
        s,
        "Kayıt zaten var. Önce L ile açın veya dosyayı başka klasöre taşıyın.");
    return;
  }
  if (cmd == MT_ECMD_LOAD_SCENE && s->app.playing)
    return;
  if (mt_editor_app_command(&s->app, cmd) != MT_SUCCESS) {
    studio_status(
        s, "İşlem başarısız. Sahne dosyasını ve yazma iznini kontrol edin.");
    return;
  }
  if (cmd == MT_ECMD_SAVE_SCENE || cmd == MT_ECMD_LOAD_SCENE)
    s->opened = true;
  if (cmd == MT_ECMD_SAVE_SCENE)
    studio_status(
        s, "Nesneler kaydedildi. Karo ve kurallar yalnız bu oturumda kalır.");
  if (cmd == MT_ECMD_LOAD_SCENE) {
    s->row = 0;
    for (size_t i = 0; i < s->app.scene.count; ++i)
      if (!studio_find(s, s->app.scene.nodes[i].asset))
        studio_status(
            s, "Eksik görsel var. Nesneyi seçip raftan yeni görsel atayın.");
  }
  if (cmd == MT_ECMD_ADD_NODE)
    s->row = SDL_max(0, (int)s->app.scene.count - 1);
}

static MtVec2 world(Studio *s) {
  MtRect r = s->layout.viewport;
  MtVec2 point = {0};
  mt_camera2_screen_to_world(
      s->app.camera, (uint32_t)r.width, (uint32_t)r.height,
      (MtVec2){s->mouse.x - r.x, s->mouse.y - r.y}, &point);
  return point;
}

static float *property(MtEditorNode *n, int i) {
  switch (i) {
  case 0:
    return &n->transform.translation.x;
  case 1:
    return &n->transform.translation.y;
  case 2:
    return &n->transform.scale.x;
  case 3:
    return &n->transform.scale.y;
  default:
    return &n->transform.radians;
  }
}

static bool parse_number(const char *text, float *out) {
  while (*text == ' ' || *text == '\t')
    ++text;
  if (!*text)
    return false;
  const char *p = text;
  if (*p == '+' || *p == '-')
    ++p;
  bool digits = false;
  while (*p >= '0' && *p <= '9') {
    digits = true;
    ++p;
  }
  if (*p == '.') {
    ++p;
    while (*p >= '0' && *p <= '9') {
      digits = true;
      ++p;
    }
  }
  if (!digits)
    return false;
  while (*p == ' ' || *p == '\t')
    ++p;
  if (*p != '\0')
    return false;
  char *end = NULL;
  double value = strtod(text, &end);
  if (end == text || !isfinite(value) || fabs(value) > 100000.0)
    return false;
  *out = (float)value;
  return true;
}

static void finish_edit(Studio *s, bool commit) {
  if (!s->editing)
    return;
  MtEditorNode *n = selection(s);
  if (commit && n) {
    if (s->edit_field < 0) {
      if (s->input[0] && !SDL_strpbrk(s->input, "|\r\n")) {
        SDL_strlcpy(n->name, s->input, sizeof(n->name));
        record(s);
        studio_status(s, "Nesne adı güncellendi.");
      } else {
        studio_status(s, "Geçersiz ad. Önceki ad korundu.");
      }
    } else {
      float value = 0.0f;
      if (!parse_number(s->input, &value)) {
        studio_status(s, "Geçersiz sayı. Önceki değer korundu.");
      } else if ((s->edit_field == 2 || s->edit_field == 3) && value < 0.1f) {
        studio_status(s, "Ölçek en az 0.10 olmalı. Önceki değer korundu.");
      } else {
        if (s->edit_field == 4)
          value *= 0.017453293f;
        *property(n, s->edit_field) = value;
        record(s);
        studio_status(s, "Özellik güncellendi.");
      }
    }
  }
  SDL_StopTextInput(s->window);
  s->editing = false;
  s->edit_field = -1;
}

static void activate(Studio *s, Hit h) {
  MtEditorApp *a = &s->app;
  const int i = h.index;
  if (a->playing && h.action != COMMAND && h.action != GRID &&
      h.action != CENTER && h.action != BACKDROP)
    return;
  switch (h.action) {
  case COMMAND:
    command(s, (MtEditorCmd)i);
    break;
  case TOOL:
    mt_editor_app_set_tool(a, (MtEditorTool)i);
    break;
  case CENTER:
    frame_scene(s);
    break;
  case GRID:
    s->grid = !s->grid;
    break;
  case BACKDROP:
    s->sky = !s->sky;
    break;
  case FILTER:
    s->filter = i;
    s->offset = 0;
    break;
  case BROWSER_PREV:
    --s->offset;
    break;
  case BROWSER_NEXT:
    ++s->offset;
    break;
  case SELECT:
    if ((size_t)i < a->scene.count) {
      if (s->picking_parent && selection(s)) {
        MtEditorNode *n = selection(s);
        const MtReparentSpec spec = {.node_id = n->id,
                                     .new_parent_id = a->scene.nodes[i].id};
        s->picking_parent = false;
        if (mt_editor_scene_reparent(&a->scene, spec) == MT_SUCCESS) {
          record(s);
          studio_status(s, "Üst nesne güncellendi.");
        } else {
          studio_status(s, "Üst nesne reddedildi: döngü veya geçersiz seçim.");
        }
      } else {
        a->selected = (size_t)i;
      }
    }
    break;
  case VISIBLE:
    if ((size_t)i < a->scene.count) {
      a->scene.nodes[i].visible = !a->scene.nodes[i].visible;
      record(s);
    }
    break;
  case RENAME:
    if (selection(s)) {
      s->picking_parent = false;
      SDL_strlcpy(s->input, selection(s)->name, sizeof(s->input));
      s->edit_field = -1;
      s->editing = SDL_StartTextInput(s->window);
      studio_status(s,
                    "Adı düzenleyin. Enter ile onaylayın, Esc ile iptal edin.");
    }
    break;
  case PARENT_PICK:
    if (selection(s)) {
      s->picking_parent = !s->picking_parent;
      studio_status(s, s->picking_parent
                           ? "Sahne ağacından üst nesneyi seçin. Esc ile "
                             "iptal edin."
                           : "Üst nesne seçimi iptal edildi.");
    }
    break;
  case PARENT_CLEAR:
    if (selection(s) && selection(s)->parent_id != 0) {
      s->picking_parent = false;
      const MtReparentSpec spec = {.node_id = selection(s)->id,
                                   .new_parent_id = 0};
      if (mt_editor_scene_reparent(&a->scene, spec) == MT_SUCCESS) {
        record(s);
        studio_status(s, "Üst nesne Kök yapıldı.");
      }
    }
    break;
  case PROPERTY:
    if (selection(s)) {
      s->picking_parent = false;
      s->field = i;
      s->dragged_field = false;
      s->start_x = s->mouse.x;
      s->start_value = *property(selection(s), i);
      studio_status(s, "Yazmak için bırakın veya değer için yatay sürükleyin.");
    }
    break;
  case ASSET:
    if (s->media[i].broken)
      studio_status(s, "Dosya çözülemedi.");
    else if (s->media[i].audio)
      studio_status(s, studio_listen(s, &s->media[i])
                           ? "WAV önizlemesi başladı."
                           : "Ses aygıtı veya WAV açılamadı.");
    else
      s->drag_asset = i;
    break;
  }
}

static void press(Studio *s) {
  finish_edit(s, true);
  for (int i = s->hit_count - 1; i >= 0; --i)
    if (studio_inside(s->hits[i].area, s->mouse)) {
      activate(s, s->hits[i]);
      return;
    }
  s->picking_parent = false;
  if (!studio_inside(s->layout.viewport, s->mouse))
    return;
  mt_editor_app_click(&s->app, s->mouse);
  if (selection(s))
    s->grab = mt_vec2_sub(selection(s)->transform.translation, world(s));
}

static void move(Studio *s, MtVec2 delta) {
  MtEditorNode *n = selection(s);
  MtEditorApp *a = &s->app;
  if (s->pan) {
    mt_editor_app_pan(a, delta);
    return;
  }
  if (a->playing)
    return;
  if (s->field >= 0 && n) {
    if (!s->dragged_field && fabsf(s->mouse.x - s->start_x) >= 3.0f)
      s->dragged_field = true;
    if (!s->dragged_field)
      return;
    float speed = s->field == 4 ? .017453293f : .025f;
    if (SDL_GetModState() & SDL_KMOD_SHIFT)
      speed *= .1f;
    float value = s->start_value + (s->mouse.x - s->start_x) * speed;
    if (s->field == 2 || s->field == 3)
      value = fmaxf(.1f, value);
    *property(n, s->field) = value;
    s->gesture = 1;
  } else if (a->dragging && studio_inside(s->layout.viewport, s->mouse)) {
    if (a->tool != MT_ETOOL_SELECT)
      mt_editor_app_drag(a, s->mouse);
    else if (n) {
      MtVec2 pos = mt_vec2_add(world(s), s->grab);
      if (a->grid_snap)
        mt_editor_snap_grid(pos, a->grid_size, &pos);
      n->transform.translation = pos;
      s->gesture = 1;
    }
  }
}

static void release(Studio *s) {
  MtEditorApp *a = &s->app;
  if (s->field >= 0 && !s->dragged_field && !a->playing && selection(s)) {
    const int f = s->field;
    float v = *property(selection(s), f);
    if (f == 4)
      v *= 57.29578f;
    SDL_snprintf(s->input, sizeof(s->input), "%.2f", (double)v);
    s->edit_field = f;
    s->editing = SDL_StartTextInput(s->window);
    s->field = -1;
    s->gesture = 0;
    studio_status(s, "Sayı girin. Enter ile onaylayın, Esc ile iptal edin.");
    return;
  }
  if (s->gesture)
    record(s);
  s->gesture = 0;
  s->field = -1;
  s->dragged_field = false;
  a->dragging = false;
  if (s->drag_asset < 0)
    return;
  Media *m = &s->media[s->drag_asset];
  s->drag_asset = -1;
  if (a->playing)
    return;
  if (studio_inside(s->layout.viewport, s->mouse)) {
    MtEditorNode n = {
        .id = a->next_id,
        .visible = true,
        .transform = {.translation = world(s), .scale = {m->aspect, 1}}};
    if (a->grid_snap)
      mt_editor_snap_grid(n.transform.translation, a->grid_size,
                          &n.transform.translation);
    SDL_strlcpy(n.name, m->name, sizeof(n.name));
    SDL_strlcpy(n.asset, m->path, sizeof(n.asset));
    for (size_t j = 0; j < a->scene.count;) {
      if (a->scene.nodes[j++].id == n.id) {
        n.id = n.id == UINT64_MAX ? 1 : n.id + 1;
        j = 0;
      }
    }
    if (mt_editor_scene_add(&a->scene, n) != MT_SUCCESS) {
      studio_status(s, "Nesne eklenemedi.");
      return;
    }
    a->next_id = n.id == UINT64_MAX ? 1 : n.id + 1;
    a->selected = a->scene.count - 1;
    s->row = (int)a->selected;
    record(s);
    studio_status(s, "Nesne sahneye eklendi.");
  } else if (selection(s) && studio_inside(s->layout.inspector, s->mouse)) {
    MtEditorNode *n = selection(s);
    SDL_strlcpy(n->asset, m->path, sizeof(n->asset));
    record(s);
    studio_status(s, "Seçili nesnenin görseli değiştirildi.");
  } else
    studio_status(
        s, "Görseli sahneye veya seçili nesnenin özelliklerine sürükleyin.");
}

static bool key(Studio *s, SDL_Keycode code) {
  if (s->editing) {
    if (code == SDLK_RETURN || code == SDLK_KP_ENTER || code == SDLK_ESCAPE)
      finish_edit(s, code != SDLK_ESCAPE);
    else if (code == SDLK_DELETE)
      s->input[0] = 0;
    else if (code == SDLK_BACKSPACE) {
      size_t n = SDL_strlen(s->input);
      if (n) {
        do {
          --n;
        } while (n && ((unsigned char)s->input[n] & 0xc0) == 0x80);
        s->input[n] = 0;
      }
    }
    return true;
  }
  if (s->picking_parent && code == SDLK_ESCAPE) {
    s->picking_parent = false;
    studio_status(s, "Üst nesne seçimi iptal edildi.");
    return true;
  }
  if (s->field >= 0 || s->app.dragging || s->drag_asset >= 0)
    return true;
  switch (code) {
  case SDLK_ESCAPE:
    return false;
  case SDLK_N:
    command(s, MT_ECMD_ADD_NODE);
    break;
  case SDLK_DELETE:
    command(s, MT_ECMD_DELETE_NODE);
    break;
  case SDLK_Z:
    command(s, MT_ECMD_UNDO);
    break;
  case SDLK_Y:
    command(s, MT_ECMD_REDO);
    break;
  case SDLK_SPACE:
    command(s, MT_ECMD_TOGGLE_PLAY);
    break;
  case SDLK_G:
    command(s, MT_ECMD_TOGGLE_SNAP);
    break;
  case SDLK_S:
    command(s, MT_ECMD_SAVE_SCENE);
    break;
  case SDLK_L:
    command(s, MT_ECMD_LOAD_SCENE);
    break;
  case SDLK_E:
    command(s, MT_ECMD_EXPORT_MANIFEST);
    break;
  case SDLK_B:
    command(s, MT_ECMD_ADD_RULE);
    break;
  case SDLK_F:
    frame_scene(s);
    break;
  case SDLK_1:
  case SDLK_2:
  case SDLK_3:
    mt_editor_app_set_tool(&s->app, (MtEditorTool)(code - SDLK_1));
    break;
  default:
    break;
  }
  return true;
}

static bool event(Studio *s, SDL_Event ev) {
  float ratio = SDL_GetWindowPixelDensity(s->window);
  switch (ev.type) {
  case SDL_EVENT_QUIT:
  case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
    return false;
  case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    if (ev.window.data1 >= 960 && ev.window.data2 >= 660) {
      s->app.width = (uint32_t)ev.window.data1;
      s->app.height = (uint32_t)ev.window.data2;
      mt_editor_app_layout(s->app.width, s->app.height, &s->layout);
      if (s->app.camera.zoom == s->home_zoom && !s->app.camera.position.x &&
          !s->app.camera.position.y)
        frame_scene(s);
      s->hit_count = 0;
    }
    break;
  case SDL_EVENT_MOUSE_BUTTON_DOWN:
  case SDL_EVENT_MOUSE_BUTTON_UP:
    s->mouse = (MtVec2){ev.button.x * ratio, ev.button.y * ratio};
    if (ev.button.button == SDL_BUTTON_LEFT) {
      if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
        press(s);
      else
        release(s);
    }
    if (ev.button.button == SDL_BUTTON_RIGHT)
      s->pan = ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN &&
               studio_inside(s->layout.viewport, s->mouse);
    break;
  case SDL_EVENT_MOUSE_MOTION:
    s->mouse = (MtVec2){ev.motion.x * ratio, ev.motion.y * ratio};
    move(s, (MtVec2){ev.motion.xrel * ratio, ev.motion.yrel * ratio});
    break;
  case SDL_EVENT_MOUSE_WHEEL:
    if (studio_inside(s->layout.viewport, s->mouse)) {
      const MtVec2 anchor = world(s);
      command(s, ev.wheel.y > 0 ? MT_ECMD_ZOOM_IN : MT_ECMD_ZOOM_OUT);
      s->app.camera.position =
          mt_vec2_add(s->app.camera.position, mt_vec2_sub(anchor, world(s)));
    } else if (studio_inside(s->layout.hierarchy, s->mouse))
      s->row += ev.wheel.y < 0 ? 1 : -1;
    else if (s->mouse.y >= s->layout.statusbar.y - 172)
      s->offset += ev.wheel.y < 0 ? 1 : -1;
    break;
  case SDL_EVENT_KEY_DOWN:
    if (!ev.key.repeat || s->editing)
      return key(s, ev.key.key);
    break;
  case SDL_EVENT_TEXT_INPUT:
    if (s->editing &&
        SDL_strlen(s->input) + SDL_strlen(ev.text.text) < sizeof(s->input))
      SDL_strlcat(s->input, ev.text.text, sizeof(s->input));
    break;
  case SDL_EVENT_DROP_FILE:
    if (ev.drop.data)
      studio_import(s, ev.drop.data);
    break;
  case SDL_EVENT_WINDOW_FOCUS_LOST:
    s->pan = false;
    s->drag_asset = -1;
    s->picking_parent = false;
    release(s);
    finish_edit(s, false);
    break;
  default:
    break;
  }
  return true;
}

// Örnek sahnede yalnız robot ve kristal hareket eder.
static bool preview(MtEditorApp *a, float dt) {
  if (!a->playing)
    return true;
  uint64_t ns = (uint64_t)((double)dt * 1e9);
  if (mt_editor_preview_step(&a->preview, ns, (MtVec2){0}) != MT_SUCCESS)
    return false;
  const bool *keys = SDL_GetKeyboardState(NULL);
  for (size_t i = 0; i < a->preview.runtime.count; ++i) {
    MtEditorNode *n = &a->preview.runtime.nodes[i];
    if (SDL_strcmp(n->asset, "sprites/player.png") == 0) {
      n->transform.translation.x +=
          3 * dt * (float)(keys[SDL_SCANCODE_RIGHT] - keys[SDL_SCANCODE_LEFT]);
      n->transform.translation.y +=
          3 * dt * (float)(keys[SDL_SCANCODE_UP] - keys[SDL_SCANCODE_DOWN]);
    } else if (SDL_strcmp(n->asset, "sprites/goal.png") == 0) {
      n->transform.translation.y =
          a->scene.nodes[i].transform.translation.y +
          .14f * sinf((float)a->preview.elapsed_ns * 3e-9f);
    }
  }
  if (!a->rule_count)
    return true;
  MtRuleContext ctx = {
      .rules = a->rules, .count = a->rule_count, .score = a->preview_score};
  if (mt_editor_rules_step(&ctx, &a->preview.runtime, &(MtStep){0}, ns) !=
      MT_SUCCESS)
    return false;
  a->preview_score = ctx.score;
  return true;
}

static bool exercise(Studio *s) {
  MtRect r = s->layout.viewport;
  MtVec2 p = s->app.scene.nodes[6].transform.translation;
  s->app.selected = SIZE_MAX;
  s->mouse = (MtVec2){r.x + r.width / 2 + p.x * s->home_zoom,
                      r.y + r.height / 2 - p.y * s->home_zoom};
  press(s);
  if (!s->app.dragging || s->app.selected != 6)
    return false;
  s->mouse.x += 30;
  move(s, (MtVec2){30, 0});
  release(s);
  if (s->app.scene.nodes[6].transform.translation.x <= p.x)
    return false;
  key(s, SDLK_Z);
  if (s->app.scene.nodes[6].transform.translation.x != p.x)
    return false;
  key(s, SDLK_N);
  return s->app.scene.count == 8;
}

static bool filter_visible(Studio *s, int filter, int index) {
  activate(s, (Hit){.action = FILTER, .index = filter});
  if (!studio_draw(s) ||
      mt_renderer_present(s->renderer, (MtColor){0, 0, 0, 1}) != MT_SUCCESS)
    return false;
  bool present = false;
  for (int i = 0; i < s->hit_count; i++) {
    Hit h = s->hits[i];
    if (h.action != ASSET)
      continue;
    if (s->media[h.index].audio != (filter == 2))
      return false;
    if (h.index == index)
      present = true;
  }
  return present;
}

static bool check_media(Studio *s, char **files) {
  Media *bad = studio_find(s, "assets/bad.png");
  if (!bad || !bad->broken || SDL_GetPathInfo(s->app.save_path, NULL))
    return false;
  MtEditorNode *node = selection(s);
  SDL_strlcpy(node->asset, "assets/missing.png", sizeof(node->asset));
  record(s);
  command(s, MT_ECMD_SAVE_SCENE);
  command(s, MT_ECMD_LOAD_SCENE);
  if (!s->opened || !SDL_strstr(s->app.status, "Eksik"))
    return false;
  s->app.selected = 6;
  int i = s->count;
  studio_import(s, files[0]);
  studio_import(s, files[1]);
  if (s->count != i + 2 || !s->media[i].texture.id || !s->media[i + 1].audio)
    return false;
  if (!filter_visible(s, 2, i + 1))
    return false;
  activate(s, (Hit){.action = ASSET, .index = i + 1});
  if (!s->sound || s->filter != 2)
    return false;
  if (!filter_visible(s, 1, i))
    return false;
  activate(s, (Hit){.action = ASSET, .index = i});
  s->mouse = (MtVec2){s->layout.inspector.x + 10, s->layout.inspector.y + 100};
  release(s);
  command(s, MT_ECMD_SAVE_SCENE);
  key(s, SDLK_Z);
  if (SDL_strcmp(s->app.scene.nodes[6].asset, "assets/missing.png") != 0)
    return false;
  command(s, MT_ECMD_LOAD_SCENE);
  return s->app.scene.count == 7 &&
         studio_find(s, s->app.scene.nodes[6].asset) == &s->media[i];
}

int main(int argc, char **argv) {
  const bool placement = argc >= 2 && strcmp(argv[1], "--test-placement") == 0;
  int scale = 0;
  if (placement) {
    if (argc != 3 || (strcmp(argv[2], "1") && strcmp(argv[2], "2")))
      return EXIT_FAILURE;
    scale = argv[2][0] - '0';
  }
  const bool inspect_save =
      argc == 2 && strcmp(argv[1], "--test-inspector-save") == 0;
  const bool inspect_reload =
      argc == 2 && strcmp(argv[1], "--test-inspector-reload") == 0;
  const bool inspect = inspect_save || inspect_reload;
  const bool history = argc == 2 && strcmp(argv[1], "--test-history") == 0;
  const bool media = argc == 4 && strcmp(argv[1], "--test-media") == 0;
  const bool test = media || (argc == 2 && strcmp(argv[1], "--test") == 0);
  const bool compact = argc == 2 && strcmp(argv[1], "--compact") == 0;
  const uint32_t width = compact ? 960 : 1360, height = compact ? 660 : 824;
  MtWindow *window = NULL;
  Studio s = {.drag_asset = -1,
              .field = -1,
              .edit_field = -1,
              .sky = true,
              .expected_density = scale};
  bool ok = mt_editor_app_init(&s.app, width, height) == MT_SUCCESS &&
            mt_window_create_internal(
                (MtWindowConfig){"mathot   ·   2D Editör", width, height},
                placement, &window) == MT_SUCCESS &&
            mt_renderer_create(window, &s.renderer) == MT_SUCCESS;
  if (ok) {
    int count = 0;
    SDL_Window **windows = SDL_GetWindows(&count);
    if (count == 1)
      s.window = windows[0];
    SDL_free(windows);
    ok = s.window && SDL_SetWindowMinimumSize(s.window, 960, 660) &&
         mt_editor_app_layout(s.app.width, s.app.height, &s.layout) ==
             MT_SUCCESS &&
         studio_load(&s) && initial_scene(&s);
  }
  uint64_t last = mt_time_ns();
  int frames = 0;
  bool running = true;
  const int inspect_limit = inspect_reload ? 3 : 18;
  while (ok && running) {
    SDL_Event ev;
    while (SDL_PollEvent(&ev) && running)
      running = event(&s, ev);
    if (!running)
      break;
    uint64_t now = mt_time_ns();
    float dt = fminf(.05f, fmaxf(.001f, (float)(now - last) * 1e-9f));
    last = now;
    if (test) {
      if (frames == 1)
        ok = media ? check_media(&s, argv + 2) : exercise(&s);
      if (frames == 2 || frames == 4)
        command(&s, MT_ECMD_TOGGLE_PLAY);
    }
    ok = ok && preview(&s.app, dt);
    if (ok && !mt_window_minimized(window))
      ok = studio_draw(&s) &&
           mt_renderer_present(s.renderer, (MtColor){.009f, .012f, .018f, 1}) ==
               MT_SUCCESS;
    if (placement && ok) {
      ok = studio_check_placement(&s, frames);
      if (!ok)
        SDL_SetError("Yerleştirme adımı %d başarısız (beklenen yoğunluk %d)",
                     frames, scale);
      if (++frames == 9)
        break;
    }
    if (inspect && ok) {
      ok = studio_check_inspector(&s, frames, inspect_reload);
      if (!ok)
        SDL_SetError("Panel adımı %d başarısız (%s)", frames,
                     inspect_reload ? "yeniden açma" : "kayıt");
      if (++frames == inspect_limit)
        break;
    }
    if (history && ok) {
      ok = studio_check_history(&s, frames);
      if (!ok)
        SDL_SetError("Geçmiş adımı %d başarısız", frames);
      if (++frames == 20)
        break;
    }
    if (test && ++frames >= 5)
      break;
    SDL_Delay(16);
  }
  if ((placement && frames < 9) || (inspect && frames < inspect_limit) ||
      (history && frames < 20) || (test && frames < 5))
    ok = false;
  if (!ok)
    fprintf(stderr, "mathot-editor: %s\n", SDL_GetError());
  studio_unload(&s);
  mt_editor_app_shutdown(&s.app);
  mt_renderer_destroy(s.renderer);
  mt_window_destroy(window);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
