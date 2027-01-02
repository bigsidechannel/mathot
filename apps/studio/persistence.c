#include <string.h>
#include "staging.h"
#include "studio.h"
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

static uint64_t hash_bytes(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

uint64_t studio_edit_hash(const Studio *s) {
  const MtEditorScene *scene = &s->app.scene;
  uint64_t h = 14695981039346656037ULL;
  h = hash_bytes(h, &scene->count, sizeof(scene->count));
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *n = &scene->nodes[i];
    h = hash_bytes(h, &n->id, sizeof(n->id));
    h = hash_bytes(h, &n->parent_id, sizeof(n->parent_id));
    h = hash_bytes(h, &n->visible, sizeof(n->visible));
    h = hash_bytes(h, &n->transform, sizeof(n->transform));
    h = hash_bytes(h, n->name, SDL_strlen(n->name) + 1);
    h = hash_bytes(h, n->asset, SDL_strlen(n->asset) + 1);
  }
  /* Tek bir görünür hücre aynı anda birden fazla katmanı örtebilir. */
  h = hash_bytes(h, s->tiles.bg, sizeof(s->tiles.bg));
  h = hash_bytes(h, s->tiles.fg, sizeof(s->tiles.fg));
  h = hash_bytes(h, s->tiles.col, sizeof(s->tiles.col));
  if (s->app.world_map)
    h = hash_bytes(h, &s->app.world_map->digest,
                   sizeof s->app.world_map->digest);
  /* Seçili kare, oynatma saati ve canlı parçacıklar oturuma aittir. */
  h = hash_bytes(h, &s->timeline.mode, sizeof(s->timeline.mode));
  h = hash_bytes(h, &s->timeline.count, sizeof(s->timeline.count));
  for (size_t i = 0; i < s->timeline.count; ++i) {
    const MtAnimFrame *frame = &s->timeline.frames[i];
    h = hash_bytes(h, &frame->frame_index, sizeof(frame->frame_index));
    h = hash_bytes(h, &frame->duration_ns, sizeof(frame->duration_ns));
  }
  /* Nesneye bağlı animasyon klipleri (yalnız kalıcı düzenleme alanları). */
  h = hash_bytes(h, &s->anim_bank.count, sizeof(s->anim_bank.count));
  for (int c = 0; c < s->anim_bank.count; ++c) {
    const StudioAnimClip *clip = &s->anim_bank.clips[c];
    h = hash_bytes(h, &clip->node_id, sizeof(clip->node_id));
    h = hash_bytes(h, &clip->mode, sizeof(clip->mode));
    h = hash_bytes(h, &clip->count, sizeof(clip->count));
    for (size_t j = 0; j < clip->count; ++j) {
      const MtAnimFrame *frame = &clip->frames[j];
      const StudioAnimFrameSource *src = &clip->sources[j];
      h = hash_bytes(h, &frame->frame_index, sizeof(frame->frame_index));
      h = hash_bytes(h, &frame->duration_ns, sizeof(frame->duration_ns));
      h = hash_bytes(h, &src->kind, sizeof(src->kind));
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
        h = hash_bytes(h, src->data.png.path,
                       SDL_strlen(src->data.png.path) + 1);
      } else if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        h = hash_bytes(h, src->data.atlas.atlas_path,
                       SDL_strlen(src->data.atlas.atlas_path) + 1);
        h = hash_bytes(h, src->data.atlas.frame_id,
                       SDL_strlen(src->data.atlas.frame_id) + 1);
      }
    }
  }
  h = hash_bytes(h, &s->timeline_bank.count, sizeof(s->timeline_bank.count));
  for (int i = 0; i < s->timeline_bank.count; ++i) {
    const StudioNodeTimeline *nt = &s->timeline_bank.items[i];
    h = hash_bytes(h, &nt->node_id, sizeof(nt->node_id));
    h = hash_bytes(h, &nt->duration_ms, sizeof(nt->duration_ms));
    h = hash_bytes(h, &nt->loop, sizeof(nt->loop));
    for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
      const StudioKeyTrack *tr = &nt->tracks[p];
      h = hash_bytes(h, &tr->count, sizeof(tr->count));
      for (int k = 0; k < tr->count; ++k)
        h = hash_bytes(h, &tr->keys[k], sizeof(tr->keys[k]));
    }
  }
  h = hash_bytes(h, &s->anim_events.count, sizeof(s->anim_events.count));
  if (s->anim_events.count > 0) {
    const int ec = s->anim_events.count <= 32 ? s->anim_events.count : 32;
    h = hash_bytes(h, s->anim_events.items,
                   (size_t)ec * sizeof(s->anim_events.items[0]));
  }
  h = hash_bytes(h, &s->fx.particle_life_ms, sizeof(s->fx.particle_life_ms));
  h = hash_bytes(h, &s->lighting.enabled, sizeof(s->lighting.enabled));
  h = hash_bytes(h, &s->lighting.ambient, sizeof(s->lighting.ambient));
  h = hash_bytes(h, &s->lighting.ambient_hex, sizeof(s->lighting.ambient_hex));
  h = hash_bytes(h, &s->lighting.shadows_enabled,
                 sizeof(s->lighting.shadows_enabled));
  h = hash_bytes(h, &s->lighting.shadow_strength,
                 sizeof(s->lighting.shadow_strength));
  h = hash_bytes(h, &s->lighting.shader_preset,
                 sizeof(s->lighting.shader_preset));
  h = hash_bytes(h, &s->lighting.shader_strength,
                 sizeof(s->lighting.shader_strength));
  h = hash_bytes(h, &s->lighting.gpu_post_fx, sizeof(s->lighting.gpu_post_fx));
  h = hash_bytes(h, &s->lighting.count, sizeof(s->lighting.count));
  for (int i = 0; i < s->lighting.count; ++i)
    h = hash_bytes(h, &s->lighting.lights[i], sizeof(s->lighting.lights[i]));
  h = studio_input_map_hash(&s->input_map, h);
  h = studio_game_ui_hash(&s->game_ui, h);
  h = studio_audio_mixer_hash(&s->audio_mixer, h);
  h = studio_camera2d_hash(&s->camera2d, h);
  h = studio_particles_hash(&s->particle_bank, h);
  h = studio_fsm_hash(&s->fsm_bank, h);
  h = studio_ai_bank_hash(&s->ai_bank, h);
  h = hash_bytes(h, &s->fx.audio_volume, sizeof(s->fx.audio_volume));
  h = hash_bytes(h, &s->fx.hud_h, sizeof(s->fx.hud_h));
  h = hash_bytes(h, &s->fx.hud_v, sizeof(s->fx.hud_v));
  /* Yalnız .rules dosyasındaki alanlar. Oynatma süresi ve temas geçicidir. */
  h = hash_bytes(h, &s->studio_rule_count, sizeof(s->studio_rule_count));
  for (int i = 0; i < s->studio_rule_count; ++i) {
    const StudioRule *r = &s->studio_rules[i];
    h = hash_bytes(h, &r->trigger, sizeof(r->trigger));
    h = hash_bytes(h, &r->effect, sizeof(r->effect));
    h = hash_bytes(h, &r->source_id, sizeof(r->source_id));
    h = hash_bytes(h, &r->target_id, sizeof(r->target_id));
    h = hash_bytes(h, &r->speed, sizeof(r->speed));
    h = hash_bytes(h, &r->interval_ms, sizeof(r->interval_ms));
    h = hash_bytes(h, &r->condition.kind, sizeof(r->condition.kind));
    if (r->condition.kind != MT_RULE_COND_NONE) {
      h = hash_bytes(h, &r->condition.op, sizeof(r->condition.op));
      h = hash_bytes(h, &r->condition.value_type,
                     sizeof(r->condition.value_type));
      h = hash_bytes(h, &r->condition.var_id, sizeof(r->condition.var_id));
      h = hash_bytes(h, &r->condition.int_value,
                     sizeof(r->condition.int_value));
      h = hash_bytes(h, &r->condition.float_value,
                     sizeof(r->condition.float_value));
      h = hash_bytes(h, r->condition.var_name,
                     SDL_strlen(r->condition.var_name) + 1);
      h = hash_bytes(h, r->condition.string_value,
                     SDL_strlen(r->condition.string_value) + 1);
    }
    h = hash_bytes(h, r->payload, SDL_strlen(r->payload) + 1);
  }
  /* Prefab bağlantıları ve yerel farklılık maskeleri (.prefabs). */
  h = hash_bytes(h, &s->prefab_ref_count, sizeof(s->prefab_ref_count));
  for (int i = 0; i < s->prefab_ref_count; ++i) {
    const StudioPrefabRef *ref = &s->prefab_refs[i];
    h = hash_bytes(h, &ref->node_id, sizeof(ref->node_id));
    h = hash_bytes(h, &ref->override_mask, sizeof(ref->override_mask));
    h = hash_bytes(h, ref->prefab_path, SDL_strlen(ref->prefab_path) + 1);
  }
  /* Kilitli nesne kimlikleri (.layers). */
  h = hash_bytes(h, &s->locked_count, sizeof(s->locked_count));
  for (int i = 0; i < s->locked_count; ++i)
    h = hash_bytes(h, &s->locked_ids[i], sizeof(s->locked_ids[i]));
  /* Fizik ve collider tanımları (.physics). */
  h = studio_physics_bank_hash(&s->physics_bank, h);
  /* Authored variable definitions (.vars; excludes transient live values). */
  h = hash_bytes(h, &s->var_store.count, sizeof(s->var_store.count));
  for (size_t i = 0U; i < s->var_store.count; ++i) {
    const MtVarEntry *ve = mt_var_at(&s->var_store, i);
    if (!ve)
      continue;
    h = hash_bytes(h, &ve->id, sizeof(ve->id));
    h = hash_bytes(h, &ve->scope, sizeof(ve->scope));
    h = hash_bytes(h, &ve->owner_node_id, sizeof(ve->owner_node_id));
    h = hash_bytes(h, &ve->type, sizeof(ve->type));
    h = hash_bytes(h, &ve->persistent, sizeof(ve->persistent));
    h = hash_bytes(h, ve->name, SDL_strlen(ve->name) + 1U);
    h = hash_bytes(h, &ve->initial_value, sizeof(ve->initial_value));
  }
  return h;
}

