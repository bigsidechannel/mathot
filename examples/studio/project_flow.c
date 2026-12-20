#include "studio.h"
#include <stdio.h>

static bool push_key(SDL_Keycode code) {
  SDL_Event e = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .down = 1}};
  return SDL_PushEvent(&e);
}

static bool push_drop(const char *path) {
  SDL_Event e = {.drop = {.type = SDL_EVENT_DROP_FILE, .data = path}};
  return SDL_PushEvent(&e);
}

/* args: [0]=dir1 [1]=dir2 [2]=bad_mtproj [3]=img1 [4]=wav2 */
bool studio_check_project_flow(Studio *s, int step, char **args) {
  const MtEditorApp *a = &s->app;
  switch (step) {
  case 0:
    /* Başlangıçta örnek sahne ayrı açılır. */
    if (s->has_project || a->scene.count != 7)
      return false;
    return studio_new_project(s, args[0], "İlk Proje");
  case 1:
    /* Boş proje 0 nesne ile açılır, ilk görsel içe aktarılır. */
    if (!s->has_project || a->scene.count != 0 ||
        SDL_strcmp(s->project.name, "İlk Proje") != 0)
      return false;
    studio_import(s, args[3]);
    if (!studio_find(s, "assets/red.png"))
      return false;
    return push_key(SDLK_N);
  case 2:
    if (a->scene.count != 1)
      return false;
    SDL_strlcpy(s->app.scene.nodes[0].name, "Birinci",
                sizeof(s->app.scene.nodes[0].name));
    SDL_strlcpy(s->app.scene.nodes[0].asset, "assets/red.png",
                sizeof(s->app.scene.nodes[0].asset));
    return push_key(SDLK_S);
  case 3:
    /* İkinci boş proje: önceki projenin sahnesi ve varlıkları karışmaz. */
    if (!studio_new_project(s, args[1], "İkinci Proje"))
      return false;
    if (a->scene.count != 0 || studio_find(s, "assets/red.png") != NULL)
      return false;
    studio_import(s, args[4]);
    if (!studio_find(s, "assets/tone.wav"))
      return false;
    return push_key(SDLK_N);
  case 4:
    if (a->scene.count != 1)
      return false;
    SDL_strlcpy(s->app.scene.nodes[0].name, "İkinci",
                sizeof(s->app.scene.nodes[0].name));
    return push_key(SDLK_S);
  case 5: {
    /* Eksik ve bozuk proje seçimi reddedilir, İkinci Proje korunur. */
    if (studio_open_project(s, "/olmayan/yol/project.mtproj"))
      return false;
    if (studio_open_project(s, args[2]))
      return false;
    if (!s->has_project || SDL_strcmp(s->project.name, "İkinci Proje") != 0 ||
        a->scene.count != 1 ||
        SDL_strcmp(a->scene.nodes[0].name, "İkinci") != 0)
      return false;
    /* İlk projeyi .mtproj bırakma olayıyla yeniden aç. */
    static char mtproj1[1280];
    SDL_snprintf(mtproj1, sizeof(mtproj1), "%s/project.mtproj", args[0]);
    return push_drop(mtproj1);
  }
  case 6:
    if (!s->has_project || SDL_strcmp(s->project.name, "İlk Proje") != 0 ||
        a->scene.count != 1 ||
        SDL_strcmp(a->scene.nodes[0].name, "Birinci") != 0 ||
        SDL_strcmp(a->scene.nodes[0].asset, "assets/red.png") != 0 ||
        !studio_find(s, "assets/red.png") ||
        studio_find(s, "assets/tone.wav") != NULL)
      return false;
    return true;
  case 7:
    /* Dolu klasöre yeni proje oluşturma reddedilir, İlk Proje korunur. */
    return !studio_new_project(s, args[0], "Çakışma") &&
           SDL_strcmp(s->project.name, "İlk Proje") == 0 && a->scene.count == 1;
  case 8:
    printf("project_flow_ok p1=%s asset=%s\n", s->project.name,
           a->scene.nodes[0].asset);
    return true;
  default:
    return false;
  }
}

bool studio_check_project_reopen(Studio *s, int step, const char *bad_proj) {
  const MtEditorApp *a = &s->app;
  if (step == 0) {
    Media *m = studio_find(s, "assets/red.png");
    if (!s->has_project || SDL_strcmp(s->project.name, "İlk Proje") != 0 ||
        a->scene.count != 1 ||
        SDL_strcmp(a->scene.nodes[0].name, "Birinci") != 0 ||
        SDL_strcmp(a->scene.nodes[0].asset, "assets/red.png") != 0 || !m ||
        m->broken || !m->texture.id)
      return false;
    return !studio_open_project(s, bad_proj);
  }
  if (step == 1)
    return s->has_project && SDL_strcmp(s->project.name, "İlk Proje") == 0 &&
           a->scene.count == 1 &&
           SDL_strcmp(a->scene.nodes[0].name, "Birinci") == 0;
  printf("project_reopen_ok name=%s dir=%s\n", s->project.name, s->project_dir);
  return step == 2;
}
