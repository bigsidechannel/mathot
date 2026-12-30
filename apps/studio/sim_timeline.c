#include "sim_internal.h"

static void timeline_node_free(StudioNodeTimeline *nt) {
  if (!nt)
    return;
  for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
    SDL_free(nt->tracks[p].keys);
    nt->tracks[p] = (StudioKeyTrack){0};
  }
}

void studio_timeline_bank_clear(StudioTimelineBank *bank) {
  if (!bank)
    return;
  for (int i = 0; i < bank->count; ++i)
    timeline_node_free(&bank->items[i]);
  bank->count = 0;
}

void studio_timeline_bank_free(StudioTimelineBank *bank) {
  if (!bank)
    return;
  studio_timeline_bank_clear(bank);
  SDL_free(bank->items);
  bank->items = NULL;
  bank->capacity = 0;
}

bool studio_timeline_bank_copy(StudioTimelineBank *dst,
                               const StudioTimelineBank *src) {
  if (!dst || !src)
    return false;
  if (dst == src)
    return true;
  StudioTimelineBank tmp = {0};
  if (src->count > 0) {
    tmp.items = SDL_calloc((size_t)src->count, sizeof(StudioNodeTimeline));
    if (!tmp.items)
      return false;
    tmp.capacity = src->count;
    for (int i = 0; i < src->count; ++i) {
      const StudioNodeTimeline *snt = &src->items[i];
      StudioNodeTimeline *dnt = &tmp.items[i];
      dnt->node_id = snt->node_id;
      dnt->duration_ms = snt->duration_ms;
      dnt->loop = snt->loop;
      tmp.count = i + 1;
      for (int p = 0; p < STUDIO_PROP_COUNT; ++p) {
        const StudioKeyTrack *st = &snt->tracks[p];
        if (st->count > 0) {
          dnt->tracks[p].keys =
              SDL_malloc((size_t)st->count * sizeof(StudioKeyframe));
          if (!dnt->tracks[p].keys) {
            studio_timeline_bank_free(&tmp);
            return false;
          }
          SDL_memcpy(dnt->tracks[p].keys, st->keys,
                     (size_t)st->count * sizeof(StudioKeyframe));
          dnt->tracks[p].count = st->count;
          dnt->tracks[p].capacity = st->count;
        }
      }
    }
  }
  studio_timeline_bank_free(dst);
  *dst = tmp;
  return true;
}

void studio_timeline_bank_move(StudioTimelineBank *dst,
                               StudioTimelineBank *src) {
  if (!dst || !src || dst == src)
    return;
  studio_timeline_bank_free(dst);
  *dst = *src;
  *src = (StudioTimelineBank){0};
}

StudioNodeTimeline *studio_timeline_bank_find(StudioTimelineBank *bank,
                                              uint64_t node_id) {
  if (!bank || !node_id)
    return NULL;
  for (int i = 0; i < bank->count; ++i)
    if (bank->items[i].node_id == node_id)
      return &bank->items[i];
  return NULL;
}

const StudioNodeTimeline *
studio_timeline_bank_find_const(const StudioTimelineBank *bank,
                                uint64_t node_id) {
  if (!bank || !node_id)
    return NULL;
  for (int i = 0; i < bank->count; ++i)
    if (bank->items[i].node_id == node_id)
      return &bank->items[i];
  return NULL;
}

StudioNodeTimeline *studio_timeline_bank_get_or_add(StudioTimelineBank *bank,
                                                    uint64_t node_id) {
  if (!bank || !node_id)
    return NULL;
  StudioNodeTimeline *existing = studio_timeline_bank_find(bank, node_id);
  if (existing)
    return existing;
  if (bank->count >= bank->capacity) {
    const int next_cap = bank->capacity > 0 ? bank->capacity * 2 : 8;
    StudioNodeTimeline *next =
        SDL_realloc(bank->items, (size_t)next_cap * sizeof(StudioNodeTimeline));
    if (!next)
      return NULL;
    bank->items = next;
    bank->capacity = next_cap;
  }
  StudioNodeTimeline *nt = &bank->items[bank->count++];
  *nt = (StudioNodeTimeline){
      .node_id = node_id, .duration_ms = 2000U, .loop = true};
  return nt;
}