bool studio_dirty(const Studio *s) {
  return studio_edit_hash(s) != s->edit->saved_hash;
}

/* Biçim değişmeden her yazım kendi geçici dosyasında tamamlanır.
 * Başka çalışmaya ait mevcut geçici dosyalara dokunulmaz. */
typedef struct {
  char path[1100];
  char tmp[1128];
  FILE *fp;
} SideWriter;

bool studio_reserve_stage_file(const char *dst, char *out_tmp, size_t out_cap,
                               FILE **out_fp) {
  if (!dst || !dst[0] || !out_tmp || out_cap < 16)
    return false;
  char base[1128];
  if (SDL_snprintf(base, sizeof(base), "%s.tmp", dst) >= (int)sizeof(base))
    return false;
  SDL_PathInfo info;
  if (SDL_GetPathInfo(base, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
    return false;
  for (int attempt = 0; attempt <= 32; ++attempt) {
    const int n = attempt == 0 ? SDL_snprintf(out_tmp, out_cap, "%s", base)
                               : SDL_snprintf(out_tmp, out_cap, "%s.%d", base,
                                              attempt - 1);
    if (n < 0 || (size_t)n >= out_cap)
      return false;
    if (out_fp) {
      FILE *fp = fopen(out_tmp, "wbx");
      if (fp) {
        *out_fp = fp;
        return true;
      }
      if (errno != EEXIST)
        return false;
    } else {
      if (!SDL_GetPathInfo(out_tmp, &info))
        return true;
      if (attempt == 0 && info.type == SDL_PATHTYPE_DIRECTORY)
        return false;
    }
  }
  return false;
}

static bool pick_backup_path(const char *dst, char *out_bak, size_t out_cap) {
  for (int attempt = 0; attempt <= 32; ++attempt) {
    const int n = attempt == 0 ? SDL_snprintf(out_bak, out_cap, "%s.bak", dst)
                               : SDL_snprintf(out_bak, out_cap, "%s.bak.%d",
                                              dst, attempt - 1);
    if (n < 0 || (size_t)n >= out_cap)
      return false;
    if (!SDL_GetPathInfo(out_bak, NULL))
      return true;
  }
  return false;
}

static bool begin_side(SideWriter *out, const char *scene, const char *suffix) {
  if (!scene || !scene[0] ||
      SDL_snprintf(out->path, sizeof(out->path), "%s%s", scene, suffix) >=
          (int)sizeof(out->path))
    return false;
  return studio_reserve_stage_file(out->path, out->tmp, sizeof(out->tmp),
                                   &out->fp);
}

static bool finish_side(SideWriter *out, bool written) {
  const bool valid = written && !ferror(out->fp);
  const bool closed = fclose(out->fp) == 0;
  if (valid && closed && SDL_RenamePath(out->tmp, out->path))
    return true;
  (void)SDL_RemovePath(out->tmp);
  return false;
}

/* Dosyasız eski sahne geçerli. Erişim hatasını boş veri sayma. */
static bool write_anim_bank_fp(const MtEditorTimeline *tl,
                               const StudioAnimBank *bank, FILE *fp) {
  MtAnimClip clip;
  if (!tl || tl->count > MT_TIMELINE_MAX_FRAMES ||
      (tl->count && mt_editor_timeline_clip(tl, &clip) != MT_SUCCESS))
    return false;
  const bool has_clips = bank && bank->count > 0;
  if (!has_clips) {
    bool written = fprintf(fp, "mathot-anim-v1\nmode=%d\ncount=%zu\n",
                           (int)tl->mode, tl->count) >= 0;
    for (size_t i = 0; written && i < tl->count; ++i)
      written = fprintf(fp, "frame %u %llu\n", tl->frames[i].frame_index,
                        (unsigned long long)tl->frames[i].duration_ns) >= 0;
    return written;
  }
  if (bank->count < 0 || (bank->count > 0 && !bank->clips))
    return false;
  for (int c = 0; c < bank->count; ++c) {
    const StudioAnimClip *sc = &bank->clips[c];
    if (sc->node_id == 0 ||
        (sc->mode != MT_ANIM_ONCE && sc->mode != MT_ANIM_LOOP) ||
        (sc->count > 0 && (!sc->frames || !sc->sources)))
      return false;
    for (int prev = 0; prev < c; ++prev)
      if (bank->clips[prev].node_id == sc->node_id)
        return false;
    if (sc->count > 0) {
      const MtAnimClip check = {
          .frames = sc->frames, .frame_count = sc->count, .mode = sc->mode};
      if (mt_anim_validate(check, NULL) != MT_SUCCESS)
        return false;
    }
    for (size_t j = 0; j < sc->count; ++j) {
      const StudioAnimFrameSource *src = &sc->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
        if (!studio_anim_path_valid(src->data.png.path))
          return false;
      } else if (src->kind == STUDIO_ANIM_SRC_ATLAS_ID) {
        if (!studio_anim_atlas_path_valid(src->data.atlas.atlas_path) ||
            !studio_anim_frame_id_valid(src->data.atlas.frame_id))
          return false;
      } else {
        return false;
      }
    }
  }
  bool written = fprintf(fp, "mathot-anim-v2\nmode=%d\ncount=%zu\n",
                         (int)tl->mode, tl->count) >= 0;
  for (size_t i = 0; written && i < tl->count; ++i)
    written = fprintf(fp, "frame %u %llu\n", tl->frames[i].frame_index,
                      (unsigned long long)tl->frames[i].duration_ns) >= 0;
  written = written && fprintf(fp, "clips=%d\n", bank->count) >= 0;
  for (int c = 0; written && c < bank->count; ++c) {
    const StudioAnimClip *sc = &bank->clips[c];
    written = fprintf(fp, "clip|%llu|%d|%zu\n", (unsigned long long)sc->node_id,
                      (int)sc->mode, sc->count) >= 0;
    for (size_t j = 0; written && j < sc->count; ++j) {
      const StudioAnimFrameSource *src = &sc->sources[j];
      if (src->kind == STUDIO_ANIM_SRC_PNG_PATH) {
        written =
            fprintf(fp, "cframe|%u|%llu|png|%s\n", sc->frames[j].frame_index,
                    (unsigned long long)sc->frames[j].duration_ns,
                    src->data.png.path) >= 0;
      } else {
        written =
            fprintf(fp, "cframe|%u|%llu|atlas|%s|%s\n",
                    sc->frames[j].frame_index,
                    (unsigned long long)sc->frames[j].duration_ns,
                    src->data.atlas.atlas_path, src->data.atlas.frame_id) >= 0;
      }
    }
  }
  return written;
}

bool studio_anim_bank_save(const MtEditorTimeline *tl,
                           const StudioAnimBank *bank, const char *scene_path) {
  SideWriter out;
  if (!tl || !begin_side(&out, scene_path, ".anim"))
    return false;
  return finish_side(&out, write_anim_bank_fp(tl, bank, out.fp));
}

bool studio_anim_save(const MtEditorTimeline *tl, const char *scene_path) {
  return studio_anim_bank_save(tl, NULL, scene_path);
}

static bool write_tiles_fp(const TileSnap *t, FILE *fp) {
  if (!t)
    return false;
  if (fprintf(fp, "mathot-tiles-v1\n") < 0)
    return false;
  for (int i = 0; i < MT_EDITOR_TILE_CELLS; ++i) {
    if (t->bg[i] || t->fg[i] || t->col[i]) {
      if (fprintf(fp, "cell %d %u %u %u\n", i, (unsigned)t->bg[i],
                  (unsigned)t->fg[i], (unsigned)t->col[i]) < 0)
        return false;
    }
  }
  return true;
}

bool studio_tiles_save(const TileSnap *t, const char *scene_path) {
  SideWriter out;
  if (!t || !begin_side(&out, scene_path, ".tiles"))
    return false;
  return finish_side(&out, write_tiles_fp(t, out.fp));
}

/* Dönüş: 1 = yüklendi, 0 = dosya yok, -1 = desteklenmeyen sürüm veya bozuk. */
static bool write_fx_fp(const SceneEffects *fx, FILE *fp) {
  return fx &&
         fprintf(fp,
                 "mathot-fx-v1\nlife_ms=%u\nvolume=%.3f\nhud_h=%d\nhud_v=%d\n",
                 fx->particle_life_ms, (double)fx->audio_volume, (int)fx->hud_h,
                 (int)fx->hud_v) >= 0;
}

bool studio_fx_save(const SceneEffects *fx, const char *scene_path) {
  SideWriter out;
  if (!fx || !begin_side(&out, scene_path, ".fx"))
    return false;
  return finish_side(&out, write_fx_fp(fx, out.fp));
}

static bool write_rules_fp(const StudioRule *rules, int count, FILE *fp) {
  if (!rules || count < 0 || count > STUDIO_RULES_MAX)
    return false;
  MtRuleEntry entries[STUDIO_RULES_MAX];
  for (int i = 0; i < count; ++i)
    studio_rule_to_entry(&rules[i], &entries[i]);
  char buf[32768];
  size_t len = 0;
  if (mt_rules_format_text(
          entries, (size_t)count,
          (MtRuleFormatOpts){.force_v2 = false, .out_version = NULL},
          (MtRuleTextOut){.buf = buf, .cap = sizeof buf, .out_len = &len}) !=
      MT_SUCCESS)
    return false;
  return fwrite(buf, 1, len, fp) == len;
}

bool studio_rules_save(const StudioRule *rules, int count,
                       const char *scene_path) {
  SideWriter out;
  if (!rules || count < 0 || count > STUDIO_RULES_MAX ||
      !begin_side(&out, scene_path, ".rules"))
    return false;
  return finish_side(&out, write_rules_fp(rules, count, out.fp));
}

static bool write_prefab_refs_fp(const StudioPrefabRef *refs, int count,
                                 FILE *fp) {
  if (!refs || !fp || count < 0)
    return false;
  if (fprintf(fp, "mathot-prefab-refs-v1\n") < 0)
    return false;
  for (int i = 0; i < count; ++i) {
    if (fprintf(fp, "ref|%llu|%u|%s\n", (unsigned long long)refs[i].node_id,
                refs[i].override_mask, refs[i].prefab_path) < 0)
      return false;
  }
  return true;
}

static bool write_layers_fp(const Studio *s, FILE *fp) {
  if (fprintf(fp, "mathot-layers-v1\nlayers=%d\n", s->layer_count) < 0)
    return false;
  for (int i = 0; i < s->layer_count; ++i) {
    const StudioLayer *l = &s->layers[i];
    if (fprintf(fp, "layer|%d|%d|%d|%s\n", l->order, l->visible ? 1 : 0,
                l->locked ? 1 : 0, l->name) < 0)
      return false;
  }
  for (int i = 0; i < s->locked_count; ++i) {
    if (fprintf(fp, "locked=%llu\n", (unsigned long long)s->locked_ids[i]) < 0)
      return false;
  }
  for (int i = 0; i < s->node_meta_count; ++i) {
    const StudioNodeMeta *m = &s->node_meta[i];
    if (m->node_id == 0)
      continue;
    if (fprintf(fp, "meta|%llu|%d|%s\n", (unsigned long long)m->node_id,
                m->layer_index, m->tag) < 0)
      return false;
  }
  return true;
}

static bool write_physics_bank_fp(const StudioPhysicsBank *bank, FILE *fp) {
  if (!bank || !fp)
    return false;
  if (fprintf(fp, "mathot-physics-v1\n") < 0)
    return false;
  for (int i = 0; i < bank->count; ++i) {
    const StudioCollider *c = &bank->items[i];
    if (c->node_id == 0 || c->shape == STUDIO_COLLIDER_NONE)
      continue;
    if (fprintf(fp,
                "collider|%llu|%d|%d|%d|%.4f|%.4f|%.4f|%.4f|%.4f|%.4f|%.4f|%"
                ".4f|%u|%u|%d|%d|%.4f\n",
                (unsigned long long)c->node_id, (int)c->shape,
                (int)c->body_type, c->is_trigger ? 1 : 0, (double)c->offset.x,
                (double)c->offset.y, (double)c->size.x, (double)c->size.y,
                (double)c->radius, (double)c->gravity_scale,
                (double)c->friction, (double)c->restitution,
                (unsigned int)c->layer, (unsigned int)c->mask,
                (int)c->char_mode, c->ccd ? 1 : 0, (double)c->move_speed) < 0)
      return false;
    if (c->shape == STUDIO_COLLIDER_POLYGON) {
      if (c->poly_count < 3 || c->poly_count > STUDIO_COLLIDER_MAX_VERTS)
        return false;
      if (fprintf(fp, "poly|%llu|%d", (unsigned long long)c->node_id,
                  c->poly_count) < 0)
        return false;
      for (int k = 0; k < c->poly_count; ++k) {
        if (fprintf(fp, "|%.4f|%.4f", (double)c->poly_verts[k].x,
                    (double)c->poly_verts[k].y) < 0)
          return false;
      }
      if (fprintf(fp, "\n") < 0)
        return false;
    }
  }
  return true;
}

bool studio_physics_bank_save(const StudioPhysicsBank *bank,
                              const char *scene_path) {
  SideWriter out = {0};
  if (!bank || !begin_side(&out, scene_path, ".physics"))
    return false;
  return finish_side(&out, write_physics_bank_fp(bank, out.fp));
}

static bool write_timeline_full_fp(const StudioTimelineBank *bank,
                                   const StudioAnimEventTrack *events,
                                   FILE *fp) {
  if (!bank || !fp)
    return false;
  if (fprintf(fp, "mathot-timeline-v1\nitems=%d\n", bank->count) < 0)
    return false;
  for (int i = 0; i < bank->count; ++i) {
    const StudioNodeTimeline *nt = &bank->items[i];
    if (fprintf(fp, "node|%llu|%u|%d\n", (unsigned long long)nt->node_id,
                (unsigned)nt->duration_ms, nt->loop ? 1 : 0) < 0)
      return false;
    for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
      const StudioKeyTrack *tr = &nt->tracks[p];
      for (int k = 0; k < tr->count; ++k) {
        const StudioKeyframe *kf = &tr->keys[k];
        if (fprintf(fp, "key|%d|%u|%.5f|%d\n", p, (unsigned)kf->time_ms,
                    (double)kf->value, (int)kf->ease) < 0)
          return false;
      }
    }
  }
  if (events) {
    const int ec = SDL_clamp(events->count, 0, 32);
    for (int e = 0; e < ec; ++e) {
      const StudioAnimEvent *ev = &events->items[e];
      if (fprintf(fp, "event|%u|%s|%s\n", (unsigned)ev->time_ms, ev->event_name,
                  ev->payload[0] ? ev->payload : "-") < 0)
        return false;
    }
  }
  return true;
}

