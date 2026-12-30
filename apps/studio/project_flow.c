#include "editor_internal.h"
#include <math.h>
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
    if (SDL_strlcpy(s->edit->export_out_dir, out_dir,
                    sizeof(s->edit->export_out_dir)) >=
        sizeof(s->edit->export_out_dir))
      return false;
    SDL_snprintf(ver_path, sizeof(ver_path), "%s/VERSION.txt", out_dir);
    SDL_snprintf(empty_base, sizeof(empty_base), "%s.empty_base", out_dir);
    SDL_snprintf(stage_path, sizeof(stage_path), "%s.tmp", out_dir);
    /* Package Game artık Inspector'da değil, File ve Tools menülerindedir. */
    if (!s->has_project || studio_test_hit(s, EXPORT_GAME, 0, NULL))
      return false;
    return studio_test_click(s, SHELL_MENU, 1);
  }
  if (step == 1) {
    return s->shell_menu == 1 && studio_test_click(s, EXPORT_GAME, 0);
  }
  if (step == 2) {
    /* Önceki başarılı paketin dosyaları yeni bir hata sonucunu gizlemesin. */
    if (!SDL_strstr(s->app.status, "Standalone game package created.")) {
      fprintf(stderr, "export failed: %s\n", s->app.status);
      return false;
    }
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
    SDL_strlcpy(s->edit->export_base_override, empty_base,
                sizeof(s->edit->export_base_override));
    /* İkinci denemeyi Tools menüsünden tetikle. */
    return studio_test_click(s, SHELL_MENU, 4);
  }
  if (step == 3) {
    return s->shell_menu == 4 && studio_test_click(s, EXPORT_GAME, 0);
  }
  if (step == 4) {
    size_t len = 0;
    void *now = SDL_LoadFile(ver_path, &len);
    const bool preserved = now != NULL && len == saved_ver_len &&
                           SDL_memcmp(now, saved_ver, len) == 0;
    SDL_free(now);
    SDL_free(saved_ver);
    saved_ver = NULL;
    s->edit->export_base_override[0] = '\0';
    (void)SDL_RemovePath(empty_base);
    if (!preserved || SDL_GetPathInfo(stage_path, NULL) ||
        !SDL_strstr(s->app.status, "missing"))
      return false;
    puts("export_game_ok files=6 guard=preserved");
    fflush(stdout);
    return true;
  }
  return false;
}