bool studio_timeline_bank_remove(StudioTimelineBank *bank, uint64_t node_id) {
  if (!bank || !node_id)
    return false;
  for (int i = 0; i < bank->count; ++i) {
    if (bank->items[i].node_id == node_id) {
      timeline_node_free(&bank->items[i]);
      for (int j = i + 1; j < bank->count; ++j)
        bank->items[j - 1] = bank->items[j];
      --bank->count;
      return true;
    }
  }
  return false;
}

int studio_timeline_track_set_key(StudioKeyTrack *track, uint32_t time_ms,
                                  float value, StudioEaseKind ease) {
  if (!track || !isfinite(value))
    return -1;
  if ((int)ease < 0 || ease >= STUDIO_EASE_COUNT)
    ease = STUDIO_EASE_LINEAR;
  int insert_at = 0;
  while (insert_at < track->count && track->keys[insert_at].time_ms < time_ms)
    ++insert_at;
  if (insert_at < track->count && track->keys[insert_at].time_ms == time_ms) {
    track->keys[insert_at].value = value;
    track->keys[insert_at].ease = ease;
    return insert_at;
  }
  if (track->count >= track->capacity) {
    const int next_cap = track->capacity > 0 ? track->capacity * 2 : 8;
    StudioKeyframe *next =
        SDL_realloc(track->keys, (size_t)next_cap * sizeof(StudioKeyframe));
    if (!next)
      return -1;
    track->keys = next;
    track->capacity = next_cap;
  }
  for (int j = track->count; j > insert_at; --j)
    track->keys[j] = track->keys[j - 1];
  track->keys[insert_at] =
      (StudioKeyframe){.time_ms = time_ms, .value = value, .ease = ease};
  ++track->count;
  return insert_at;
}

bool studio_timeline_track_remove_key(StudioKeyTrack *track, int index) {
  if (!track || index < 0 || index >= track->count)
    return false;
  for (int j = index + 1; j < track->count; ++j)
    track->keys[j - 1] = track->keys[j];
  --track->count;
  return true;
}

int studio_timeline_track_move_key(StudioKeyTrack *track, int index,
                                   uint32_t new_time_ms) {
  if (!track || index < 0 || index >= track->count)
    return -1;
  const StudioKeyframe kf = track->keys[index];
  if (kf.time_ms == new_time_ms)
    return index;
  studio_timeline_track_remove_key(track, index);
  return studio_timeline_track_set_key(track, new_time_ms, kf.value, kf.ease);
}

static float eval_ease(StudioEaseKind ease, float t) {
  t = SDL_clamp(t, 0.0f, 1.0f);
  switch (ease) {
  case STUDIO_EASE_EASE_IN:
    return t * t;
  case STUDIO_EASE_EASE_OUT:
    return 1.0f - (1.0f - t) * (1.0f - t);
  case STUDIO_EASE_EASE_IN_OUT:
    return t * t * (3.0f - 2.0f * t);
  case STUDIO_EASE_STEP:
    return 0.0f;
  case STUDIO_EASE_LINEAR:
  default:
    return t;
  }
}