bool studio_timeline_save_full(const StudioTimelineBank *bank,
                               const StudioAnimEventTrack *events,
                               const char *scene_path) {
  SideWriter out = {0};
  if (!bank || !begin_side(&out, scene_path, ".timeline"))
    return false;
  return finish_side(&out, write_timeline_full_fp(bank, events, out.fp));
}

bool studio_timeline_bank_save(const StudioTimelineBank *bank,
                               const char *scene_path) {
  return studio_timeline_save_full(bank, NULL, scene_path);
}

static bool write_lighting_fp(const StudioLightingState *st, FILE *fp) {
  if (!st || !fp)
    return false;
  if (fprintf(fp,
              "mathot-lighting-v1\nenabled=%d\nambient=%.3f %06X\n"
              "shadows=%d %.3f\nshader=%d %.3f %d\nlights=%d\n",
              st->enabled ? 1 : 0, (double)st->ambient,
              (unsigned)(st->ambient_hex & 0xFFFFFFU),
              st->shadows_enabled ? 1 : 0, (double)st->shadow_strength,
              (int)st->shader_preset, (double)st->shader_strength,
              st->gpu_post_fx ? 1 : 0, st->count) < 0)
    return false;
  for (int i = 0; i < st->count; ++i) {
    const StudioLight *l = &st->lights[i];
    if (fprintf(fp, "light|%llu|%d|%.4f|%.4f|%.4f|%.4f|%06X|%d|%d\n",
                (unsigned long long)l->node_id, (int)l->kind,
                (double)l->position.x, (double)l->position.y, (double)l->radius,
                (double)l->intensity, (unsigned)(l->color_hex & 0xFFFFFFU),
                l->cast_shadows ? 1 : 0, l->enabled ? 1 : 0) < 0)
      return false;
  }
  return true;
}

