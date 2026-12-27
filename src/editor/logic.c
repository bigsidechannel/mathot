#include <mathot/editor_logic.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static MtEditorNode *find_node_mut(MtEditorScene *scene, uint64_t id) {
  for (size_t i = 0; i < scene->count; ++i) {
    if (scene->nodes[i].id == id)
      return &scene->nodes[i];
  }
  return NULL;
}

static bool nodes_overlap(const MtEditorNode *a, const MtEditorNode *b) {
  const float ax = fabsf(a->transform.scale.x) * 0.5f;
  const float ay = fabsf(a->transform.scale.y) * 0.5f;
  const float bx = fabsf(b->transform.scale.x) * 0.5f;
  const float by = fabsf(b->transform.scale.y) * 0.5f;
  return fabsf(a->transform.translation.x - b->transform.translation.x) <=
             ax + bx &&
         fabsf(a->transform.translation.y - b->transform.translation.y) <=
             ay + by;
}

static void apply_effect(MtRuleContext *ctx, MtEditorScene *scene,
                         const MtBehaviorRule *r) {
  ++ctx->fired;
  if (r->effect == MT_EFFECT_ADD_SCORE) {
    ctx->score += r->score_delta;
    return;
  }
  MtEditorNode *target = find_node_mut(scene, r->target_node);
  if (target == NULL)
    return;
  if (r->effect == MT_EFFECT_MOVE) {
    target->transform.translation.x += r->delta.x;
    target->transform.translation.y += r->delta.y;
  } else if (r->effect == MT_EFFECT_TOGGLE_VISIBLE) {
    target->visible = !target->visible;
  }
}

MtResult mt_editor_rules_step(MtRuleContext *ctx, MtEditorScene *scene,
                              const MtStep *step, uint64_t delta_ns) {
  if (ctx == NULL || scene == NULL || (ctx->count > 0 && ctx->rules == NULL))
    return MT_ERROR_INVALID_ARGUMENT;

  for (size_t i = 0; i < ctx->count; ++i) {
    MtBehaviorRule *r = &ctx->rules[i];
    bool triggered = false;
    if (r->trigger == MT_TRIGGER_ACTION) {
      if (step != NULL && r->action < MT_ACTIONS &&
          step->actions[r->action].presses > 0) {
        triggered = true;
      }
    } else if (r->trigger == MT_TRIGGER_COLLISION) {
      const MtEditorNode *a = find_node_mut(scene, r->node_a);
      const MtEditorNode *b = find_node_mut(scene, r->node_b);
      if (a != NULL && b != NULL && a->visible && b->visible &&
          nodes_overlap(a, b)) {
        triggered = true;
      }
    } else if (r->trigger == MT_TRIGGER_TIMER) {
      if (r->interval_ns == 0)
        return MT_ERROR_INVALID_ARGUMENT;
      r->elapsed_ns += delta_ns;
      if (r->elapsed_ns >= r->interval_ns) {
        r->elapsed_ns -= r->interval_ns;
        triggered = true;
      }
    } else {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (triggered)
      apply_effect(ctx, scene, r);
  }
  return MT_SUCCESS;
}

static char *make_autosave_path(const char *scene_path) {
  static const char suffix[] = ".autosave";
  const size_t len = strlen(scene_path);
  char *out = calloc(len + sizeof(suffix), 1);
  if (out == NULL)
    return NULL;
  for (size_t i = 0; i < len; ++i)
    out[i] = scene_path[i];
  for (size_t i = 0; i < sizeof(suffix); ++i)
    out[len + i] = suffix[i];
  return out;
}

MtResult mt_editor_autosave_write(const MtEditorScene *scene,
                                  const char *scene_path) {
  if (scene == NULL || scene_path == NULL || scene_path[0] == '\0')
    return MT_ERROR_INVALID_ARGUMENT;
  char *auto_path = make_autosave_path(scene_path);
  if (auto_path == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  const MtResult res = mt_editor_scene_save(scene, auto_path);
  free(auto_path);
  return res;
}

MtResult mt_editor_autosave_recover(const char *scene_path,
                                    MtEditorScene *out_scene,
                                    bool *out_recovered) {
  if (scene_path == NULL || scene_path[0] == '\0' || out_scene == NULL ||
      out_recovered == NULL) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  char *auto_path = make_autosave_path(scene_path);
  if (auto_path == NULL)
    return MT_ERROR_OUT_OF_MEMORY;
  const MtResult res = mt_editor_scene_load(auto_path, out_scene);
  if (res == MT_ERROR_IO) {
    free(auto_path);
    *out_recovered = false;
    return MT_SUCCESS;
  }
  if (res == MT_SUCCESS) {
    (void)remove(auto_path);
    *out_recovered = true;
  }
  free(auto_path);
  return res;
}

MtResult mt_editor_export_manifest(const MtEditorScene *scene,
                                   const char *manifest_path) {
  if (manifest_path == NULL || manifest_path[0] == '\0')
    return MT_ERROR_INVALID_ARGUMENT;
  const MtResult valid = mt_editor_scene_validate(scene);
  if (valid != MT_SUCCESS)
    return valid;
  FILE *fp = fopen(manifest_path, "wb");
  if (fp == NULL)
    return MT_ERROR_IO;
  bool ok = fputs("mathot-export-v1\n", fp) != EOF;
  for (size_t i = 0; ok && i < scene->count; ++i) {
    if (scene->nodes[i].asset[0] != '\0') {
      ok = fputs("asset=", fp) != EOF &&
           fputs(scene->nodes[i].asset, fp) != EOF && fputc('\n', fp) != EOF;
    }
  }
  const int closed = fclose(fp);
  return (ok && closed == 0) ? MT_SUCCESS : MT_ERROR_IO;
}
