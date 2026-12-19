#include <mathot/scene.h>
#include <stdlib.h>
#include <string.h>

typedef struct Held {
  MtAsset asset;
  struct Held *next;
} Held;

struct MtSceneScope {
  MtResources *resources;
  Held *head;
};

struct MtScenes {
  const MtScene *table, *active;
  size_t count;
  MtSceneScope scope;
  uint64_t end_ns;
  bool busy;
};

MtResult mt_scenes_create(MtResources *resources, const MtScene *scenes,
                          size_t count, MtScenes **out) {
  if (!resources || !scenes || !count || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "scene", "create",
                   "Missing resources, scenes or output");
  for (size_t i = 0; i < count; ++i) {
    if (!scenes[i].name || !*scenes[i].name || !scenes[i].step)
      return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "scene", "create",
                     "Expected a name and step callback");
    for (size_t j = 0; j < i; ++j)
      if (strcmp(scenes[i].name, scenes[j].name) == 0)
        return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "scene", scenes[i].name,
                       "Duplicate scene");
  }
  MtScenes *manager = calloc(1, sizeof(*manager));
  if (!manager)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "scene", "create",
                   "Cannot allocate scene manager");
  manager->table = scenes;
  manager->count = count;
  manager->scope.resources = resources;
  *out = manager;
  return MT_SUCCESS;
}

MtResult mt_scene_acquire(MtSceneScope *scope, const char *path,
                          MtAssetKind kind, MtAsset *out) {
  if (!scope || !out)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "scene", "acquire",
                   "Missing scope or output");
  Held *held = malloc(sizeof(*held));
  if (!held)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "scene", "acquire",
                   "Cannot allocate scene reference");
  MtResult result =
      mt_asset_acquire(scope->resources, path, kind, &held->asset);
  if (result != MT_SUCCESS) {
    free(held);
    return result;
  }
  held->next = scope->head;
  scope->head = held;
  *out = held->asset;
  return MT_SUCCESS;
}

static void leave(const MtScene *scene, MtSceneScope *scope) {
  if (scene && scene->leave)
    scene->leave(scene->user);
  while (scope->head) {
    Held *held = scope->head;
    scope->head = held->next;
    mt_asset_release(scope->resources, held->asset);
    free(held);
  }
}

void mt_scenes_destroy(MtScenes *scenes) {
  if (!scenes || scenes->busy)
    return;
  scenes->busy = true;
  leave(scenes->active, &scenes->scope);
  free(scenes);
}

const char *mt_scenes_active(const MtScenes *scenes) {
  return scenes && scenes->active ? scenes->active->name : NULL;
}

MtResult mt_scenes_switch(MtScenes *scenes, const char *name) {
  if (!scenes || scenes->busy || !name)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "scene", "switch",
                   "Missing name or unavailable manager");
  const MtScene *next = NULL;
  for (size_t i = 0; i < scenes->count; ++i)
    if (strcmp(scenes->table[i].name, name) == 0) {
      next = &scenes->table[i];
      break;
    }
  if (!next)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "scene", name,
                   "Unknown scene. Active scene unchanged.");
  if (next == scenes->active)
    return MT_SUCCESS;

  // Ortak varlıklar, önceki sahip bırakılmadan yeni sahneye bağlanır.
  scenes->busy = true;
  MtSceneScope pending = {.resources = scenes->scope.resources};
  MtResult result =
      next->enter ? next->enter(&pending, next->user) : MT_SUCCESS;
  if (result == MT_SUCCESS) {
    leave(scenes->active, &scenes->scope);
    scenes->active = next;
    scenes->scope = pending;
  } else {
    leave(next, &pending);
  }
  scenes->busy = false;
  return result;
}

MtResult mt_scenes_step(MtScenes *scenes, const MtStep *step) {
  if (!scenes || scenes->busy || !scenes->active || !step ||
      step->end_ns <= scenes->end_ns)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "scene", "step",
                   "Expected an active scene and a new step");
  scenes->busy = true;
  scenes->end_ns = step->end_ns;
  scenes->active->step(scenes->active->user, step);
  scenes->busy = false;
  return MT_SUCCESS;
}