bool studio_lighting_save(const StudioLightingState *st,
                          const char *scene_path) {
  SideWriter out = {0};
  if (!st || !begin_side(&out, scene_path, ".lighting"))
    return false;
  return finish_side(&out, write_lighting_fp(st, out.fp));
}

/* Seçim yalnız editöre aittir. Sıfır, birincil seçim olmadığını belirtir.
 * Çoklu seçimin sırası sahne çizim sırasından bağımsızdır. */
static const char selection_header[] = "mathot-selection-v1\n";

static bool write_selection_fp(const Studio *s, FILE *fp) {
  const MtEditorApp *app = &s->app;
  const uint64_t primary =
      app->selected < app->scene.count ? app->scene.nodes[app->selected].id : 0;
  if (fprintf(fp, "%s%llu\n%d\n", selection_header, (unsigned long long)primary,
              s->multi_sel_count) < 0)
    return false;
  for (int i = 0; i < s->multi_sel_count; ++i)
    if (fprintf(fp, "%llu\n", (unsigned long long)s->multi_sel[i]) < 0)
      return false;
  return true;
}

static bool read_selection_number(FILE *fp, uint64_t *value) {
  uint64_t v = 0;
  int c = fgetc(fp);
  int digits = 0;
  while (c >= '0' && c <= '9') {
    const uint64_t digit = (uint64_t)(c - '0');
    if (++digits > 20 || v > (UINT64_MAX - digit) / 10)
      return false;
    v = v * 10 + digit;
    c = fgetc(fp);
  }
  *value = v;
  return digits > 0 && c == '\n';
}

typedef struct {
  uint64_t id;
  size_t slot;
} SelectionEntry;

static int compare_selection_id(const void *a, const void *b) {
  const SelectionEntry *x = a, *y = b;
  return (x->id > y->id) - (x->id < y->id);
}

/* Dosyayı tamamen doğrulamadan canlı seçimi değiştirme. Bozuk veya eksik
 * ek dosya eski projelerin açılmasını engellemez. */