bool studio_timeline_eval_track(const StudioKeyTrack *track,
                                StudioTrackProp prop, uint32_t time_ms,
                                float *out_value) {
  if (!track || track->count <= 0 || !out_value)
    return false;
  if (time_ms <= track->keys[0].time_ms) {
    *out_value = track->keys[0].value;
    return true;
  }
  const int last = track->count - 1;
  if (time_ms >= track->keys[last].time_ms) {
    *out_value = track->keys[last].value;
    return true;
  }
  for (int i = 0; i < last; ++i) {
    const StudioKeyframe *a = &track->keys[i];
    const StudioKeyframe *b = &track->keys[i + 1];
    if (time_ms >= a->time_ms && time_ms <= b->time_ms) {
      if (time_ms == b->time_ms) {
        *out_value = b->value;
        return true;
      }
      if (prop == STUDIO_PROP_VISIBLE || a->ease == STUDIO_EASE_STEP ||
          b->time_ms <= a->time_ms) {
        *out_value = a->value;
        return true;
      }
      const float t =
          (float)(time_ms - a->time_ms) / (float)(b->time_ms - a->time_ms);
      const float e = eval_ease(a->ease, t);
      *out_value = a->value + (b->value - a->value) * e;
      return true;
    }
  }
  *out_value = track->keys[last].value;
  return true;
}

float studio_timeline_read_node_prop(const MtEditorNode *node,
                                     StudioTrackProp prop) {
  if (!node)
    return 0.0f;
  switch (prop) {
  case STUDIO_PROP_POS_X:
    return node->transform.translation.x;
  case STUDIO_PROP_POS_Y:
    return node->transform.translation.y;
  case STUDIO_PROP_ROT:
    return node->transform.radians;
  case STUDIO_PROP_SCALE_X:
    return node->transform.scale.x;
  case STUDIO_PROP_SCALE_Y:
    return node->transform.scale.y;
  case STUDIO_PROP_VISIBLE:
    return node->visible ? 1.0f : 0.0f;
  default:
    return 0.0f;
  }
}

void studio_timeline_apply_node(const StudioNodeTimeline *nt, uint32_t time_ms,
                                MtEditorNode *node) {
  if (!nt || !node)
    return;
  float v = 0.0f;
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_POS_X],
                                 STUDIO_PROP_POS_X, time_ms, &v))
    node->transform.translation.x = v;
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_POS_Y],
                                 STUDIO_PROP_POS_Y, time_ms, &v))
    node->transform.translation.y = v;
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_ROT], STUDIO_PROP_ROT,
                                 time_ms, &v))
    node->transform.radians = v;
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_SCALE_X],
                                 STUDIO_PROP_SCALE_X, time_ms, &v))
    node->transform.scale.x = fmaxf(0.05f, v);
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_SCALE_Y],
                                 STUDIO_PROP_SCALE_Y, time_ms, &v))
    node->transform.scale.y = fmaxf(0.05f, v);
  if (studio_timeline_eval_track(&nt->tracks[STUDIO_PROP_VISIBLE],
                                 STUDIO_PROP_VISIBLE, time_ms, &v))
    node->visible = v >= 0.5f;
}

