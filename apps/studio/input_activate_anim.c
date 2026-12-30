#include "editor_internal.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

bool editor_activate_anim(Studio *s, Hit h);
bool editor_activate_systems(Studio *s, Hit h);

bool editor_activate_anim(Studio *s, Hit h) {
  MtEditorApp *a = &s->app;
  (void)a;
  const int i = h.index;
  (void)i;
  switch (h.action) {
  case ANIM_ADD: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (clip->count > 0 &&
          clip->sources[clip->count - 1].kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        const int ai = studio_active_atlas_index(s);
        const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
        if (ai >= 0 && fi >= 0 &&
            studio_anim_clip_add_atlas(clip, s->atlases[ai].path,
                                       s->atlases[ai].frames[fi].id,
                                       UINT64_C(100000000))) {
          s->anim_selected = (int)clip->count - 1;
          s->anim_playing = false;
          studio_status(s, "Atlas animation frame added to object clip.");
          break;
        }
      }
      const int pi = studio_active_png_index(s);
      const char *png = pi >= 0 ? s->media[pi].path : sel->asset;
      if (studio_anim_clip_add_png(clip, png, UINT64_C(100000000))) {
        s->anim_selected = (int)clip->count - 1;
        s->anim_playing = false;
        studio_status(s, "Animation frame added to object clip.");
      } else {
        studio_status(s, "Failed to add animation frame.");
      }
      break;
    }
    const MtAnimFrame f = {.frame_index = (uint32_t)s->timeline.count,
                           .duration_ns = UINT64_C(100000000)};
    if (mt_editor_timeline_add(&s->timeline, f) == MT_SUCCESS) {
      s->anim_selected = (int)s->timeline.count - 1;
      studio_status(s, "Animation frame added.");
    }
    break;
  }
  case ANIM_ADD_PNG: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before adding a PNG frame.");
      break;
    }
    const int pi = studio_active_png_index(s);
    if (pi < 0) {
      studio_status(s, "No valid PNG asset available to bind.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    if (studio_anim_clip_add_png(clip, s->media[pi].path,
                                 UINT64_C(100000000))) {
      s->anim_selected = (int)clip->count - 1;
      s->anim_playing = false;
      char msg[160];
      SDL_snprintf(msg, sizeof(msg), "Added PNG frame to object: %s",
                   s->media[pi].name);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to add PNG frame to clip.");
    }
    break;
  }
  case ANIM_BIND_PNG: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before binding a PNG.");
      break;
    }
    const int pi = studio_active_png_index(s);
    if (pi < 0) {
      studio_status(s, "No valid PNG asset available to bind.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    bool bound = false;
    if (clip->count == 0) {
      bound = studio_anim_clip_add_png(clip, s->media[pi].path,
                                       UINT64_C(100000000));
      if (bound)
        s->anim_selected = 0;
    } else {
      const size_t idx =
          (size_t)SDL_clamp(s->anim_selected, 0, (int)clip->count - 1);
      bound = studio_anim_clip_set_png(clip, idx, s->media[pi].path);
    }
    if (bound) {
      s->anim_playing = false;
      char msg[160];
      SDL_snprintf(msg, sizeof(msg), "Bound PNG to frame: %s",
                   s->media[pi].name);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to bind PNG to frame.");
    }
    break;
  }
  case ANIM_NEXT_PNG: {
    if (s->count <= 0)
      break;
    const int cur = studio_active_png_index(s);
    for (int step = 1; step <= s->count; ++step) {
      const int cand = (cur < 0 ? step - 1 : (cur + step) % s->count);
      if (!s->media[cand].audio && !s->media[cand].broken) {
        s->selected_asset = cand;
        char msg[160];
        SDL_snprintf(msg, sizeof(msg), "Selected PNG: %s (%s)",
                     s->media[cand].name, s->media[cand].path);
        studio_status(s, msg);
        break;
      }
    }
    break;
  }
  case ANIM_ADD_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before adding an atlas frame.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    if (ai < 0 || fi < 0) {
      studio_status(s, "No valid mathot-atlas-v1 frame in project.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const StudioAtlasFrame *af = &at->frames[fi];
    if (studio_anim_clip_add_atlas(clip, at->path, af->id,
                                   UINT64_C(100000000))) {
      s->anim_selected = (int)clip->count - 1;
      s->anim_playing = false;
      char msg[192];
      SDL_snprintf(msg, sizeof(msg),
                   "Added atlas frame to object: %s#%s (%dx%d)", at->name,
                   af->id, af->w, af->h);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to add atlas frame to clip.");
    }
    break;
  }
  case ANIM_BIND_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    if (!sel) {
      studio_status(s, "Select an object before binding an atlas.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    const int fi = ai >= 0 ? studio_active_atlas_frame_index(s, ai) : -1;
    if (ai < 0 || fi < 0) {
      studio_status(s, "No valid mathot-atlas-v1 frame in project.");
      break;
    }
    StudioAnimClip *clip = studio_anim_bank_get_or_add(&s->anim_bank, sel->id);
    if (!clip) {
      studio_status(s, "Animation clip limit reached.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const StudioAtlasFrame *af = &at->frames[fi];
    bool bound = false;
    if (clip->count == 0) {
      bound = studio_anim_clip_add_atlas(clip, at->path, af->id,
                                         UINT64_C(100000000));
      if (bound)
        s->anim_selected = 0;
    } else {
      const size_t idx =
          (size_t)SDL_clamp(s->anim_selected, 0, (int)clip->count - 1);
      bound = studio_anim_clip_set_atlas(clip, idx, at->path, af->id);
    }
    if (bound) {
      s->anim_playing = false;
      char msg[192];
      SDL_snprintf(msg, sizeof(msg), "Bound atlas frame: %s#%s (%dx%d)",
                   at->name, af->id, af->w, af->h);
      studio_status(s, msg);
    } else {
      studio_status(s, "Failed to bind atlas frame.");
    }
    break;
  }
  case ANIM_NEXT_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    if (s->atlas_count <= 0) {
      studio_status(s, "No atlases loaded in project.");
      break;
    }
    const int cur = studio_active_atlas_index(s);
    bool switched = false;
    for (int step = 1; step <= s->atlas_count; ++step) {
      const int cand = (cur < 0 ? step - 1 : (cur + step) % s->atlas_count);
      if (!s->atlases[cand].broken && s->atlases[cand].frame_count > 0) {
        s->selected_atlas = cand;
        s->selected_atlas_frame = 0;
        char msg[192];
        SDL_snprintf(msg, sizeof(msg), "Selected atlas: %s (%d frames, #%s)",
                     s->atlases[cand].name, s->atlases[cand].frame_count,
                     s->atlases[cand].frames[0].id);
        studio_status(s, msg);
        switched = true;
        break;
      }
    }
    if (!switched)
      studio_status(s, "No valid atlas found.");
    break;
  }
  case ANIM_NEXT_ATLAS_FRAME: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    const int ai = studio_active_atlas_index(s);
    if (ai < 0) {
      studio_status(s, "No valid atlas selected.");
      break;
    }
    const StudioAtlas *at = &s->atlases[ai];
    const int cur = studio_active_atlas_frame_index(s, ai);
    const int next = cur < 0 ? 0 : (cur + 1) % at->frame_count;
    s->selected_atlas = ai;
    s->selected_atlas_frame = next;
    const StudioAtlasFrame *af = &at->frames[next];
    char msg[192];
    SDL_snprintf(msg, sizeof(msg), "Selected atlas frame: %s#%s (%d,%d %dx%d)",
                 at->name, af->id, af->x, af->y, af->w, af->h);
    studio_status(s, msg);
    break;
  }
  case ANIM_RELOAD_ATLAS: {
    if (s->app.playing) {
      studio_status(s, "Cannot reload atlases while playing.");
      break;
    }
    studio_atlases_reload(s);
    editor_diagnose_scene(s);
    int missing_refs = 0;
    for (int c = 0; c < s->anim_bank.count; ++c) {
      const StudioAnimClip *clip = &s->anim_bank.clips[c];
      for (size_t j = 0; j < clip->count; ++j) {
        if (clip->sources[j].kind == STUDIO_ANIM_SRC_ATLAS_ID &&
            !studio_atlas_find_frame(s, clip->sources[j].data.atlas.atlas_path,
                                     clip->sources[j].data.atlas.frame_id))
          ++missing_refs;
      }
    }
    int broken_cnt = 0;
    for (int k = 0; k < s->atlas_count; ++k)
      if (s->atlases[k].broken)
        ++broken_cnt;
    char msg[192];
    if (missing_refs > 0 || broken_cnt > 0) {
      SDL_snprintf(
          msg, sizeof(msg),
          "Atlases reloaded: %d broken, %d missing frames (Diagnostics).",
          broken_cnt, missing_refs);
    } else {
      SDL_snprintf(msg, sizeof(msg), "Atlases reloaded (%d loaded).",
                   s->atlas_count);
    }
    studio_status(s, msg);
    break;
  }
  case ANIM_SLICE_TOGGLE:
    if (!s->app.playing)
      s->anim_slicer_open = !s->anim_slicer_open;
    break;
  case ANIM_SLICE_CW:
    if (!s->app.playing)
      s->atlas_slice_w = SDL_clamp(s->atlas_slice_w + (i < 0 ? -4 : 4), 4, 512);
    break;
  case ANIM_SLICE_CH:
    if (!s->app.playing)
      s->atlas_slice_h = SDL_clamp(s->atlas_slice_h + (i < 0 ? -4 : 4), 4, 512);
    break;
  case ANIM_SLICE_MARGIN:
    if (!s->app.playing)
      s->atlas_slice_margin =
          SDL_clamp(s->atlas_slice_margin + (i < 0 ? -1 : 1), 0, 64);
    break;
  case ANIM_SLICE_SPACING:
    if (!s->app.playing)
      s->atlas_slice_spacing =
          SDL_clamp(s->atlas_slice_spacing + (i < 0 ? -1 : 1), 0, 64);
    break;
  case ANIM_SLICE_PNG: {
    if (s->app.playing) {
      studio_status(s, "Cannot slice atlas while playing.");
      break;
    }
    const int pi = studio_active_png_index(s);
    if (pi < 0 || !s->media[pi].path[0]) {
      studio_status(s, "Select a project PNG asset before slicing.");
      break;
    }
    char err[128] = {0};
    if (studio_atlas_slice_png(s, s->media[pi].path, s->atlas_slice_w,
                               s->atlas_slice_h, s->atlas_slice_margin,
                               s->atlas_slice_spacing, err, sizeof(err))) {
      editor_diagnose_scene(s);
      studio_status(s, "Atlas sliced atomically (frame IDs preserved).");
    } else {
      char msg[192];
      SDL_snprintf(msg, sizeof(msg), "Atlas slice failed: %s",
                   err[0] ? err : "invalid settings");
      studio_status(s, msg);
    }
    break;
  }
  case ANIM_DELETE: {
    if (s->app.playing) {
      studio_status(s, "Cannot edit animation while playing.");
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count &&
          studio_anim_clip_delete(clip, (size_t)s->anim_selected)) {
        s->anim_playing = false;
        if (clip->count == 0)
          s->anim_selected = 0;
        else if ((size_t)s->anim_selected >= clip->count)
          s->anim_selected = (int)clip->count - 1;
        studio_status(s, "Animation frame deleted.");
      }
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count) {
      for (size_t k = (size_t)s->anim_selected; k + 1 < s->timeline.count; ++k)
        s->timeline.frames[k] = s->timeline.frames[k + 1];
      --s->timeline.count;
      s->anim_playing = false;
      if (s->timeline.count == 0)
        s->anim_selected = 0;
      else if ((size_t)s->anim_selected >= s->timeline.count)
        s->anim_selected = (int)s->timeline.count - 1;
      studio_status(s, "Animation frame deleted.");
    }
    break;
  }
  case ANIM_SELECT: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    const size_t nframes = clip ? clip->count : s->timeline.count;
    if (i >= 0 && (size_t)i < nframes)
      s->anim_selected = i;
    break;
  }
  case ANIM_MOVE_LEFT: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected > 0 && (size_t)s->anim_selected < clip->count &&
          studio_anim_clip_move(clip, (size_t)s->anim_selected, -1))
        --s->anim_selected;
      break;
    }
    if (s->anim_selected > 0 && (size_t)s->anim_selected < s->timeline.count) {
      const MtAnimFrame tmp = s->timeline.frames[s->anim_selected - 1];
      s->timeline.frames[s->anim_selected - 1] =
          s->timeline.frames[s->anim_selected];
      s->timeline.frames[s->anim_selected] = tmp;
      --s->anim_selected;
    }
    break;
  }
  case ANIM_MOVE_RIGHT: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 &&
          (size_t)(s->anim_selected + 1) < clip->count &&
          studio_anim_clip_move(clip, (size_t)s->anim_selected, 1))
        ++s->anim_selected;
      break;
    }
    if (s->anim_selected >= 0 &&
        (size_t)(s->anim_selected + 1) < s->timeline.count) {
      const MtAnimFrame tmp = s->timeline.frames[s->anim_selected + 1];
      s->timeline.frames[s->anim_selected + 1] =
          s->timeline.frames[s->anim_selected];
      s->timeline.frames[s->anim_selected] = tmp;
      ++s->anim_selected;
    }
    break;
  }
  case ANIM_DEC_MS: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count) {
        uint64_t *d = &clip->frames[s->anim_selected].duration_ns;
        if (*d > UINT64_C(50000000))
          *d -= UINT64_C(50000000);
      }
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count) {
      uint64_t *d = &s->timeline.frames[s->anim_selected].duration_ns;
      if (*d > UINT64_C(50000000))
        *d -= UINT64_C(50000000);
    }
    break;
  }
  case ANIM_INC_MS: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (s->anim_selected >= 0 && (size_t)s->anim_selected < clip->count)
        clip->frames[s->anim_selected].duration_ns += UINT64_C(50000000);
      break;
    }
    if (s->anim_selected >= 0 && (size_t)s->anim_selected < s->timeline.count)
      s->timeline.frames[s->anim_selected].duration_ns += UINT64_C(50000000);
    break;
  }
  case ANIM_MODE: {
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      clip->mode = clip->mode == MT_ANIM_LOOP ? MT_ANIM_ONCE : MT_ANIM_LOOP;
      s->anim_playing = false;
      break;
    }
    s->timeline.mode =
        s->timeline.mode == MT_ANIM_LOOP ? MT_ANIM_ONCE : MT_ANIM_LOOP;
    s->anim_playing = false;
    break;
  }
  case ANIM_PLAY: {
    if (s->anim_playing) {
      s->anim_playing = false;
      s->anim_preview_node_id = 0;
      break;
    }
    MtEditorNode *sel = editor_selection(s);
    StudioAnimClip *clip =
        sel ? studio_anim_bank_find(&s->anim_bank, sel->id) : NULL;
    if (clip) {
      if (clip->count == 0) {
        studio_status(s, "Empty clip has no frames to play.");
        break;
      }
      const MtAnimClip mc = {.frames = clip->frames,
                             .frame_count = clip->count,
                             .mode = clip->mode};
      if (mt_anim_init(mc, &s->anim_state) == MT_SUCCESS) {
        s->anim_playing = true;
        s->anim_preview_node_id = clip->node_id;
      }
      break;
    }
    if (s->timeline.count > 0) {
      MtAnimClip mc = {0};
      if (mt_editor_timeline_clip(&s->timeline, &mc) == MT_SUCCESS &&
          mt_anim_init(mc, &s->anim_state) == MT_SUCCESS) {
        s->anim_playing = true;
        s->anim_preview_node_id = 0;
      }
    }
    break;
  }
  default:
    return false;
  }
  return true;
}