void studio_restore_selection(Studio *s, const char *scene_path) {
  const MtEditorScene *scene = &s->app.scene;
  studio_sel_clear(s);
  s->app.selected = scene->count ? 0 : SIZE_MAX;
  s->reveal_tree_selection = true;
  char path[1100];
  if (SDL_snprintf(path, sizeof path, "%s.selection", scene_path) >=
      (int)sizeof path)
    return;
  SDL_PathInfo info;
  if (!SDL_GetPathInfo(path, &info) || info.type != SDL_PATHTYPE_FILE)
    return;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return;
  char header[sizeof selection_header];
  uint64_t primary = 0, count = 0;
  bool ok = fgets(header, sizeof header, fp) &&
            !strcmp(header, selection_header) &&
            read_selection_number(fp, &primary) &&
            read_selection_number(fp, &count) && count <= scene->count &&
            count <= INT_MAX && count <= SIZE_MAX / sizeof(SelectionEntry);
  SelectionEntry *entries = NULL;
  if (ok && count) {
    entries = SDL_malloc((size_t)count * sizeof *entries);
    ok = entries != NULL;
  }
  for (size_t i = 0; ok && i < count; ++i) {
    entries[i].slot = i;
    ok = read_selection_number(fp, &entries[i].id) && entries[i].id != 0;
  }
  ok = ok && fgetc(fp) == EOF && !ferror(fp);
  if (fclose(fp) != 0)
    ok = false;
  if (ok && count > 1) {
    qsort(entries, (size_t)count, sizeof *entries, compare_selection_id);
    for (size_t i = 1; i < count; ++i)
      if (entries[i - 1].id == entries[i].id)
        ok = false;
  }
  if (!ok || !studio_reserve_ids(&s->multi_sel, &s->multi_sel_capacity,
                                 (size_t)count)) {
    SDL_free(entries);
    return;
  }

  /* Büyük gruplarda her kimlik için tüm sahneyi tarama. Silinen, gizli ve
   * kilitli üyeleri atla, kalanların özgün seçim sırasını koru. */
  if (count)
    SDL_memset(s->multi_sel, 0, (size_t)count * sizeof *s->multi_sel);
  s->app.selected = SIZE_MAX;
  size_t first_slot = SIZE_MAX, first_index = SIZE_MAX;
  for (size_t i = 0; i < scene->count; ++i) {
    const MtEditorNode *node = &scene->nodes[i];
    const SelectionEntry key = {.id = node->id};
    const SelectionEntry *hit =
        count ? bsearch(&key, entries, (size_t)count, sizeof *entries,
                        compare_selection_id)
              : NULL;
    if ((!hit && node->id != primary) || !node->visible ||
        studio_is_locked(s, node->id) || studio_node_layer_locked(s, node->id))
      continue;
    if (hit) {
      s->multi_sel[hit->slot] = node->id;
      if (hit->slot < first_slot) {
        first_slot = hit->slot;
        first_index = i;
      }
    }
    if (node->id == primary)
      s->app.selected = i;
  }
  SDL_free(entries);
  for (size_t i = 0; i < count; ++i)
    if (s->multi_sel[i])
      s->multi_sel[s->multi_sel_count++] = s->multi_sel[i];
  if (s->app.selected == SIZE_MAX)
    s->app.selected = first_index;
}

/* Sahne dosyalarını (ve varsa .prefabs / .layers yan dosyalarını) önce ayrı
 * geçici yollara yazar, ardından hedefe taşır. Taşımada hata oluşursa taşınan
 * dosyalar yedekten geri alınır. */
