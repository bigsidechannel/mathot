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

bool studio_check_export_game(Studio *s, int step, char **args) {
  static char ver_path[1280], empty_base[1280], stage_path[1280];
  static void *saved_ver = NULL;
  static size_t saved_ver_len = 0;
  const char *out_dir = args[1];
  if (step == 0) {
    SDL_strlcpy(s->export_out_dir, out_dir, sizeof(s->export_out_dir));
    SDL_snprintf(ver_path, sizeof(ver_path), "%s/VERSION.txt", out_dir);
    SDL_snprintf(empty_base, sizeof(empty_base), "%s.empty_base", out_dir);
    SDL_snprintf(stage_path, sizeof(stage_path), "%s.tmp", out_dir);
    return s->has_project && studio_test_click(s, EXPORT_GAME, 0);
  }
  if (step == 1) {
    char p_player[1280], p_data[1280], p_proj[1280], p_lic[1280],
        p_launch[1280];
#ifdef _WIN32
    SDL_snprintf(p_player, sizeof(p_player), "%s/mathot-player.exe", out_dir);
    SDL_snprintf(p_launch, sizeof(p_launch), "%s/oyna.bat", out_dir);
#else
    SDL_snprintf(p_player, sizeof(p_player), "%s/mathot-player", out_dir);
    SDL_snprintf(p_launch, sizeof(p_launch), "%s/oyna.sh", out_dir);
#endif
    SDL_snprintf(p_data, sizeof(p_data), "%s/editor-data", out_dir);
    SDL_snprintf(p_proj, sizeof(p_proj), "%s/project/project.mtproj", out_dir);
    SDL_snprintf(p_lic, sizeof(p_lic), "%s/LICENSES/third_party.md", out_dir);
    SDL_free(saved_ver);
    saved_ver = SDL_LoadFile(ver_path, &saved_ver_len);
    if (!saved_ver || saved_ver_len == 0 || !SDL_GetPathInfo(p_player, NULL) ||
        !SDL_GetPathInfo(p_data, NULL) || !SDL_GetPathInfo(p_proj, NULL) ||
        !SDL_GetPathInfo(p_lic, NULL) || !SDL_GetPathInfo(p_launch, NULL))
      return false;
    (void)SDL_CreateDirectory(empty_base);
    SDL_strlcpy(s->export_base_override, empty_base,
                sizeof(s->export_base_override));
    return studio_test_click(s, EXPORT_GAME, 0);
  }
  if (step == 2) {
    size_t len = 0;
    void *now = SDL_LoadFile(ver_path, &len);
    const bool preserved = now != NULL && len == saved_ver_len &&
                           SDL_memcmp(now, saved_ver, len) == 0;
    SDL_free(now);
    SDL_free(saved_ver);
    saved_ver = NULL;
    s->export_base_override[0] = '\0';
    (void)SDL_RemovePath(empty_base);
    if (!preserved || SDL_GetPathInfo(stage_path, NULL) ||
        !SDL_strstr(s->app.status, "eksik"))
      return false;
    puts("export_game_ok files=6 guard=preserved");
    fflush(stdout);
    return true;
  }
  return false;
}
