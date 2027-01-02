#ifndef MATHOT_STUDIO_WORKSPACE_INTERNAL_H
#define MATHOT_STUDIO_WORKSPACE_INTERNAL_H

#include "editor_internal.h"
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
  StudioMap *world;
  StudioAnimBank anim;
  StudioPhysicsBank phys;
  StudioTimelineBank tl;
  StudioAnimEventTrack anim_events;
  StudioLightingState light;
  StudioInputMap input_map;
  StudioGameUiBank game_ui;
  StudioAudioMixer audio_mixer;
  StudioCamera2D camera2d;
  StudioParticleBank particle_bank;
  StudioFsmBank fsm_bank;
  StudioAiBank ai_bank;
  MtVarStore var_store;
} SceneBanks;

void workspace_mark_clean(Studio *s);
void workspace_free_bank_ptr(SceneBanks *bank);
void workspace_apply_settings(Studio *s, const MtEditorTimeline *timeline,
                              SceneBanks *banks, SceneEffects fx);
bool workspace_load_settings(Studio *s, const char *path,
                             MtEditorTimeline *timeline, SceneBanks *banks,
                             SceneEffects *fx);
bool workspace_open_project_scene(Studio *s, const char *scene_full);

#endif