StudioSaveStatus studio_save_bundle(const Studio *s, const char *scene_path) {
  if (!s || !scene_path || !scene_path[0])
    return STUDIO_SAVE_FAILED;
  static const char *const base_suffixes[5] = {"", ".tiles", ".rules", ".anim",
                                               ".fx"};
  enum { BUNDLE_MAX = 32 };
  char dst[BUNDLE_MAX][1100];
  char stage[BUNDLE_MAX][1128];
  char bak[BUNDLE_MAX][1128];
  int kind[BUNDLE_MAX] = {0, 1, 2, 3, 4};
  bool staged[BUNDLE_MAX] = {false};
  bool had_orig[BUNDLE_MAX] = {false};
  bool backed_up[BUNDLE_MAX] = {false};
  bool committed[BUNDLE_MAX] = {false};

  int file_count = 5;
  for (int i = 0; i < 5; ++i) {
    if (SDL_snprintf(dst[i], sizeof(dst[i]), "%s%s", scene_path,
                     base_suffixes[i]) >= (int)sizeof(dst[i]))
      return STUDIO_SAVE_FAILED;
  }
  if (s->has_project) {
    char prefabs_path[1100];
    if (SDL_snprintf(prefabs_path, sizeof(prefabs_path), "%s.prefabs",
                     scene_path) >= (int)sizeof(prefabs_path))
      return STUDIO_SAVE_FAILED;
    if (s->prefab_ref_count > 0 || SDL_GetPathInfo(prefabs_path, NULL)) {
      SDL_strlcpy(dst[file_count], prefabs_path, sizeof(dst[file_count]));
      kind[file_count++] = 5;
    }
    char layers_path[1100];
    if (SDL_snprintf(layers_path, sizeof(layers_path), "%s.layers",
                     scene_path) >= (int)sizeof(layers_path))
      return STUDIO_SAVE_FAILED;
    if (s->layer_count > 0 || s->locked_count > 0 || s->node_meta_count > 0 ||
        SDL_GetPathInfo(layers_path, NULL)) {
      SDL_strlcpy(dst[file_count], layers_path, sizeof(dst[file_count]));
      kind[file_count++] = 6;
    }
  }
  {
    char physics_path[1100];
    if (SDL_snprintf(physics_path, sizeof(physics_path), "%s.physics",
                     scene_path) >= (int)sizeof(physics_path))
      return STUDIO_SAVE_FAILED;
    if (s->physics_bank.count > 0 || SDL_GetPathInfo(physics_path, NULL)) {
      SDL_strlcpy(dst[file_count], physics_path, sizeof(dst[file_count]));
      kind[file_count++] = 7;
    }
  }
  {
    char timeline_path[1100];
    if (SDL_snprintf(timeline_path, sizeof(timeline_path), "%s.timeline",
                     scene_path) >= (int)sizeof(timeline_path))
      return STUDIO_SAVE_FAILED;
    if (s->timeline_bank.count > 0 || s->anim_events.count > 0 ||
        SDL_GetPathInfo(timeline_path, NULL)) {
      SDL_strlcpy(dst[file_count], timeline_path, sizeof(dst[file_count]));
      kind[file_count++] = 8;
    }
  }
  {
    char lighting_path[1100];
    if (SDL_snprintf(lighting_path, sizeof(lighting_path), "%s.lighting",
                     scene_path) >= (int)sizeof(lighting_path))
      return STUDIO_SAVE_FAILED;
    const bool has_lighting = s->lighting.enabled || s->lighting.count > 0 ||
                              s->lighting.shader_preset != STUDIO_SHADER_NONE ||
                              s->lighting.gpu_post_fx;
    if (has_lighting || SDL_GetPathInfo(lighting_path, NULL)) {
      SDL_strlcpy(dst[file_count], lighting_path, sizeof(dst[file_count]));
      kind[file_count++] = 9;
    }
  }
  {
    char ext_path[1100];
    if (SDL_snprintf(ext_path, sizeof(ext_path), "%s.input", scene_path) >=
        (int)sizeof(ext_path))
      return STUDIO_SAVE_FAILED;
    if (!studio_input_map_is_default(&s->input_map) ||
        SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof(dst[file_count]));
      kind[file_count++] = 10;
    }
    if (SDL_snprintf(ext_path, sizeof(ext_path), "%s.ui", scene_path) >=
        (int)sizeof(ext_path))
      return STUDIO_SAVE_FAILED;
    const bool has_ui = s->game_ui.count > 0 ||
                        s->game_ui.bindings.count > 0U ||
                        SDL_strcmp(s->game_ui.i18n.active_locale, "en") != 0 ||
                        fabsf(s->game_ui.text_scale - 1.0f) > 0.01f;
    if (has_ui || SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof(dst[file_count]));
      kind[file_count++] = 11;
    }
    if (SDL_snprintf(ext_path, sizeof(ext_path), "%s.audio", scene_path) >=
        (int)sizeof(ext_path))
      return STUDIO_SAVE_FAILED;
    if (!studio_audio_mixer_is_default(&s->audio_mixer) ||
        SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof(dst[file_count]));
      kind[file_count++] = 12;
    }
    if (SDL_snprintf(ext_path, sizeof(ext_path), "%s.camera", scene_path) >=
        (int)sizeof(ext_path))
      return STUDIO_SAVE_FAILED;
    if (s->camera2d.follow_node_id != 0 || s->camera2d.use_bounds ||
        s->camera2d.pixel_perfect || s->camera2d.parallax_count > 0 ||
        s->camera2d.zone_count > 0 || SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof(dst[file_count]));
      kind[file_count++] = 13;
    }
    if (SDL_snprintf(ext_path, sizeof(ext_path), "%s.particles", scene_path) >=
        (int)sizeof(ext_path))
      return STUDIO_SAVE_FAILED;
    if (s->particle_bank.emitter_count > 0 || SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof(dst[file_count]));
      kind[file_count++] = 14;
    }
    if (SDL_snprintf(ext_path, sizeof(ext_path), "%s.fsm", scene_path) >=
        (int)sizeof(ext_path))
      return STUDIO_SAVE_FAILED;
    if (s->fsm_bank.count > 0 || SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof(dst[file_count]));
      kind[file_count++] = 15;
    }
    if (SDL_snprintf(ext_path, sizeof(ext_path), "%s.ai", scene_path) >=
        (int)sizeof(ext_path))
      return STUDIO_SAVE_FAILED;
    if (s->ai_bank.count > 0 || SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof(dst[file_count]));
      kind[file_count++] = 17;
    }
    if (SDL_snprintf(ext_path, sizeof ext_path, "%s.mtmap", scene_path) >=
        (int)sizeof ext_path)
      return STUDIO_SAVE_FAILED;
    if (s->app.world_map || SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof dst[file_count]);
      kind[file_count++] = 18;
    }
    if (SDL_snprintf(ext_path, sizeof ext_path, "%s.vars", scene_path) >=
        (int)sizeof ext_path)
      return STUDIO_SAVE_FAILED;
    if (s->var_store.count > 0U || SDL_GetPathInfo(ext_path, NULL)) {
      SDL_strlcpy(dst[file_count], ext_path, sizeof dst[file_count]);
      kind[file_count++] = 19;
    }
  }

  if (s->has_project) {
    if (SDL_snprintf(dst[file_count], sizeof dst[file_count], "%s.selection",
                     scene_path) >= (int)sizeof dst[file_count])
      return STUDIO_SAVE_FAILED;
    kind[file_count++] = 16;
  }

  /* 1. Hazırlık: tüm dosyaları hedefe dokunmadan ayrı geçici yollara yaz. */
  bool stage_ok =
      studio_reserve_stage_file(dst[0], stage[0], sizeof(stage[0]), NULL) &&
      mt_editor_scene_save(&s->app.scene, stage[0]) == MT_SUCCESS;
  if (stage_ok)
    staged[0] = true;

  for (int i = 1; stage_ok && i < file_count; ++i) {
    FILE *fp = NULL;
    if (!studio_reserve_stage_file(dst[i], stage[i], sizeof(stage[i]), &fp)) {
      stage_ok = false;
      break;
    }
    staged[i] = true;
    bool written = false;
    if (kind[i] == 1)
      written = write_tiles_fp(&s->tiles, fp);
    else if (kind[i] == 2)
      written = write_rules_fp(s->studio_rules, s->studio_rule_count, fp);
    else if (kind[i] == 3)
      written = write_anim_bank_fp(&s->timeline, &s->anim_bank, fp);
    else if (kind[i] == 4)
      written = write_fx_fp(&s->fx, fp);
    else if (kind[i] == 5)
      written = write_prefab_refs_fp(s->prefab_refs, s->prefab_ref_count, fp);
    else if (kind[i] == 6)
      written = write_layers_fp(s, fp);
    else if (kind[i] == 7)
      written = write_physics_bank_fp(&s->physics_bank, fp);
    else if (kind[i] == 8)
      written = write_timeline_full_fp(&s->timeline_bank, &s->anim_events, fp);
    else if (kind[i] == 9)
      written = write_lighting_fp(&s->lighting, fp);
    else if (kind[i] == 10)
      written = studio_input_map_write_fp(&s->input_map, fp);
    else if (kind[i] == 11)
      written = studio_game_ui_write_fp(&s->game_ui, fp);
    else if (kind[i] == 12)
      written = studio_audio_mixer_write_fp(&s->audio_mixer, fp);
    else if (kind[i] == 13)
      written = studio_camera2d_write_fp(&s->camera2d, fp);
    else if (kind[i] == 14)
      written = studio_particles_write_fp(&s->particle_bank, fp);
    else if (kind[i] == 15)
      written = studio_fsm_write_fp(&s->fsm_bank, fp);
    else if (kind[i] == 16)
      written = write_selection_fp(s, fp);
    else if (kind[i] == 17)
      written = studio_ai_bank_write_fp(&s->ai_bank, fp);
    else if (kind[i] == 18)
      written = mt_map_write(s->app.world_map, fp);
    else if (kind[i] == 19)
      written = studio_vars_write_fp(&s->var_store, fp);
    const bool valid = written && !ferror(fp);
    const bool closed = fclose(fp) == 0;
    if (!valid || !closed)
      stage_ok = false;
  }

  if (!stage_ok) {
    for (int i = 0; i < file_count; ++i)
      if (staged[i])
        (void)SDL_RemovePath(stage[i]);
    return STUDIO_SAVE_FAILED;
  }

  /* 2. Hedefe taşıma: mevcut dosyaları yedekleyip yenilerini yerleştir. */
  bool commit_ok = true;
  for (int i = 0; i < file_count; ++i) {
    SDL_PathInfo info;
    const bool exists = SDL_GetPathInfo(dst[i], &info);
    if (exists && info.type != SDL_PATHTYPE_FILE) {
      commit_ok = false;
      break;
    }
    had_orig[i] = exists;
    if (s->edit->save_fail_commit == i + 1) {
      commit_ok = false;
      break;
    }
    if (had_orig[i]) {
      if (!pick_backup_path(dst[i], bak[i], sizeof(bak[i])) ||
          !SDL_RenamePath(dst[i], bak[i])) {
        commit_ok = false;
        break;
      }
      backed_up[i] = true;
    }
    if (!SDL_RenamePath(stage[i], dst[i])) {
      commit_ok = false;
      break;
    }
    staged[i] = false;
    committed[i] = true;
  }

  if (commit_ok) {
    for (int i = 0; i < file_count; ++i)
      if (backed_up[i])
        (void)SDL_RemovePath(bak[i]);
    return STUDIO_SAVE_OK;
  }

  /* 3. Geri alma: taşınmamış geçicileri sil, önceki dosyaları geri koy. */
  for (int i = 0; i < file_count; ++i)
    if (staged[i])
      (void)SDL_RemovePath(stage[i]);

  bool rollback_ok = true;
  for (int i = file_count - 1; i >= 0; --i) {
    if (!committed[i] && !backed_up[i])
      continue;
    if (s->edit->save_fail_rollback == i + 1) {
      rollback_ok = false;
      continue;
    }
    if (backed_up[i]) {
      if (SDL_RenamePath(bak[i], dst[i]))
        backed_up[i] = false;
      else
        rollback_ok = false;
    } else if (committed[i] && !had_orig[i]) {
      if (!SDL_RemovePath(dst[i]))
        rollback_ok = false;
    }
  }
  return rollback_ok ? STUDIO_SAVE_FAILED : STUDIO_SAVE_ROLLBACK_FAILED;
}