int studio_timeline_load_full(StudioTimelineBank *bank,
                              StudioAnimEventTrack *events,
                              const char *scene_path) {
  if (!bank || !scene_path || !scene_path[0])
    return -1;
  char path[1024];
  if (SDL_snprintf(path, sizeof(path), "%s.timeline", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return 0;
  char line[256];
  if (!fgets(line, sizeof(line), fp) ||
      SDL_strncmp(line, "mathot-timeline-v1", 18) != 0 ||
      (line[18] != '\n' && line[18] != '\r' && line[18] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioTimelineBank loaded = {0};
  StudioAnimEventTrack loaded_events = {0};
  int expected_items = -1;
  StudioNodeTimeline *cur = NULL;
  bool ok = true;
  while (ok && fgets(line, sizeof(line), fp)) {
    size_t len = SDL_strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
      line[--len] = '\0';
    if (len == 0)
      continue;
    if (SDL_strncmp(line, "items=", 6) == 0) {
      if (expected_items >= 0) {
        ok = false;
        break;
      }
      int n = -1;
      int used = 0;
      if (sscanf(line + 6, "%d%n", &n, &used) != 1 || line[6 + used] != '\0' ||
          n < 0 || n > 100000) {
        ok = false;
        break;
      }
      expected_items = n;
    } else if (SDL_strncmp(line, "node|", 5) == 0) {
      unsigned long long nid = 0;
      unsigned dur = 0;
      int loop_i = 0;
      int used = 0;
      if (sscanf(line + 5, "%llu|%u|%d%n", &nid, &dur, &loop_i, &used) != 3 ||
          line[5 + used] != '\0' || nid == 0 || dur < 100U || dur > 60000U ||
          (loop_i != 0 && loop_i != 1) ||
          studio_timeline_bank_find(&loaded, (uint64_t)nid) != NULL) {
        ok = false;
        break;
      }
      cur = studio_timeline_bank_get_or_add(&loaded, (uint64_t)nid);
      if (!cur) {
        ok = false;
        break;
      }
      cur->duration_ms = (uint32_t)dur;
      cur->loop = loop_i != 0;
    } else if (SDL_strncmp(line, "key|", 4) == 0) {
      if (!cur) {
        ok = false;
        break;
      }
      int prop_i = -1, ease_i = -1;
      unsigned t_ms = 0;
      float val = 0.0f;
      int used = 0;
      if (sscanf(line + 4, "%d|%u|%f|%d%n", &prop_i, &t_ms, &val, &ease_i,
                 &used) != 4 ||
          line[4 + used] != '\0' || prop_i < 0 || prop_i >= STUDIO_PROP_COUNT ||
          ease_i < 0 || ease_i >= STUDIO_EASE_COUNT || !isfinite(val) ||
          t_ms > 60000U) {
        ok = false;
        break;
      }
      if (studio_timeline_track_set_key(&cur->tracks[prop_i], (uint32_t)t_ms,
                                        val, (StudioEaseKind)ease_i) < 0) {
        ok = false;
        break;
      }
    } else if (SDL_strncmp(line, "event|", 6) == 0) {
      const char *p1 = line + 6;
      const char *bar1 = strchr(p1, '|');
      const char *bar2 = bar1 ? strchr(bar1 + 1, '|') : NULL;
      if (!bar1 || !bar2) {
        ok = false;
        break;
      }
      char *endp = NULL;
      const unsigned long t_ms = SDL_strtoul(p1, &endp, 10);
      const size_t nlen = (size_t)(bar2 - (bar1 + 1));
      const char *pay = bar2 + 1;
      if (endp != bar1 || t_ms > 60000UL || nlen == 0 || nlen >= 32 ||
          SDL_strlen(pay) >= 64) {
        ok = false;
        break;
      }
      char ev_name[32];
      SDL_memcpy(ev_name, bar1 + 1, nlen);
      ev_name[nlen] = '\0';
      const char *ev_pay = SDL_strcmp(pay, "-") == 0 ? "" : pay;
      if (!studio_anim_events_add(&loaded_events, (uint32_t)t_ms, ev_name,
                                  ev_pay)) {
        ok = false;
        break;
      }
    } else {
      ok = false;
      break;
    }
  }
  fclose(fp);
  if (!ok || (expected_items >= 0 && loaded.count != expected_items)) {
    studio_timeline_bank_free(&loaded);
    return -1;
  }
  studio_timeline_bank_move(bank, &loaded);
  if (events)
    *events = loaded_events;
  return 1;
}

int studio_timeline_bank_load(StudioTimelineBank *bank,
                              const char *scene_path) {
  return studio_timeline_load_full(bank, NULL, scene_path);
}

void studio_timeline_runtime_free(Studio *s) {
  if (!s)
    return;
  SDL_free(s->timeline_runtime);
  s->timeline_runtime = NULL;
  s->timeline_runtime_count = 0;
  s->timeline_runtime_capacity = 0;
}

void studio_timeline_runtime_stop(Studio *s) {
  if (!s)
    return;
  s->timeline_runtime_count = 0;
}

static void dispatch_anim_event_payload(Studio *s, const StudioAnimEvent *ev) {
  if (!s || !ev || !ev->payload[0])
    return;
  const char *p = ev->payload;
  while (*p) {
    while (*p == ' ' || *p == '\t' || *p == ',' || *p == ';')
      ++p;
    if (!*p)
      break;
    const char *start = p;
    while (*p && *p != ',' && *p != ';')
      ++p;
    const size_t tok_len = (size_t)(p - start);
    if (tok_len == 0 || tok_len >= 64)
      continue;
    char tok[64];
    SDL_memcpy(tok, start, tok_len);
    tok[tok_len] = '\0';
    if (SDL_strncmp(tok, "shake=", 6) == 0) {
      char *endp = NULL;
      const float trauma = strtof(tok + 6, &endp);
      if (endp && *endp == '\0' && isfinite(trauma) && trauma > 0.0f &&
          trauma <= 1.0f) {
        studio_camera2d_add_trauma(&s->camera2d, trauma);
        if (s->cam_shake_start_frame == 0U)
          s->cam_shake_start_frame = (uint32_t)s->app.preview.step_count;
      }
    } else if (SDL_strncmp(tok, "burst=", 6) == 0) {
      int em_idx = 0;
      long cnt = 0;
      const char *colon = SDL_strchr(tok + 6, ':');
      if (colon) {
        char *end_a = NULL;
        char *end_b = NULL;
        const long parsed_idx = strtol(tok + 6, &end_a, 10);
        cnt = strtol(colon + 1, &end_b, 10);
        if (end_a != colon || !end_b || *end_b != '\0' || parsed_idx < 0 ||
            parsed_idx >= s->particle_bank.emitter_count || cnt <= 0)
          continue;
        em_idx = (int)parsed_idx;
      } else {
        char *end_b = NULL;
        cnt = strtol(tok + 6, &end_b, 10);
        if (!end_b || *end_b != '\0' || cnt <= 0 ||
            s->particle_bank.emitter_count <= 0)
          continue;
      }
      const int burst_n = cnt > 64 ? 64 : (int)cnt;
      StudioParticleEmitter *em = &s->particle_bank.emitters[em_idx];
      if (em->node_id != 0) {
        const MtEditorNode *en =
            studio_sim_find_node_by_id(&s->app.preview.runtime, em->node_id);
        if (en)
          em->pos = en->transform.translation;
      }
      studio_particles_burst(&s->particle_bank, em_idx, burst_n);
      if (s->particle_burst_start_frame == 0U)
        s->particle_burst_start_frame = (uint32_t)s->app.preview.step_count;
    }
  }
}

void studio_timeline_runtime_start(Studio *s) {
  if (!s)
    return;
  s->timeline_runtime_count = 0;
  s->last_anim_ms = 0;
  s->tl_playhead_ms = 0;
  s->anim_events_fired_total = 0U;
  s->anim_event_first_frame = 0U;
  s->cam_shake_start_frame = 0U;
  s->particle_burst_start_frame = 0U;
  s->last_anim_event_name[0] = '\0';
  if (s->timeline_bank.count <= 0)
    return;
  if (s->timeline_bank.count > s->timeline_runtime_capacity) {
    StudioTimelineRuntime *next = SDL_realloc(
        s->timeline_runtime, (size_t)s->timeline_bank.count * sizeof(*next));
    if (!next)
      return;
    s->timeline_runtime = next;
    s->timeline_runtime_capacity = s->timeline_bank.count;
  }
  MtEditorScene *scene = &s->app.preview.runtime;
  for (int i = 0; i < s->timeline_bank.count; ++i) {
    const StudioNodeTimeline *nt = &s->timeline_bank.items[i];
    bool has_keys = false;
    for (int p = 0; p < STUDIO_PROP_COUNT; ++p)
      if (nt->tracks[p].count > 0)
        has_keys = true;
    if (!has_keys && !(i == 0 && s->anim_events.count > 0))
      continue;
    s->timeline_runtime[s->timeline_runtime_count++] =
        (StudioTimelineRuntime){.node_id = nt->node_id,
                                .elapsed_ns = 0,
                                .item_index = i,
                                .event_fired_mask = 0U,
                                .active = true,
                                .finished = false};
    for (size_t k = 0; k < scene->count; ++k) {
      if (scene->nodes[k].id == nt->node_id) {
        studio_timeline_apply_node(nt, 0U, &scene->nodes[k]);
        break;
      }
    }
  }
}

void studio_timeline_runtime_step(Studio *s, uint64_t step_ns) {
  if (!s || s->timeline_runtime_count <= 0)
    return;
  MtEditorScene *scene = &s->app.preview.runtime;
  for (int i = 0; i < s->timeline_runtime_count; ++i) {
    StudioTimelineRuntime *rt = &s->timeline_runtime[i];
    if (!rt->active || rt->item_index < 0 ||
        rt->item_index >= s->timeline_bank.count)
      continue;
    const StudioNodeTimeline *nt = &s->timeline_bank.items[rt->item_index];
    const uint32_t dur_ms = SDL_max(100U, nt->duration_ms);
    const uint64_t dur_ns = (uint64_t)dur_ms * UINT64_C(1000000);
    const bool was_finished = rt->finished;
    const uint64_t prev_elapsed_ns = rt->elapsed_ns;
    const uint32_t prev_ms = (uint32_t)(prev_elapsed_ns / UINT64_C(1000000));
    bool wrapped = false;
    if (!rt->finished) {
      rt->elapsed_ns += step_ns;
      if (nt->loop) {
        if (rt->elapsed_ns >= dur_ns) {
          wrapped = true;
          rt->elapsed_ns %= dur_ns;
        }
      } else if (rt->elapsed_ns >= dur_ns) {
        rt->elapsed_ns = dur_ns;
        rt->finished = true;
      }
    }
    const uint32_t time_ms = (uint32_t)(rt->elapsed_ns / UINT64_C(1000000));
    MtVec2 ev_pos = s->app.camera.position;
    for (size_t k = 0; k < scene->count; ++k) {
      if (scene->nodes[k].id == nt->node_id) {
        studio_timeline_apply_node(nt, time_ms, &scene->nodes[k]);
        ev_pos = scene->nodes[k].transform.translation;
        break;
      }
    }
    if (i == 0) {
      s->tl_playhead_ms = time_ms;
      if (!was_finished && s->anim_events.count > 0) {
        int fired[16];
        const StudioAnimEventQuery query = {
            .prev_ms = prev_ms,
            .curr_ms = time_ms,
            .duration_ms = dur_ms,
            .first_step = (prev_elapsed_ns == 0U && step_ns > 0U),
            .looped = wrapped,
        };
        const int nfired = studio_anim_events_collect_cycle(
            &s->anim_events, query, &rt->event_fired_mask, fired, 16);
        for (int e = 0; e < nfired; ++e) {
          const StudioAnimEvent *ev = &s->anim_events.items[fired[e]];
          s->anim_events_fired_total++;
          if (s->anim_event_first_frame == 0U)
            s->anim_event_first_frame = (uint32_t)s->app.preview.step_count;
          SDL_strlcpy(s->last_anim_event_name, ev->event_name,
                      sizeof(s->last_anim_event_name));
          dispatch_anim_event_payload(s, ev);
          const int cidx =
              studio_audio_mixer_find_cue(&s->audio_mixer, ev->event_name);
          const bool cue_spatial =
              cidx >= 0 && s->audio_mixer.cues[cidx].spatial_radius > 0.0f;
          (void)studio_play_spatial_cue(
              s, ev->event_name, cue_spatial ? ev_pos : s->app.camera.position,
              cue_spatial);
          for (int f = 0; f < s->fsm_bank.count; ++f)
            (void)studio_fsm_trigger(&s->fsm_bank, s->fsm_bank.items[f].node_id,
                                     ev->event_name);
        }
      }
      s->last_anim_ms = time_ms;
    }
  }
}

/* --- 2D Işıklandırma, Gölgeler ve Shader Araçları (StudioLightingState) --- */