bool studio_check_tree_search(Studio *s, int step) {
  static uint64_t id_a = 0, id_b = 0;
  if (step == 0) {
    MtEditorNode a = {
        .id = s->app.next_id++,
        .visible = true,
        .transform = {.translation = {-1.0f, 1.0f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(a.name, "Kutu", sizeof(a.name));
    SDL_strlcpy(a.asset, "sprites/crate.png", sizeof(a.asset));
    MtEditorNode b = {
        .id = s->app.next_id++,
        .visible = true,
        .transform = {.translation = {1.5f, 1.0f}, .scale = {1.0f, 1.0f}}};
    SDL_strlcpy(b.name, "Kutu", sizeof(b.name));
    SDL_strlcpy(b.asset, "sprites/crate.png", sizeof(b.asset));
    if (mt_editor_scene_add(&s->app.scene, a) != MT_SUCCESS ||
        mt_editor_scene_add(&s->app.scene, b) != MT_SUCCESS)
      return false;
    id_a = a.id;
    id_b = b.id;
    return studio_test_click(s, TREE_SEARCH, 0);
  }
  if (step == 1) {
    if (!s->searching_tree)
      return false;
    SDL_Event e = {.text = {.type = SDL_EVENT_TEXT_INPUT, .text = "kutu"}};
    return SDL_PushEvent(&e) && studio_test_key(SDLK_RETURN);
  }
  if (step == 2) {
    int select_hits = 0;
    int idx_a = -1, idx_b = -1;
    for (int i = 0; i < s->hit_count; ++i) {
      if (s->edit->hits[i].action == SELECT) {
        ++select_hits;
        if (idx_a < 0)
          idx_a = s->edit->hits[i].index;
        else
          idx_b = s->edit->hits[i].index;
      }
    }
    if (s->searching_tree || select_hits != 2 || idx_a < 0 || idx_b < 0 ||
        s->app.scene.nodes[idx_a].id != id_a ||
        s->app.scene.nodes[idx_b].id != id_b)
      return false;
    return studio_test_click(s, SELECT, idx_a);
  }
  if (step == 3) {
    if (s->app.selected >= s->app.scene.count ||
        s->app.scene.nodes[s->app.selected].id != id_a)
      return false;
    int idx_b = -1;
    for (int i = 0; i < s->hit_count; ++i)
      if (s->edit->hits[i].action == SELECT &&
          s->app.scene.nodes[s->edit->hits[i].index].id == id_b)
        idx_b = s->edit->hits[i].index;
    return idx_b >= 0 && studio_test_click(s, SELECT, idx_b);
  }
  if (step == 4) {
    if (s->app.selected >= s->app.scene.count ||
        s->app.scene.nodes[s->app.selected].id != id_b)
      return false;
    return studio_test_click(s, TREE_SEARCH_CLEAR, 0);
  }
  if (step == 5) {
    if (s->tree_filter[0] != '\0' || s->app.selected >= s->app.scene.count ||
        s->app.scene.nodes[s->app.selected].id != id_b)
      return false;
    printf("tree_search_ok matches=2 ids=%llu,%llu cleared=%zu\n",
           (unsigned long long)id_a, (unsigned long long)id_b,
           s->app.scene.count);
    fflush(stdout);
    return true;
  }
  return false;
}

bool studio_check_multi_scene(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    const char *deletion = SDL_getenv("MATHOT_TEST_SCENE_DELETE");
    if (deletion) {
      static uint64_t hash;
      static MtEditorHistory *history;
      static size_t selected;
      static int scene_count;
      if (step == 0) {
        scene_count = s->edit->project_scene_count;
        hash = studio_edit_hash(s);
        history = s->app.history;
        selected = s->app.selected;
        return s->has_project && s->app.scene.count == 1 && scene_count >= 2 &&
               SDL_strcmp(deletion, s->project_dir) == 0 &&
               studio_test_click(s, SHELL_MENU, 1);
      }
      if (step == 1)
        return studio_test_click(s, SCENE_DELETE, 0);
      const bool deleted = s->edit->project_scene_count == scene_count - 1;
      if (deleted) {
        if (s->app.scene.count != 2 || s->app.selected != 1 ||
            !SDL_strstr(s->scene_path, "/scene2.mtscene") ||
            SDL_strcmp(s->project.main_scene, "scenes/scene2.mtscene"))
          return false;
      } else if (s->edit->project_scene_count != scene_count ||
                 studio_edit_hash(s) != hash || s->app.history != history ||
                 s->app.selected != selected ||
                 !SDL_strstr(s->scene_path, "/main.mtscene") ||
                 SDL_strcmp(s->project.main_scene, "scenes/main.mtscene"))
        return false;
      printf("scene_delete_ok deleted=%d status=%s\n", (int)deleted,
             s->app.status);
      return !studio_dirty(s);
    }
    if (SDL_getenv("MATHOT_TEST_MANY_SCENES")) {
      if (step == 0)
        return s->edit->project_scene_count == 65 &&
               !studio_reserve_scenes(s, SIZE_MAX) &&
               editor_create_project_scene(s);
      if (step == 1 && s->edit->project_scene_count == 66 &&
          SDL_strstr(s->scene_path, "/scene66.mtscene")) {
        puts("multi_scene_growth_ok scenes=66");
        return true;
      }
      return false;
    }
    if (step == 0) {
      if (!s->has_project || s->edit->project_scene_count != 2 ||
          s->app.scene.count != 1 || !SDL_strstr(s->scene_path, "main.mtscene"))
        return false;
      return studio_test_click(s, SCENE_NEXT, 0);
    }
    if (step == 1) {
      if (s->app.scene.count != 2 || s->app.selected != 1 ||
          !SDL_strstr(s->scene_path, "scene2.mtscene") || studio_dirty(s))
        return false;
      puts("multi_scene_reopen_ok scenes=2 s1_nodes=1 s2_nodes=2");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0:
    return studio_new_project(s, args[0], "İki Sahne") &&
           s->edit->project_scene_count == 1 && studio_test_key(SDLK_N);
  case 1:
    return s->app.scene.count == 1 && studio_dirty(s) &&
           studio_test_click(s, SCENE_NEW, 0);
  case 2:
    return s->edit->pending == PENDING_NEW_SCENE &&
           studio_test_click(s, PROMPT_CANCEL, 0);
  case 3:
    return s->edit->pending == PENDING_NONE && studio_dirty(s) &&
           SDL_strstr(s->scene_path, "main.mtscene") != NULL &&
           studio_test_click(s, SCENE_NEW, 0);
  case 4:
    return s->edit->pending == PENDING_NEW_SCENE &&
           studio_test_click(s, PROMPT_SAVE, 0);
  case 5:
    return s->edit->pending == PENDING_NONE && !studio_dirty(s) &&
           s->edit->project_scene_count == 2 && s->app.scene.count == 0 &&
           SDL_strstr(s->scene_path, "scene2.mtscene") != NULL &&
           studio_test_key(SDLK_N) && studio_test_key(SDLK_N) &&
           studio_test_key(SDLK_S);
  case 6:
    return !studio_dirty(s) && s->app.scene.count == 2 &&
           studio_test_click(s, SCENE_NEXT, 0);
  case 7:
    if (studio_dirty(s) || s->app.scene.count != 1 ||
        !SDL_strstr(s->scene_path, "main.mtscene"))
      return false;
    return studio_test_click(s, FILTER, 6);
  case 8:
    return s->filter == 6 && studio_test_click(s, RULE_ADD_TIMER_SCENE, 0);
  case 9:
    if (s->studio_rule_count != 1 ||
        SDL_strcmp(s->studio_rules[0].payload, "restart") != 0)
      return false;
    return studio_test_click(s, RULE_NEXT_SCENE, 0) &&
           studio_test_click(s, RULE_NEXT_SCENE, 0);
  case 10:
    if (SDL_strcmp(s->studio_rules[0].payload, "scenes/scene2.mtscene") != 0)
      return false;
    return studio_test_click(s, RULE_UNDO, 0);
  case 11:
    if (SDL_strcmp(s->studio_rules[0].payload, "scenes/main.mtscene") != 0)
      return false;
    return studio_test_click(s, RULE_NEXT_SCENE, 0) &&
           studio_test_key(SDLK_SPACE);
  case 12:
    if (!s->app.playing || s->app.preview.runtime.count != 1)
      return false;
    mt_editor_preview_pause(&s->app.preview);
    for (int k = 0; k < 15; ++k)
      studio_step_rules(s, UINT64_C(16666667), 0, 0);
    if (s->rule_scene_switches != 1 ||
        SDL_strcmp(s->switched_scene, "scenes/scene2.mtscene") != 0 ||
        s->app.preview.runtime.count != 2 || s->app.scene.count != 1)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 13:
    if (s->app.playing || s->runtime_scene_switched ||
        s->app.scene.count != 1 || s->studio_rule_count != 1 ||
        SDL_strcmp(s->studio_rules[0].payload, "scenes/scene2.mtscene") != 0)
      return false;
    return studio_test_key(SDLK_S);
  case 14:
    if (studio_dirty(s) || s->app.scene.count != 1)
      return false;
    return studio_test_click(s, SCENE_NEXT, 0);
  case 15:
    if (studio_dirty(s) || s->app.scene.count != 2 ||
        !SDL_strstr(s->scene_path, "scene2.mtscene"))
      return false;
    return studio_test_key(SDLK_N);
  case 16:
    return studio_dirty(s) && s->app.scene.count == 3 &&
           studio_test_click(s, SHELL_MENU, 1);
  case 17:
    return studio_test_click(s, SCENE_DELETE, 0);
  case 18:
    return s->edit->pending == PENDING_DELETE_SCENE &&
           studio_test_click(s, PROMPT_CANCEL, 0);
  case 19:
    if (s->edit->pending != PENDING_NONE || !studio_dirty(s) ||
        s->app.scene.count != 3 || s->edit->project_scene_count != 2 ||
        !SDL_strstr(s->scene_path, "scene2.mtscene"))
      return false;
    puts("multi_scene_ok scenes=2 s1_nodes=1 s2_nodes=2 switch=scene2");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_asset_search(Studio *s, int step, char **args) {
  switch (step) {
  case 0: {
    if (!studio_new_project(s, args[0], "Varlık Arama"))
      return false;
    char da[1280], db[1280], fa[1280], fb[1280];
    if (SDL_snprintf(da, sizeof(da), "%s/assets/a", args[0]) >=
            (int)sizeof(da) ||
        SDL_snprintf(db, sizeof(db), "%s/assets/b", args[0]) >=
            (int)sizeof(db) ||
        SDL_snprintf(fa, sizeof(fa), "%s/hero.png", da) >= (int)sizeof(fa) ||
        SDL_snprintf(fb, sizeof(fb), "%s/hero.png", db) >= (int)sizeof(fb))
      return false;
    if (!SDL_CreateDirectory(da) || !SDL_CreateDirectory(db) ||
        !SDL_CopyFile(args[1], fa) || !SDL_CopyFile(args[1], fb))
      return false;
    studio_reload_assets(s);
    return true;
  }
  case 1: {
    const Media *ma = studio_find(s, "assets/a/hero.png");
    const Media *mb = studio_find(s, "assets/b/hero.png");
    if (!ma || !mb || SDL_strcmp(ma->name, "hero") != 0 ||
        SDL_strcmp(mb->name, "hero") != 0)
      return false;
    return studio_test_edit(s, ASSET_SEARCH, 0, "hero");
  }
  case 2: {
    if (s->searching_assets || SDL_strcmp(s->asset_filter, "hero") != 0)
      return false;
    int asset_hits = 0;
    bool has_a = false, has_b = false;
    for (int i = 0; i < s->hit_count; ++i) {
      if (s->edit->hits[i].action == ASSET) {
        ++asset_hits;
        const Media *m = &s->media[s->edit->hits[i].index];
        if (SDL_strcmp(m->path, "assets/a/hero.png") == 0)
          has_a = true;
        if (SDL_strcmp(m->path, "assets/b/hero.png") == 0)
          has_b = true;
      }
    }
    if (asset_hits != 2 || !has_a || !has_b)
      return false;
    return studio_test_click(s, ASSET_SEARCH_CLEAR, 0);
  }
  case 3: {
    if (s->asset_filter[0] != '\0')
      return false;
    int asset_hits = 0;
    for (int i = 0; i < s->hit_count; ++i)
      if (s->edit->hits[i].action == ASSET)
        ++asset_hits;
    if (asset_hits < 6)
      return false;
    puts("asset_search_ok matches=2 dup=relative cleared=1");
    fflush(stdout);
    return true;
  }
  default:
    return false;
  }
}

bool studio_check_duplicate(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 2 ||
          s->app.scene.nodes[0].id == s->app.scene.nodes[1].id ||
          SDL_strcmp(s->app.scene.nodes[0].asset,
                     s->app.scene.nodes[1].asset) != 0 ||
          !SDL_strstr(s->app.scene.nodes[1].name, "Copy"))
        return false;
      puts("duplicate_reopen_ok nodes=2 unique_id=1 asset_match=1");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0:
    return studio_new_project(s, args[0], "Cogalt") && studio_test_key(SDLK_N);
  case 1:
    if (s->app.scene.count != 1)
      return false;
    return studio_test_click(s, DUPLICATE_NODE, 0);
  case 2: {
    if (s->app.scene.count != 2 || s->app.selected != 1 || !studio_dirty(s))
      return false;
    const MtEditorNode *a = &s->app.scene.nodes[0];
    const MtEditorNode *b = &s->app.scene.nodes[1];
    if (a->id == b->id || SDL_strcmp(a->asset, b->asset) != 0 ||
        fabsf((b->transform.translation.x - a->transform.translation.x) -
              0.35f) > 0.01f ||
        !SDL_strstr(b->name, "Copy"))
      return false;
    return studio_test_key(SDLK_Z);
  }
  case 3:
    if (s->app.scene.count != 1)
      return false;
    return studio_test_key(SDLK_Y);
  case 4:
    if (s->app.scene.count != 2)
      return false;
    return studio_test_key(SDLK_S);
  case 5:
    if (studio_dirty(s) || s->app.scene.count != 2)
      return false;
    puts("duplicate_ok nodes=2 unique_id=1 undo=1 redo=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

static bool send_mod_key(SDL_Keycode code, SDL_Keymod mod) {
  SDL_Event ev = {.key = {.type = SDL_EVENT_KEY_DOWN, .key = code, .mod = mod}};
  return SDL_PushEvent(&ev);
}

bool studio_check_reorder(Studio *s, int step, char **args, bool reload) {
  static uint64_t id_first = 0, id_second = 0;
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 2 ||
          s->app.scene.nodes[0].id <= s->app.scene.nodes[1].id)
        return false;
      puts("reorder_reopen_ok nodes=2 swapped=1");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0:
    return studio_new_project(s, args[0], "Sirala") &&
           studio_test_key(SDLK_N) && studio_test_key(SDLK_N);
  case 1:
    if (s->app.scene.count != 2 || s->app.selected != 1)
      return false;
    id_first = s->app.scene.nodes[0].id;
    id_second = s->app.scene.nodes[1].id;
    return send_mod_key(SDLK_UP, SDL_KMOD_ALT);
  case 2:
    if (s->app.selected != 0 || s->app.scene.nodes[0].id != id_second ||
        s->app.scene.nodes[1].id != id_first)
      return false;
    return studio_test_key(SDLK_Z);
  case 3:
    if (s->app.scene.nodes[0].id != id_first ||
        s->app.scene.nodes[1].id != id_second)
      return false;
    return studio_test_key(SDLK_Y);
  case 4:
    if (s->app.scene.nodes[0].id != id_second ||
        s->app.scene.nodes[1].id != id_first)
      return false;
    return studio_test_key(SDLK_S);
  case 5:
    if (studio_dirty(s) || s->app.scene.nodes[0].id != id_second)
      return false;
    puts("reorder_ok nodes=2 swapped=1 undo=1 redo=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_quick_keys(Studio *s, int step, char **args, bool reload) {
  const float rad15 = 15.0f * (3.14159265f / 180.0f);
  if (reload) {
    switch (step) {
    case 0:
      if (s->app.scene.count != 1 || s->app.scene.nodes[0].visible ||
          fabsf(s->app.scene.nodes[0].transform.radians) > 0.01f ||
          fabsf(s->app.scene.nodes[0].transform.scale.x - 1.0f) > 0.01f ||
          fabsf(s->app.scene.nodes[0].transform.scale.y - 1.0f) > 0.01f ||
          studio_dirty(s))
        return false;
      /* Gizli nesne otomatik seçilmez. Ağaçtan seçip odakla. */
      return s->app.selected == SIZE_MAX && studio_test_click(s, SELECT, 0) &&
             send_mod_key(SDLK_F, SDL_KMOD_SHIFT);
    case 1:
      if (s->app.selected != 0 || studio_dirty(s) ||
          fabsf(s->app.camera.position.x - 5.5f) > 0.05f ||
          fabsf(s->app.camera.position.y + 3.25f) > 0.05f)
        return false;
      return studio_test_key(SDLK_SPACE) && studio_test_key(SDLK_F) &&
             send_mod_key(SDLK_F, SDL_KMOD_SHIFT);
    case 2:
      if (!s->app.playing || fabsf(s->app.camera.position.x - 5.5f) > 0.05f ||
          fabsf(s->app.camera.position.y + 3.25f) > 0.05f)
        return false;
      return studio_test_key(SDLK_SPACE) && studio_test_key(SDLK_F);
    case 3:
      if (s->app.playing || studio_dirty(s) ||
          fabsf(s->app.camera.position.x) > 0.01f ||
          fabsf(s->app.camera.position.y) > 0.01f)
        return false;
      puts("quick_keys_reopen_ok visible=0 deg=0 scale=1.0 focus=1");
      fflush(stdout);
      return true;
    default:
      return false;
    }
  }
  switch (step) {
  case 0:
    return studio_new_project(s, args[0], "Kisayol") && studio_test_key(SDLK_N);
  case 1:
    if (s->app.scene.count != 1 || !s->app.scene.nodes[0].visible)
      return false;
    return studio_test_key(SDLK_H);
  case 2:
    if (s->app.scene.nodes[0].visible)
      return false;
    return studio_test_key(SDLK_Z);
  case 3:
    if (!s->app.scene.nodes[0].visible)
      return false;
    return studio_test_key(SDLK_Y);
  case 4:
    if (s->app.scene.nodes[0].visible)
      return false;
    return send_mod_key(SDLK_R, SDL_KMOD_CTRL);
  case 5:
    if (fabsf(s->app.scene.nodes[0].transform.radians - rad15) > 0.01f)
      return false;
    return send_mod_key(SDLK_R, SDL_KMOD_SHIFT) &&
           send_mod_key(SDLK_R, SDL_KMOD_SHIFT);
  case 6:
    if (fabsf(s->app.scene.nodes[0].transform.radians + rad15) > 0.01f)
      return false;
    s->app.scene.nodes[0].transform.scale = (MtVec2){2.0f, 0.5f};
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
    return studio_test_key(SDLK_0);
  case 7:
    if (fabsf(s->app.scene.nodes[0].transform.radians) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.scale.x - 1.0f) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.scale.y - 1.0f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Z);
  case 8:
    if (fabsf(s->app.scene.nodes[0].transform.radians + rad15) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.scale.x - 2.0f) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.scale.y - 0.5f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Y);
  case 9:
    if (fabsf(s->app.scene.nodes[0].transform.radians) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.scale.x - 1.0f) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.scale.y - 1.0f) > 0.01f)
      return false;
    s->app.scene.nodes[0].transform.translation = (MtVec2){5.5f, -3.25f};
    return studio_test_key(SDLK_S);
  case 10:
    if (studio_dirty(s) || s->app.scene.nodes[0].visible ||
        fabsf(s->app.scene.nodes[0].transform.radians) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.scale.x - 1.0f) > 0.01f)
      return false;
    puts("quick_keys_ok visible=0 deg=0 scale=1.0 undo=1 redo=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_rebind(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 1 ||
          SDL_strcmp(s->app.scene.nodes[0].asset, "assets/red.png") != 0)
        return false;
      puts("rebind_reopen_ok asset=assets/red.png");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0:
    if (!studio_new_project(s, args[0], "YenidenBagla"))
      return false;
    studio_import(s, args[1]);
    return studio_test_key(SDLK_N);
  case 1:
    if (s->app.scene.count != 1 || !studio_find(s, "assets/red.png"))
      return false;
    SDL_strlcpy(s->app.scene.nodes[0].asset, "assets/kayip.png",
                sizeof(s->app.scene.nodes[0].asset));
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
    return true;
  case 2:
    if (!s->non_color_error_drawn)
      return false;
    return studio_test_click(s, REBIND_ASSET, 0);
  case 3:
    if (SDL_strcmp(s->app.scene.nodes[0].asset, "assets/red.png") != 0 ||
        !studio_dirty(s))
      return false;
    return studio_test_key(SDLK_Z);
  case 4:
    if (SDL_strcmp(s->app.scene.nodes[0].asset, "assets/kayip.png") != 0)
      return false;
    return studio_test_key(SDLK_Y);
  case 5:
    if (SDL_strcmp(s->app.scene.nodes[0].asset, "assets/red.png") != 0)
      return false;
    return studio_test_key(SDLK_S);
  case 6:
    if (studio_dirty(s) ||
        SDL_strcmp(s->app.scene.nodes[0].asset, "assets/red.png") != 0)
      return false;
    puts("rebind_ok asset=assets/red.png undo=1 redo=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_multi_ops(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 2 ||
          SDL_strcmp(s->app.scene.nodes[0].name, "Kilitli") != 0 ||
          s->app.scene.nodes[0].parent_id != 0 ||
          fabsf(s->app.scene.nodes[0].transform.translation.x - 2.0f) > 0.01f ||
          SDL_strcmp(s->app.scene.nodes[1].name, "Gizli") != 0 ||
          s->app.scene.nodes[1].visible)
        return false;
      puts("multi_ops_reopen_ok count=2");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0: {
    if (!studio_new_project(s, args[0], "CokluIslem"))
      return false;
    s->app.grid_snap = false;
    MtEditorNode nodes[4] = {
        {.id = 1,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {0.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 2,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {1.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 3,
         .parent_id = 1,
         .visible = true,
         .transform = {.translation = {2.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 4,
         .parent_id = 0,
         .visible = false,
         .transform = {.translation = {3.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
    };
    const char *names[4] = {"A", "B", "Kilitli", "Gizli"};
    for (int i = 0; i < 4; ++i) {
      SDL_strlcpy(nodes[i].name, names[i], sizeof(nodes[i].name));
      SDL_strlcpy(nodes[i].asset, "sprites/player.png", sizeof(nodes[i].asset));
      if (mt_editor_scene_add(&s->app.scene, nodes[i]) != MT_SUCCESS)
        return false;
    }
    s->app.next_id = 5;
    s->app.selected = 0;
    studio_set_locked(s, 3, true);
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0U) != MT_SUCCESS)
      return false;
    return send_mod_key(SDLK_A, SDL_KMOD_CTRL);
  }
  case 1:
    if (s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2) || studio_is_selected(s, 3) ||
        studio_is_selected(s, 4))
      return false;
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 2:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.25f) > 0.01f ||
        fabsf(s->app.scene.nodes[2].transform.translation.x - 2.0f) > 0.01f ||
        fabsf(s->app.scene.nodes[3].transform.translation.x - 3.0f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Z);
  case 3:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.0f) > 0.01f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Y);
  case 4:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.25f) > 0.01f)
      return false;
    SDL_SetModState(SDL_KMOD_SHIFT);
    return studio_test_click(s, SELECT, 1);
  case 5:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->multi_sel_count != 1 || !studio_is_selected(s, 1) ||
        studio_is_selected(s, 2))
      return false;
    SDL_SetModState(SDL_KMOD_SHIFT);
    return studio_test_click(s, SELECT, 1);
  case 6:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2))
      return false;
    return studio_test_key(SDLK_H);
  case 7:
    if (s->app.scene.nodes[0].visible || s->app.scene.nodes[1].visible ||
        !s->app.scene.nodes[2].visible)
      return false;
    return studio_test_key(SDLK_Z);
  case 8:
    if (!s->app.scene.nodes[0].visible || !s->app.scene.nodes[1].visible)
      return false;
    return send_mod_key(SDLK_L, SDL_KMOD_CTRL);
  case 9:
    if (!studio_is_locked(s, 1) || !studio_is_locked(s, 2) ||
        s->multi_sel_count != 0)
      return false;
    studio_set_locked(s, 1, false);
    studio_set_locked(s, 2, false);
    return send_mod_key(SDLK_A, SDL_KMOD_CTRL);
  case 10:
    if (s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2))
      return false;
    return studio_test_key(SDLK_SPACE) && studio_test_key(SDLK_DELETE);
  case 11:
    if (!s->app.playing || s->app.scene.count != 4)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 12:
    if (s->app.playing || s->app.scene.count != 4 || s->multi_sel_count != 2)
      return false;
    return studio_test_key(SDLK_DELETE);
  case 13:
    if (s->app.scene.count != 2 || s->app.scene.nodes[0].id != 3 ||
        s->app.scene.nodes[0].parent_id != 0 || s->app.scene.nodes[1].id != 4)
      return false;
    return studio_test_key(SDLK_Z);
  case 14:
    if (s->app.scene.count != 4 || s->app.scene.nodes[2].parent_id != 1 ||
        fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Y) && studio_test_key(SDLK_S);
  case 15:
    if (studio_dirty(s) || s->app.scene.count != 2 ||
        s->app.scene.nodes[0].id != 3 || s->app.scene.nodes[0].parent_id != 0)
      return false;
    puts("multi_ops_ok sel=2 move=1 hide=2 lock=2 play_guard=1 del=2 undo=1 "
         "redo=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_marquee_align(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 4)
        return false;
      const MtEditorNode *n = s->app.scene.nodes;
      if (fabsf(n[0].transform.translation.x - n[1].transform.translation.x) >
              0.02f ||
          fabsf(n[0].transform.translation.y - n[1].transform.translation.y) >
              0.02f ||
          fabsf(n[2].transform.translation.x - 2.5f) > 0.02f)
        return false;
      puts("marquee_align_reopen_ok aligned=1 locked_intact=1");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0: {
    if (!studio_new_project(s, args[0], "KutuHizala"))
      return false;
    s->app.grid_snap = false;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    s->app.camera.zoom = 100.0f;
    MtEditorNode nodes[4] = {
        {.id = 1,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {-1.0f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 2,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {0.5f, 1.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 3,
         .parent_id = 0,
         .visible = true,
         .transform = {.translation = {2.5f, 0.0f}, .scale = {1.0f, 1.0f}}},
        {.id = 4,
         .parent_id = 0,
         .visible = false,
         .transform = {.translation = {0.0f, 0.5f}, .scale = {1.0f, 1.0f}}},
    };
    const char *names[4] = {"A", "B", "Kilitli", "Gizli"};
    for (int i = 0; i < 4; ++i) {
      SDL_strlcpy(nodes[i].name, names[i], sizeof(nodes[i].name));
      SDL_strlcpy(nodes[i].asset, "sprites/player.png", sizeof(nodes[i].asset));
      if (mt_editor_scene_add(&s->app.scene, nodes[i]) != MT_SUCCESS)
        return false;
    }
    s->app.next_id = 5;
    s->app.selected = SIZE_MAX;
    studio_set_locked(s, 3, true);
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0U) != MT_SUCCESS)
      return false;
    MtVec2 p0 = {0}, p1 = {0};
    if (!studio_test_world_point(s, (MtVec2){-2.0f, 2.0f}, &p0) ||
        !studio_test_world_point(s, (MtVec2){3.0f, -1.0f}, &p1))
      return false;
    return studio_test_drag(p0, p1, SDL_BUTTON_LEFT);
  }
  case 1: {
    if (s->multi_sel_count != 2 || !studio_is_selected(s, 1) ||
        !studio_is_selected(s, 2) || studio_is_selected(s, 3) ||
        studio_is_selected(s, 4))
      return false;
    MtVec2 a0 = {0}, a1 = {0};
    if (!studio_test_world_point(s, (MtVec2){-1.0f, 0.0f}, &a0) ||
        !studio_test_world_point(s, (MtVec2){-0.5f, 0.0f}, &a1))
      return false;
    return studio_test_drag(a0, a1, SDL_BUTTON_LEFT);
  }
  case 2:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[2].transform.translation.x - 2.5f) > 0.02f)
      return false;
    return studio_test_key(SDLK_Z);
  case 3:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 1.0f) > 0.02f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 0.5f) > 0.02f)
      return false;
    return studio_test_key(SDLK_Y);
  case 4:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_R, SDL_KMOD_ALT);
  case 5:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 1.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[2].transform.translation.x - 2.5f) > 0.02f)
      return false;
    return studio_test_key(SDLK_Z);
  case 6:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_H, SDL_KMOD_ALT);
  case 7:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 0.25f) > 0.05f)
      return false;
    return studio_test_key(SDLK_Z);
  case 8:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x + 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.x - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_B, SDL_KMOD_ALT);
  case 9:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 0.0f) > 0.05f)
      return false;
    return studio_test_key(SDLK_Z);
  case 10:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_V, SDL_KMOD_ALT);
  case 11:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.5f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 0.5f) > 0.05f)
      return false;
    return studio_test_key(SDLK_Z);
  case 12:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 1.0f) > 0.05f)
      return false;
    return send_mod_key(SDLK_L, SDL_KMOD_ALT);
  case 13:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x -
              s->app.scene.nodes[1].transform.translation.x) > 0.02f)
      return false;
    return send_mod_key(SDLK_T, SDL_KMOD_ALT);
  case 14:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y -
              s->app.scene.nodes[1].transform.translation.y) > 0.02f)
      return false;
    return studio_test_key(SDLK_Z);
  case 15:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y - 0.0f) > 0.05f ||
        fabsf(s->app.scene.nodes[1].transform.translation.y - 1.0f) > 0.05f)
      return false;
    return studio_test_key(SDLK_Y);
  case 16:
    if (fabsf(s->app.scene.nodes[0].transform.translation.y -
              s->app.scene.nodes[1].transform.translation.y) > 0.02f)
      return false;
    return studio_test_key(SDLK_S);
  case 17:
    if (studio_dirty(s))
      return false;
    puts("marquee_align_ok box=2 drag=2 align_l=1 align_t=1 align_r=1 "
         "align_b=1 align_h=1 align_v=1 undo=1 redo=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_lock_node(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    if (step == 0) {
      if (s->app.scene.count != 1 || studio_dirty(s) ||
          !studio_is_locked(s, s->app.scene.nodes[0].id))
        return false;
      s->app.selected = 0;
      return studio_test_key(SDLK_DELETE) &&
             send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT) &&
             send_mod_key(SDLK_R, SDL_KMOD_CTRL);
    }
    if (step == 1) {
      if (s->app.scene.count != 1 ||
          !studio_is_locked(s, s->app.scene.nodes[0].id) ||
          fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) >
              0.01f ||
          fabsf(s->app.scene.nodes[0].transform.radians) > 0.01f)
        return false;
      puts("lock_node_reopen_ok locked=1 guard=1");
      fflush(stdout);
      return true;
    }
    return false;
  }
  switch (step) {
  case 0:
    if (!studio_new_project(s, args[0], "Kilit"))
      return false;
    s->app.grid_snap = false;
    return studio_test_key(SDLK_N);
  case 1:
    if (s->app.scene.count != 1)
      return false;
    return studio_test_key(SDLK_S);
  case 2:
    if (studio_dirty(s))
      return false;
    return studio_test_click(s, LOCK_NODE, 0);
  case 3:
    if (!studio_is_locked(s, s->app.scene.nodes[0].id) || !studio_dirty(s))
      return false;
    return studio_test_key(SDLK_DELETE) &&
           send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT) &&
           send_mod_key(SDLK_R, SDL_KMOD_CTRL) && studio_test_key(SDLK_0);
  case 4:
    if (s->app.scene.count != 1 ||
        fabsf(s->app.scene.nodes[0].transform.translation.x) > 0.01f ||
        fabsf(s->app.scene.nodes[0].transform.radians) > 0.01f)
      return false;
    return studio_test_key(SDLK_SPACE) && send_mod_key(SDLK_L, SDL_KMOD_CTRL);
  case 5:
    if (!s->app.playing || !studio_is_locked(s, s->app.scene.nodes[0].id))
      return false;
    return studio_test_key(SDLK_SPACE);
  case 6:
    if (s->app.playing || !studio_is_locked(s, s->app.scene.nodes[0].id))
      return false;
    return send_mod_key(SDLK_L, SDL_KMOD_CTRL);
  case 7:
    if (studio_is_locked(s, s->app.scene.nodes[0].id) || studio_dirty(s))
      return false;
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 8:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f)
      return false;
    return send_mod_key(SDLK_L, SDL_KMOD_CTRL);
  case 9: {
    if (!studio_is_locked(s, s->app.scene.nodes[0].id) || !studio_dirty(s))
      return false;
    char ldir[1100];
    SDL_snprintf(ldir, sizeof(ldir), "%s.layers", s->scene_path);
    if (!SDL_CreateDirectory(ldir))
      return false;
    return studio_test_key(SDLK_S);
  }
  case 10: {
    if (!studio_dirty(s))
      return false;
    char ldir[1100];
    SDL_snprintf(ldir, sizeof(ldir), "%s.layers", s->scene_path);
    if (!SDL_RemovePath(ldir))
      return false;
    return studio_test_key(SDLK_S);
  }
  case 11:
    if (studio_dirty(s) || !studio_is_locked(s, s->app.scene.nodes[0].id))
      return false;
    puts("lock_node_ok locked=1 guard_del=1 guard_move=1 guard_rot=1 "
         "play_guard=1 unlocked_move=1 dirty=1 atomic=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_perf_hud(Studio *s, int step) {
  switch (step) {
  case 0:
    if (s->show_perf_hud || s->perf_hud_drawn)
      return false;
    return studio_test_key(SDLK_F1);
  case 1:
    if (!s->show_perf_hud || !s->perf_hud_drawn || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_SPACE);
  case 2:
    if (!s->app.playing || !s->show_perf_hud || !s->perf_hud_drawn)
      return false;
    return studio_test_key(SDLK_F1);
  case 3:
    if (!s->app.playing || s->show_perf_hud || s->perf_hud_drawn)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 4:
    if (s->app.playing || s->show_perf_hud || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_F1);
  case 5:
    if (!s->show_perf_hud || !s->perf_hud_drawn || studio_dirty(s))
      return false;
    puts("perf_hud_ok toggle=1 play=1 clean=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_rule_trace_ui(Studio *s, int step) {
  static float off_x = 0.0f;
  static int64_t off_score = 0;
  static uint64_t hash_before = 0;
  static uint64_t step_before = 0;
  switch (step) {
  case 0:
    if (s->rule_trace_enabled || s->rule_trace_drawn || s->app.scene.count < 1)
      return false;
    s->studio_rule_count = 2;
    s->studio_rules[0] = (StudioRule){.trigger = SR_TRIG_INPUT,
                                      .effect = SR_ACT_MOVE,
                                      .source_id = s->app.scene.nodes[0].id,
                                      .speed = 4.0f};
    s->studio_rules[1] = (StudioRule){.trigger = SR_TRIG_TIMER,
                                      .effect = SR_ACT_ADD_SCORE,
                                      .interval_ms = 50};
    hash_before = studio_edit_hash(s);
    return studio_test_key(SDLK_F4);
  case 1:
    if (!s->rule_trace_enabled || !s->rule_trace_drawn ||
        studio_edit_hash(s) != hash_before)
      return false;
    return studio_test_key(SDLK_F4);
  case 2:
    if (s->rule_trace_enabled || s->rule_trace_drawn)
      return false;
    return studio_test_key(SDLK_SPACE) && studio_test_key(SDLK_P);
  case 3:
    if (!s->app.playing || s->app.preview.mode != MT_PREVIEW_PAUSED)
      return false;
    for (int k = 0; k < 4; ++k) {
      if (!studio_project_step(s, STUDIO_TICK_NS, 1, 0))
        return false;
    }
    off_x = s->app.preview.runtime.nodes[0].transform.translation.x;
    off_score = s->app.preview_score;
    if (off_score != 10 || s->rule_trace_total != 0)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 4:
    if (s->app.playing)
      return false;
    return studio_test_key(SDLK_F4) && studio_test_key(SDLK_SPACE) &&
           studio_test_key(SDLK_P);
  case 5: {
    if (!s->app.playing || !s->rule_trace_enabled || !s->rule_trace_drawn)
      return false;
    for (int k = 0; k < 4; ++k) {
      if (!studio_project_step(s, STUDIO_TICK_NS, 1, 0))
        return false;
    }
    const float on_x = s->app.preview.runtime.nodes[0].transform.translation.x;
    if (fabsf(on_x - off_x) > 1e-6f || s->app.preview_score != off_score)
      return false;
    bool has_move = false, has_score = false;
    for (int i = 0; i < s->rule_trace_count; ++i) {
      if (SDL_strstr(s->rule_trace[i].text, "#1 x:"))
        has_move = true;
      if (SDL_strstr(s->rule_trace[i].text, "#2 score:0->10"))
        has_score = true;
    }
    if (!has_move || !has_score)
      return false;
    step_before = s->rule_trace_step;
    return studio_test_key(SDLK_PERIOD);
  }
  case 6:
    if (s->rule_trace_step != step_before + 1)
      return false;
    return studio_test_key(SDLK_SPACE) && studio_test_key(SDLK_F4);
  case 7:
    if (s->app.playing || s->rule_trace_enabled || s->rule_trace_drawn ||
        studio_edit_hash(s) != hash_before)
      return false;
    puts("rule_trace_ui_ok parity=1 move=1 score=1 step=1 clean=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_prefab_ui(Studio *s, int step, char **args, bool reload) {
  if (reload) {
    switch (step) {
    case 0:
      if (s->app.scene.count != 3 || s->prefab_ref_count != 2 ||
          fabsf(s->app.scene.nodes[1].transform.scale.x - 1.8f) > 0.02f ||
          fabsf(s->app.scene.nodes[1].transform.scale.y - 1.2f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f ||
          (s->prefab_refs[1].override_mask & PREFAB_OVR_SCALE) == 0)
        return false;
      s->app.selected = 0;
      s->app.scene.nodes[0].transform.scale = (MtVec2){2.4f, 1.6f};
      return studio_test_click(s, PREFAB_SAVE, 0);
    case 1:
      return studio_test_click(s, PREFAB_SYNC, 0);
    case 2:
      if (fabsf(s->app.scene.nodes[1].transform.scale.x - 2.4f) > 0.02f ||
          fabsf(s->app.scene.nodes[1].transform.scale.y - 1.6f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      return studio_test_key(SDLK_Z);
    case 3:
      if (fabsf(s->app.scene.nodes[1].transform.scale.x - 1.8f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      return studio_test_key(SDLK_Y);
    case 4:
      if (fabsf(s->app.scene.nodes[1].transform.scale.x - 2.4f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      s->app.selected = 2;
      return true;
    case 5:
      return studio_test_click(s, PREFAB_RESET, 0);
    case 6:
      if (fabsf(s->app.scene.nodes[2].transform.scale.x - 2.4f) > 0.02f ||
          fabsf(s->app.scene.nodes[2].transform.scale.y - 1.6f) > 0.02f ||
          s->prefab_refs[1].override_mask != 0)
        return false;
      return studio_test_key(SDLK_Z);
    case 7:
      if (fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      return studio_test_click(s, PREFAB_DETACH, 0);
    case 8:
      if (s->prefab_ref_count != 1 || !studio_dirty(s))
        return false;
      return studio_test_click(s, PREFAB_SYNC, 0) && studio_test_key(SDLK_S);
    case 9:
      if (studio_dirty(s) ||
          fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f)
        return false;
      return studio_test_click(s, SCENE_NEXT, 0);
    case 10:
      if (s->app.scene.count != 1 || s->prefab_ref_count != 1 ||
          fabsf(s->app.scene.nodes[0].transform.scale.x - 1.8f) > 0.02f)
        return false;
      return studio_test_click(s, PREFAB_SYNC, 0);
    case 11: {
      if (fabsf(s->app.scene.nodes[0].transform.scale.x - 2.4f) > 0.02f ||
          fabsf(s->app.scene.nodes[0].transform.scale.y - 1.6f) > 0.02f)
        return false;
      char full[1200];
      if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir,
                       s->prefab_refs[0].prefab_path) >= (int)sizeof(full) ||
          !SDL_RemovePath(full))
        return false;
      s->app.selected = SIZE_MAX;
      return studio_test_click(s, PREFAB_SYNC, 0);
    }
    case 12:
      if (s->filter != 3 || s->edit->diag_count <= 0 ||
          s->edit->diags[s->edit->diag_count - 1].node_id !=
              s->app.scene.nodes[0].id ||
          SDL_strstr(s->edit->diags[s->edit->diag_count - 1].message,
                     "Broken prefab:") == NULL)
        return false;
      return studio_test_click(s, DIAG_JUMP, s->edit->diag_count - 1);
    case 13:
      if (s->app.selected != 0)
        return false;
      puts("prefab_ui_reopen_ok count=3 refs=1 synced=2.40 kept=1.00 undo=1 "
           "redo=1 reset=2.40 detach=1 s2_sync=2.40 broken_jump=1");
      fflush(stdout);
      return true;
    default:
      return false;
    }
  }
  switch (step) {
  case 0:
    if (!studio_new_project(s, args[0], "PrefabUI"))
      return false;
    return studio_test_key(SDLK_N);
  case 1:
    if (s->app.scene.count != 1)
      return false;
    s->app.scene.nodes[0].transform.scale = (MtVec2){1.8f, 1.2f};
    (void)mt_editor_history_push(s->app.history, &s->app.scene, 0U);
    return studio_test_click(s, PREFAB_SAVE, 0);
  case 2:
    if (!s->edit->last_prefab_path[0])
      return false;
    return studio_test_click(s, PREFAB_PLACE, 0);
  case 3:
    if (s->app.scene.count != 2 || s->prefab_ref_count != 1)
      return false;
    return studio_test_click(s, PREFAB_PLACE, 0);
  case 4:
    if (s->app.scene.count != 3 || s->prefab_ref_count != 2 ||
        fabsf(s->app.scene.nodes[1].transform.scale.x - 1.8f) > 0.02f ||
        fabsf(s->app.scene.nodes[2].transform.scale.x - 1.8f) > 0.02f)
      return false;
    return studio_test_key(SDLK_Z);
  case 5:
    if (s->app.scene.count != 2)
      return false;
    return studio_test_key(SDLK_Y);
  case 6:
    if (s->app.scene.count != 3)
      return false;
    s->app.selected = 2;
    return studio_test_key(SDLK_0);
  case 7:
    if (fabsf(s->app.scene.nodes[2].transform.scale.x - 1.0f) > 0.02f ||
        (s->prefab_refs[1].override_mask & PREFAB_OVR_SCALE) == 0)
      return false;
    return studio_test_key(SDLK_SPACE) &&
           send_mod_key(SDLK_P, SDL_KMOD_CTRL | SDL_KMOD_SHIFT) &&
           send_mod_key(SDLK_U, SDL_KMOD_CTRL | SDL_KMOD_SHIFT);
  case 8:
    if (!s->app.playing || s->app.scene.count != 3)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 9: {
    if (s->app.playing)
      return false;
    /* .prefabs yazımını dizinle engelle -> atomik geri alma doğrulanır */
    char block[1120];
    if (SDL_snprintf(block, sizeof(block), "%s.prefabs", s->scene_path) >=
            (int)sizeof(block) ||
        !SDL_CreateDirectory(block))
      return false;
    return studio_test_key(SDLK_S);
  }
  case 10: {
    if (!studio_dirty(s))
      return false;
    MtEditorScene disk = {0};
    mt_editor_scene_init(&disk);
    const bool intact =
        mt_editor_scene_load(s->scene_path, &disk) == MT_SUCCESS &&
        disk.count == 0;
    mt_editor_scene_free(&disk);
    if (!intact)
      return false;
    char block[1120];
    if (SDL_snprintf(block, sizeof(block), "%s.prefabs", s->scene_path) >=
            (int)sizeof(block) ||
        !SDL_RemovePath(block))
      return false;
    return studio_test_key(SDLK_S);
  }
  case 11:
    if (studio_dirty(s) || s->app.scene.count != 3 || s->prefab_ref_count != 2)
      return false;
    return studio_test_click(s, SCENE_NEW, 0);
  case 12:
    if (s->app.scene.count != 0 || s->prefab_ref_count != 0 ||
        !s->edit->last_prefab_path[0])
      return false;
    return studio_test_click(s, PREFAB_PLACE, 0);
  case 13:
    if (s->app.scene.count != 1 || s->prefab_ref_count != 1 ||
        fabsf(s->app.scene.nodes[0].transform.scale.x - 1.8f) > 0.02f)
      return false;
    return studio_test_key(SDLK_S);
  case 14:
    if (studio_dirty(s) || s->app.scene.count != 1 || s->prefab_ref_count != 1)
      return false;
    puts("prefab_ui_ok saved=1 placed=3 refs=2 scale=1.80 ovr=1.00 undo=1 "
         "redo=1 atomic=1 s2=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_overlap_pick(Studio *s, int step) {
  MtVec2 pt = {0};
  switch (step) {
  case 0: {
    mt_editor_scene_free(&s->app.scene);
    mt_editor_scene_init(&s->app.scene);
    const char *names[4] = {"KatA", "KatB", "KatC", "Gizli"};
    for (int i = 0; i < 4; ++i) {
      MtEditorNode n = {.id = (uint64_t)(i + 1),
                        .visible = i < 3,
                        .transform = {.scale = {1.5f, 1.5f}}};
      SDL_strlcpy(n.name, names[i], sizeof(n.name));
      SDL_strlcpy(n.asset, "builtin:robot", sizeof(n.asset));
      if (mt_editor_scene_add(&s->app.scene, n) != MT_SUCCESS)
        return false;
    }
    s->app.next_id = 5;
    s->app.selected = SIZE_MAX;
    s->app.camera.position = (MtVec2){0.0f, 0.0f};
    s->app.camera.zoom = 100.0f;
    s->overlap_cursor = 0;
    studio_sel_clear(s);
    s->edit->saved_hash = studio_edit_hash(s);
    return true;
  }
  case 1:
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 2:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != 0 || s->app.dragging || studio_dirty(s))
      return false;
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 3:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != 1 || s->app.dragging || studio_dirty(s))
      return false;
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 4:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != 2 || s->app.dragging || studio_dirty(s))
      return false;
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 5:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != 0 || s->app.dragging || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_SPACE);
  case 6:
    if (!s->app.playing)
      return false;
    if (!studio_test_world_point(s, (MtVec2){0.0f, 0.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 7:
    SDL_SetModState(SDL_KMOD_NONE);
    if (!s->app.playing || s->app.selected != 0)
      return false;
    return studio_test_key(SDLK_SPACE);
  case 8:
    if (s->app.playing || s->app.selected != 0)
      return false;
    if (!studio_test_world_point(s, (MtVec2){3.5f, 2.0f}, &pt))
      return false;
    SDL_SetModState(SDL_KMOD_ALT);
    return studio_test_click_at(pt);
  case 9:
    SDL_SetModState(SDL_KMOD_NONE);
    if (s->app.selected != SIZE_MAX || s->multi_sel_count != 0 ||
        studio_dirty(s))
      return false;
    puts("overlap_pick_ok cycle=1,2,3,1 hidden_skip=1 play_guard=1 "
         "empty_clear=1 clean=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}

bool studio_check_grid_step(Studio *s, int step) {
  switch (step) {
  case 0:
    if (fabsf(s->app.grid_size - 0.5f) > 0.01f)
      return false;
    mt_editor_scene_free(&s->app.scene);
    mt_editor_scene_init(&s->app.scene);
    s->app.next_id = 1;
    s->app.selected = SIZE_MAX;
    s->app.grid_snap = true;
    studio_sel_clear(s);
    if (mt_editor_scene_add(
            &s->app.scene,
            (MtEditorNode){.id = 1,
                           .visible = true,
                           .name = "Kutu",
                           .asset = "builtin:robot",
                           .transform = {.scale = {1.0f, 1.0f}}}) != MT_SUCCESS)
      return false;
    s->app.selected = 0;
    studio_sel_toggle(s, 1);
    if (mt_editor_history_push(s->app.history, &s->app.scene, 0) != MT_SUCCESS)
      return false;
    s->edit->saved_hash = studio_edit_hash(s);
    return studio_test_key(SDLK_RIGHTBRACKET);
  case 1:
    if (fabsf(s->app.grid_size - 1.0f) > 0.01f || studio_dirty(s))
      return false;
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 2:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 1.0f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Z);
  case 3:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x) > 0.01f ||
        studio_dirty(s))
      return false;
    return studio_test_key(SDLK_RIGHTBRACKET) &&
           studio_test_key(SDLK_RIGHTBRACKET);
  case 4:
    if (fabsf(s->app.grid_size - 2.0f) > 0.01f || studio_dirty(s))
      return false;
    return studio_test_key(SDLK_LEFTBRACKET) &&
           studio_test_key(SDLK_LEFTBRACKET) &&
           studio_test_key(SDLK_LEFTBRACKET) &&
           studio_test_key(SDLK_LEFTBRACKET);
  case 5:
    if (fabsf(s->app.grid_size - 0.25f) > 0.01f || studio_dirty(s))
      return false;
    return send_mod_key(SDLK_RIGHT, SDL_KMOD_SHIFT);
  case 6:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x - 0.25f) > 0.01f)
      return false;
    return studio_test_key(SDLK_Z);
  case 7:
    if (fabsf(s->app.scene.nodes[0].transform.translation.x) > 0.01f ||
        studio_dirty(s))
      return false;
    return true;
  case 8:
    puts("grid_step_ok sizes=0.50,1.00,2.00,0.25 nudge_1=1.00 "
         "nudge_025=0.25 clean=1");
    fflush(stdout);
    return true;
  default:
    return false;
  }
}