/* Başlangıç kaydı son adımdır. Hata halinde yalnızca bu işlemin
 * taşıdığı dosyalar geri alınır. Eski .bak dosyalarına dokunulmaz. */
StudioSaveStatus studio_delete_bundle(Studio *s, const char *scene_path,
                                      const char *new_start, bool *leftovers) {
  static const char *const suffixes[] = {
      "",           ".tiles", ".rules", ".physics",  ".timeline",
      ".lighting",  ".input", ".ui",    ".audio",    ".camera",
      ".particles", ".fsm",   ".nav",   ".meta",     ".layers",
      ".prefabs",   ".anim",  ".fx",    ".autosave", ".selection",
      ".ai",        ".mtmap", ".vars"};
  struct {
    char path[1100], backup[1128];
  } files[SDL_arraysize(suffixes)];
  size_t moved = 0;
  bool restored = true;
  *leftovers = false;
  for (size_t i = 0; i < SDL_arraysize(suffixes); ++i) {
    char *path = files[moved].path;
    char *backup = files[moved].backup;
    const int n = SDL_snprintf(path, sizeof files[moved].path, "%s%s",
                               scene_path, suffixes[i]);
    if (n < 0 || (size_t)n >= sizeof files[moved].path)
      goto rollback;
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info)) {
      if (i == 0)
        goto rollback;
      continue;
    }
    if (info.type != SDL_PATHTYPE_FILE ||
        !pick_backup_path(path, backup, sizeof files[moved].backup) ||
        !SDL_RenamePath(path, backup))
      goto rollback;
    ++moved;
  }
  if (new_start && mt_editor_project_set_main_scene(s->project_dir, new_start,
                                                    &s->project) != MT_SUCCESS)
    goto rollback;
  for (size_t i = 0; i < moved; ++i)
    if (!SDL_RemovePath(files[i].backup))
      *leftovers = true;
  return STUDIO_SAVE_OK;

rollback:
  while (moved) {
    --moved;
    if (SDL_GetPathInfo(files[moved].path, NULL) ||
        !SDL_RenamePath(files[moved].backup, files[moved].path))
      restored = false;
  }
  return restored ? STUDIO_SAVE_FAILED : STUDIO_SAVE_ROLLBACK_FAILED;
}

/* Dönüş: 1 = yüklendi, 0 = dosya yok, -1 = desteklenmeyen sürüm veya bozuk. */
static bool autosave_path_for(const char *scene_path, char *out, size_t cap) {
  if (!scene_path || !scene_path[0])
    return false;
  return SDL_snprintf(out, cap, "%s.autosave", scene_path) < (int)cap;
}

bool studio_autosave_write(const Studio *s) {
  if (!s || !s->has_project || !s->scene_path[0])
    return false;
  char path[1100];
  if (!autosave_path_for(s->scene_path, path, sizeof(path)))
    return false;
  return mt_editor_scene_save(&s->app.scene, path) == MT_SUCCESS;
}

bool studio_autosave_exists(const char *scene_path) {
  char path[1100];
  if (!autosave_path_for(scene_path, path, sizeof(path)))
    return false;
  MtEditorScene probe = {0};
  mt_editor_scene_init(&probe);
  const bool ok = mt_editor_scene_load(path, &probe) == MT_SUCCESS;
  mt_editor_scene_free(&probe);
  return ok;
}

bool studio_autosave_apply(Studio *s) {
  if (!s || !s->has_project || !s->scene_path[0])
    return false;
  char path[1100];
  if (!autosave_path_for(s->scene_path, path, sizeof(path)))
    return false;
  MtEditorScene recovered = {0};
  mt_editor_scene_init(&recovered);
  if (mt_editor_scene_load(path, &recovered) != MT_SUCCESS) {
    mt_editor_scene_free(&recovered);
    return false;
  }
  mt_editor_scene_free(&s->app.scene);
  s->app.scene = recovered;
  s->app.selected = s->app.scene.count > 0 ? 0 : SIZE_MAX;
  uint64_t max_id = 0;
  for (size_t i = 0; i < s->app.scene.count; ++i)
    if (s->app.scene.nodes[i].id > max_id)
      max_id = s->app.scene.nodes[i].id;
  s->app.next_id = max_id == UINT64_MAX ? 1 : max_id + 1;
  (void)remove(path);
  s->edit->has_recovery = false;
  return true;
}

void studio_autosave_discard(Studio *s) {
  if (!s)
    return;
  if (s->scene_path[0]) {
    char path[1100];
    if (autosave_path_for(s->scene_path, path, sizeof(path)))
      (void)remove(path);
  }
  s->edit->has_recovery = false;
}

bool studio_prefab_save(const StudioPrefab *pf, const char *path) {
  if (!pf || !path || !path[0])
    return false;
  char tmp[1100];
  if (SDL_snprintf(tmp, sizeof(tmp), "%s.tmp", path) >= (int)sizeof(tmp))
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  const float rad = isfinite(pf->radians) ? pf->radians : 0.0f;
  const bool has_extra_vis = pf->hidden;
  fprintf(fp,
          "mathot-prefab-v1\nname=%s\nasset=%s\nscale=%.4f %.4f\nchild=%s\n",
          pf->name, pf->asset, (double)pf->scale.x, (double)pf->scale.y,
          pf->child_prefab[0] ? pf->child_prefab : "-");
  if (fabsf(rad) > 1e-6f)
    fprintf(fp, "rot=%.6f\n", (double)rad);
  if (has_extra_vis)
    fprintf(fp, "vis=0\n");
  if (pf->has_physics && pf->physics.shape != STUDIO_COLLIDER_NONE) {
    const StudioCollider *c = &pf->physics;
    if (c->shape == STUDIO_COLLIDER_POLYGON &&
        !studio_polygon_is_convex(c->poly_verts, c->poly_count)) {
      (void)fclose(fp);
      (void)remove(tmp);
      return false;
    }
    fprintf(fp,
            "phys=%d %d %d %.4f %.4f %.4f %.4f %.4f %.4f %.4f %.4f %u %u %d "
            "%d %.4f\n",
            (int)c->shape, (int)c->body_type, c->is_trigger ? 1 : 0,
            (double)c->offset.x, (double)c->offset.y, (double)c->size.x,
            (double)c->size.y, (double)c->radius, (double)c->gravity_scale,
            (double)c->friction, (double)c->restitution, (unsigned)c->layer,
            (unsigned)c->mask, (int)c->char_mode, c->ccd ? 1 : 0,
            (double)c->move_speed);
    if (c->shape == STUDIO_COLLIDER_POLYGON) {
      fprintf(fp, "poly=%d", c->poly_count);
      for (int k = 0; k < c->poly_count; ++k)
        fprintf(fp, " %.4f %.4f", (double)c->poly_verts[k].x,
                (double)c->poly_verts[k].y);
      fputc('\n', fp);
    }
  }
  const bool ok = !ferror(fp) && fflush(fp) == 0 && fclose(fp) == 0 &&
                  SDL_RenamePath(tmp, path);
  if (!ok)
    (void)remove(tmp);
  return ok;
}

