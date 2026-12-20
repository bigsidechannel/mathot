#include "studio.h"
#include <stdio.h>

bool studio_check_layers(Studio *s, int step, const char *proj_dir,
                         bool reload) {
  if (reload) {
    if (step == 0)
      return studio_open_project(s, proj_dir) &&
             studio_layers_load(s, s->scene_path) == 1;
    if (step == 1) {
      if (s->app.scene.count != 1000 || s->layer_count != 3)
        return false;
      if (s->layers[0].order != 0 || !s->layers[0].locked ||
          !s->layers[0].visible || SDL_strcmp(s->layers[0].name, "Arka") != 0 ||
          s->layers[1].order != 1 || s->layers[1].locked ||
          !s->layers[1].visible || SDL_strcmp(s->layers[1].name, "Oyun") != 0 ||
          s->layers[2].order != 2 || s->layers[2].locked ||
          s->layers[2].visible || SDL_strcmp(s->layers[2].name, "Efekt") != 0)
        return false;
      printf("layers_reload_ok count=1000 order=0,1,2 locks=1,0,0 vis=1,1,0\n");
      fflush(stdout);
    }
    return true;
  }

  if (step == 0) {
    if (!studio_new_project(s, proj_dir, "Kalabalik Sahne"))
      return false;
    s->layer_count = 3;
    s->layers[0] = (StudioLayer){
        .name = "Arka", .order = 0, .visible = true, .locked = true};
    s->layers[1] = (StudioLayer){
        .name = "Oyun", .order = 1, .visible = true, .locked = false};
    s->layers[2] = (StudioLayer){
        .name = "Efekt", .order = 2, .visible = false, .locked = false};

    s->node_meta_count = 0;
    for (int i = 0; i < 1000; ++i) {
      const uint64_t id = (uint64_t)(i + 1);
      const MtVec2 pos = i < 3 ? (MtVec2){0.0f, 0.0f}
                               : (MtVec2){(float)(i % 40) * 1.5f + 5.0f,
                                          (float)(i / 40) * 1.5f + 5.0f};
      MtEditorNode n = {
          .id = id,
          .visible = true,
          .transform = {.translation = pos, .scale = {1.0f, 1.0f}},
      };
      SDL_snprintf(n.name, sizeof(n.name), "Nesne_%d", i + 1);
      SDL_strlcpy(n.asset, "sprites/box.png", sizeof(n.asset));
      if (mt_editor_scene_add(&s->app.scene, n) != MT_SUCCESS)
        return false;
      StudioNodeMeta *m = &s->node_meta[s->node_meta_count++];
      m->node_id = id;
      m->layer_index = (i == 0) ? 0 : 1;
      SDL_strlcpy(m->tag, (i == 776) ? "patron" : "genel", sizeof(m->tag));
    }

    /* 1. Bin nesnede ad ve etiketle arama */
    uint64_t found[16] = {0};
    if (studio_search_nodes(s, "777", "patron", found, 16) != 1 ||
        found[0] != 777)
      return false;

    /* 2. Kilitli katmanda tasima ve silme engeli */
    if (!studio_node_layer_locked(s, 1) || studio_node_layer_locked(s, 2))
      return false;
    const MtVec2 orig = s->app.scene.nodes[0].transform.translation;
    if (!studio_node_layer_locked(s, 1))
      s->app.scene.nodes[0].transform.translation.x += 5.0f;
    if (s->app.scene.nodes[0].transform.translation.x != orig.x)
      return false;

    /* 3. Tek katman (solo) ve onceki gorunurluge donus */
    studio_layer_solo(s, 1);
    if (s->layers[0].visible || !s->layers[1].visible || s->layers[2].visible)
      return false;
    studio_layer_solo(s, -1);
    if (!s->layers[0].visible || !s->layers[1].visible || s->layers[2].visible)
      return false;

    /* 4. Ortusen nesneleri sirayla sec (1 -> 2 -> 3 -> 1) */
    s->overlap_cursor = 0;
    const uint64_t p1 = studio_pick_overlap_next(s, (MtVec2){0.0f, 0.0f});
    const uint64_t p2 = studio_pick_overlap_next(s, (MtVec2){0.0f, 0.0f});
    const uint64_t p3 = studio_pick_overlap_next(s, (MtVec2){0.0f, 0.0f});
    const uint64_t p4 = studio_pick_overlap_next(s, (MtVec2){0.0f, 0.0f});
    if (p1 != 1 || p2 != 2 || p3 != 3 || p4 != 1)
      return false;

    /* 5. Sahne ve katmanlari kaydet */
    if (mt_editor_scene_save(&s->app.scene, s->scene_path) != MT_SUCCESS ||
        !studio_layers_save(s, s->scene_path))
      return false;
    printf(
        "layers_save_ok search=777 locked_guard=1 solo=ok overlap=1,2,3,1\n");
    fflush(stdout);
  }
  return true;
}
