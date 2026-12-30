#include "studio.h"
#include <math.h>
#include <stdio.h>

static bool push_button(MtVec2 point, Uint8 key, bool down) {
  SDL_Event e = {.button = {.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN
                                         : SDL_EVENT_MOUSE_BUTTON_UP,
                            .button = key,
                            .down = down,
                            .x = point.x,
                            .y = point.y}};
  return SDL_PushEvent(&e);
}

static bool push_click(MtVec2 point) {
  return push_button(point, SDL_BUTTON_LEFT, true) &&
         push_button(point, SDL_BUTTON_LEFT, false);
}

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

static bool find_diag_hit(const Studio *s, int index, MtVec2 *out) {
  const float d = SDL_GetWindowPixelDensity(s->window);
  for (int i = 0; i < s->hit_count; ++i) {
    const Hit h = s->edit->hits[i];
    if (h.action == DIAG_JUMP && h.index == index) {
      *out = (MtVec2){(h.area.x + h.area.width / 2) / d,
                      (h.area.y + h.area.height / 2) / d};
      return true;
    }
  }
  return false;
}

bool studio_check_diag(Studio *s, int step, const char *secret_token) {
  MtEditorApp *a = &s->app;
  MtVec2 p = {0};

  switch (step) {
  case 0:
    /* 1) Eksik doku (node 2) ve geçersiz ölçek (node 4) + 20 taşma nesnesi. */
    SDL_strlcpy(a->scene.nodes[1].asset, "assets/missing.png",
                sizeof(a->scene.nodes[1].asset));
    a->scene.nodes[3].transform.scale = (MtVec2){0.01f, 0.01f};
    for (int k = 0; k < 20; ++k) {
      MtEditorNode extra = {
          .id = 100 + (uint64_t)k,
          .visible = true,
          .transform = {.scale = {1, 1}, .translation = {0, 0}}};
      SDL_snprintf(extra.name, sizeof(extra.name), "Fazla_%d", k);
      SDL_strlcpy(extra.asset, "assets/extra_missing.png", sizeof(extra.asset));
      if (mt_editor_scene_add(&a->scene, extra) != MT_SUCCESS)
        return false;
    }
    return push_key(SDLK_SPACE);
  case 1:
    /* Günlük DIAG_MAX (16) ile sınırlı ve özel yol sızdırmamalı. */
    if (!a->playing || s->edit->diag_count != DIAG_MAX || s->filter != 3)
      return false;
    for (int i = 0; i < s->edit->diag_count; ++i)
      if (SDL_strstr(s->edit->diags[i].message, secret_token) != NULL ||
          SDL_strstr(s->edit->diags[i].message, "/tmp") != NULL)
        return false;
    /* Fazla nesneleri temizle ve yalnız eksik doku + geçersiz ölçeği bırak. */
    return push_key(SDLK_SPACE);
  case 2:
    if (a->playing)
      return false;
    a->scene.count = 7;
    a->selected = 0;
    SDL_Event exp = {.key = {.type = SDL_EVENT_KEY_DOWN,
                             .key = SDLK_E,
                             .mod = SDL_KMOD_CTRL,
                             .down = 1}};
    return SDL_PushEvent(&exp) && push_key(SDLK_SPACE);
  case 3:
    /* Tam 2 tanı: biri eksik doku (id=2), biri geçersiz dönüşüm (id=4). */
    if (!a->playing || s->edit->diag_count != 2 ||
        s->edit->diags[0].node_id != 2 || s->edit->diags[1].node_id != 4)
      return false;
    if (!find_diag_hit(s, 0, &p))
      return false;
    return push_click(p);
  case 4:
    /* Tıklayınca önizleme durdu, doğru nesne (id=2, index=1) seçildi ve kamera
     * ona odaklandı. Şimdi ikinci tanıya (id=4, index=3) tıkla. */
    if (a->playing || a->selected != 1 || a->scene.nodes[1].id != 2 ||
        fabsf(a->camera.position.x -
              a->scene.nodes[1].transform.translation.x) > 1e-4f)
      return false;
    if (!find_diag_hit(s, 1, &p))
      return false;
    return push_click(p);
  case 5:
    /* Doğru nesne (id=4, index=3) seçildi. İki sorunu da giderip yeniden
     * oynat! */
    if (a->selected != 3 || a->scene.nodes[3].id != 4)
      return false;
    SDL_strlcpy(a->scene.nodes[1].asset, "sprites/pine.png",
                sizeof(a->scene.nodes[1].asset));
    a->scene.nodes[3].transform.scale = (MtVec2){4.9f, 2.45f};
    return push_key(SDLK_SPACE);
  case 6:
    /* Sorun giderildi -> diag_count == 0, temiz önizleme çalışıyor! */
    if (!a->playing || s->edit->diag_count != 0)
      return false;
    return push_key(SDLK_SPACE);
  case 7:
    printf("diag_ok cap=%d fixed_count=%d\n", DIAG_MAX, s->edit->diag_count);
    return !a->playing && s->edit->diag_count == 0;
  default:
    return false;
  }
}