bool studio_prefab_refs_save(const StudioPrefabRef *refs, int count,
                             const char *scene_path) {
  SideWriter out = {0};
  if (!refs || count < 0 || !begin_side(&out, scene_path, ".prefabs"))
    return false;
  return finish_side(&out, write_prefab_refs_fp(refs, count, out.fp));
}

int studio_prefab_refs_load(Studio *s, const char *scene_path) {
  if (!s || !scene_path || !scene_path[0])
    return -1;
  char path[1100];
  if (SDL_snprintf(path, sizeof path, "%s.prefabs", scene_path) >=
      (int)sizeof path)
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp) {
    if (errno != ENOENT)
      return -1;
    s->prefab_ref_count = 0;
    return 0;
  }
  char line[512];
  StudioPrefabRef *refs = NULL;
  int count = 0;
  size_t cap = 0;
  if (!fgets(line, sizeof line, fp) ||
      strcspn(line, "\r\n") != strlen("mathot-prefab-refs-v1") ||
      strncmp(line, "mathot-prefab-refs-v1", strlen("mathot-prefab-refs-v1")))
    goto fail;
  while (fgets(line, sizeof line, fp)) {
    unsigned long long nid;
    unsigned mask;
    char name[256];
    int consumed = 0;
    if (sscanf(line, "ref|%llu|%u|%255[^\r\n]%n", &nid, &mask, name,
               &consumed) != 3 ||
        !nid || line[consumed + strspn(line + consumed, "\r\n")] ||
        strlen(name) >= sizeof refs[0].prefab_path)
      goto fail;
    if ((size_t)count == cap) {
      if (cap > INT_MAX / 2)
        goto fail;
      cap = cap ? cap * 2 : 8;
      if (cap > SIZE_MAX / sizeof *refs)
        goto fail;
      StudioPrefabRef *next = SDL_realloc(refs, cap * sizeof *refs);
      if (!next)
        goto fail;
      refs = next;
    }
    refs[count] = (StudioPrefabRef){.node_id = nid, .override_mask = mask};
    SDL_strlcpy(refs[count].prefab_path, name, sizeof refs[count].prefab_path);
    ++count;
  }
  if (ferror(fp) || !studio_reserve_prefabs(s, (size_t)count))
    goto fail;
  if (count)
    SDL_memcpy(s->prefab_refs, refs, (size_t)count * sizeof *refs);
  s->prefab_ref_count = count;
  SDL_free(refs);
  fclose(fp);
  return 1;
fail:
  SDL_free(refs);
  fclose(fp);
  return -1;
}

static void add_prefab_diag(Studio *s, uint64_t nid, const char *msg) {
  if (s && s->edit && s->edit->diag_count < DIAG_MAX) {
    s->edit->diags[s->edit->diag_count].node_id = nid;
    SDL_strlcpy(s->edit->diags[s->edit->diag_count].message, msg,
                sizeof(s->edit->diags[0].message));
    ++s->edit->diag_count;
  }
}

int studio_prefab_sync(Studio *s) {
  if (!s || !s->has_project)
    return 0;
  return studio_prefab_sync_scene_diag(s, &s->app.scene, s->prefab_refs,
                                       s->prefab_ref_count, add_prefab_diag);
}

static bool instantiate_chain(Studio *s, const char *rel_path, MtVec2 world_pos,
                              uint64_t parent_id,
                              char visited[16][MT_SCENE_ASSET_PATH_MAX],
                              int depth, uint64_t *out_node_id) {
  if (!s || !rel_path || !rel_path[0] || depth >= 16)
    return false;
  for (int i = 0; i < depth; ++i)
    if (SDL_strcmp(visited[i], rel_path) == 0)
      return false;
  SDL_strlcpy(visited[depth], rel_path, MT_SCENE_ASSET_PATH_MAX);
  char full[1200];
  if (SDL_snprintf(full, sizeof(full), "%s/%s", s->project_dir, rel_path) >=
      (int)sizeof(full))
    return false;
  StudioPrefab pf = {0};
  if (!studio_prefab_load(&pf, full))
    return false;
  if (!studio_reserve_prefabs(s, (size_t)s->prefab_ref_count + 1))
    return false;
  MtEditorNode node = {.id = s->app.next_id,
                       .parent_id = parent_id,
                       .visible = !pf.hidden,
                       .transform = {.translation = world_pos,
                                     .radians = pf.radians,
                                     .scale = pf.scale}};
  SDL_strlcpy(node.name, pf.name, sizeof(node.name));
  SDL_strlcpy(node.asset, pf.asset, sizeof(node.asset));
  if (mt_editor_scene_add(&s->app.scene, node) != MT_SUCCESS)
    return false;
  ++s->app.next_id;
  if (pf.has_physics && pf.physics.shape != STUDIO_COLLIDER_NONE) {
    StudioCollider *col = studio_physics_bank_get_or_add(
        &s->physics_bank, node.id, node.transform.scale);
    if (col) {
      *col = pf.physics;
      col->node_id = node.id;
    }
  }
  StudioPrefabRef *ref = &s->prefab_refs[s->prefab_ref_count++];
  ref->node_id = node.id;
  ref->override_mask = 0;
  SDL_strlcpy(ref->prefab_path, rel_path, sizeof(ref->prefab_path));
  if (out_node_id)
    *out_node_id = node.id;
  if (pf.child_prefab[0]) {
    const MtVec2 child_pos = {world_pos.x, world_pos.y};
    if (!instantiate_chain(s, pf.child_prefab, child_pos, node.id, visited,
                           depth + 1, NULL)) {
      char msg[128];
      SDL_snprintf(msg, sizeof(msg), "Prefab cycle: %s", pf.child_prefab);
      add_prefab_diag(s, node.id, msg);
    }
  }
  return true;
}

bool studio_prefab_instantiate(Studio *s, const char *rel_path,
                               MtVec2 world_pos, uint64_t *out_node_id) {
  if (!s || !s->has_project || !s->project_dir[0] || !rel_path || !rel_path[0])
    return false;
  char visited[16][MT_SCENE_ASSET_PATH_MAX];
  SDL_memset(visited, 0, sizeof(visited));
  return instantiate_chain(s, rel_path, world_pos, 0U, visited, 0, out_node_id);
}

bool studio_layers_save(const Studio *s, const char *scene_path) {
  if (!s || !scene_path || !scene_path[0])
    return false;
  char path[1100], tmp[1128];
  if (SDL_snprintf(path, sizeof(path), "%s.layers", scene_path) >=
      (int)sizeof(path))
    return false;
  FILE *fp = NULL;
  if (!studio_reserve_stage_file(path, tmp, sizeof(tmp), &fp))
    return false;
  const bool written = write_layers_fp(s, fp) && !ferror(fp);
  const bool closed = fclose(fp) == 0;
  const bool ok = written && closed && SDL_RenamePath(tmp, path);
  if (!ok)
    (void)SDL_RemovePath(tmp);
  return ok;
}
