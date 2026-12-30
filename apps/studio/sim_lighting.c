#include "sim_internal.h"

StudioLightingState studio_lighting_defaults(void) {
  return (StudioLightingState){.enabled = false,
                               .ambient = 0.35f,
                               .ambient_hex = 0xB8C8E8U,
                               .shadows_enabled = true,
                               .shadow_strength = 0.65f,
                               .shader_preset = STUDIO_SHADER_NONE,
                               .shader_strength = 0.75f,
                               .gpu_post_fx = false,
                               .lights = NULL,
                               .count = 0,
                               .capacity = 0};
}

void studio_lighting_clear(StudioLightingState *st) {
  if (!st)
    return;
  StudioLight *buf = st->lights;
  const int cap = st->capacity;
  *st = studio_lighting_defaults();
  st->lights = buf;
  st->capacity = cap;
  st->count = 0;
}

void studio_lighting_free(StudioLightingState *st) {
  if (!st)
    return;
  SDL_free(st->lights);
  *st = studio_lighting_defaults();
}

bool studio_lighting_copy(StudioLightingState *dst,
                          const StudioLightingState *src) {
  if (!dst || !src)
    return false;
  if (dst == src)
    return true;
  StudioLightingState tmp = *src;
  tmp.lights = NULL;
  tmp.capacity = 0;
  if (src->count > 0) {
    tmp.lights = SDL_malloc((size_t)src->count * sizeof(StudioLight));
    if (!tmp.lights)
      return false;
    SDL_memcpy(tmp.lights, src->lights,
               (size_t)src->count * sizeof(StudioLight));
    tmp.capacity = src->count;
  }
  studio_lighting_free(dst);
  *dst = tmp;
  return true;
}

void studio_lighting_move(StudioLightingState *dst, StudioLightingState *src) {
  if (!dst || !src || dst == src)
    return;
  studio_lighting_free(dst);
  *dst = *src;
  *src = studio_lighting_defaults();
}

int studio_lighting_add(StudioLightingState *st, StudioLight light) {
  if (!st || !isfinite(light.position.x) || !isfinite(light.position.y) ||
      !isfinite(light.radius) || !isfinite(light.intensity))
    return -1;
  if (light.radius < 0.25f)
    light.radius = 0.25f;
  if (light.radius > 50.0f)
    light.radius = 50.0f;
  light.intensity = SDL_clamp(light.intensity, 0.0f, 3.0f);
  if (st->count >= st->capacity) {
    const int next_cap = st->capacity > 0 ? st->capacity * 2 : 8;
    StudioLight *next =
        SDL_realloc(st->lights, (size_t)next_cap * sizeof(StudioLight));
    if (!next)
      return -1;
    st->lights = next;
    st->capacity = next_cap;
  }
  const int idx = st->count++;
  st->lights[idx] = light;
  return idx;
}

bool studio_lighting_remove(StudioLightingState *st, int index) {
  if (!st || index < 0 || index >= st->count)
    return false;
  for (int j = index + 1; j < st->count; ++j)
    st->lights[j - 1] = st->lights[j];
  --st->count;
  return true;
}

MtVec2 studio_light_world_pos(const StudioLight *light,
                              const MtEditorScene *scene) {
  if (!light)
    return (MtVec2){0.0f, 0.0f};
  if (light->node_id != 0 && scene) {
    for (size_t i = 0; i < scene->count; ++i) {
      if (scene->nodes[i].id == light->node_id) {
        return (MtVec2){
            scene->nodes[i].transform.translation.x + light->position.x,
            scene->nodes[i].transform.translation.y + light->position.y};
      }
    }
  }
  return light->position;
}

size_t studio_lighting_build_occluders(const Studio *s,
                                       const MtEditorScene *scene,
                                       MtOccluder2 *out, size_t cap) {
  if (!s || !scene || !out || cap == 0)
    return 0;
  size_t count = 0;
  for (int i = 0; i < s->physics_bank.count && count + 4 <= cap; ++i) {
    const StudioCollider *c = &s->physics_bank.items[i];
    if (c->shape == STUDIO_COLLIDER_NONE || c->is_trigger ||
        c->body_type == STUDIO_BODY_DYNAMIC)
      continue;
    const MtEditorNode *n = NULL;
    for (size_t k = 0; k < scene->count; ++k) {
      if (scene->nodes[k].id == c->node_id && scene->nodes[k].visible) {
        n = &scene->nodes[k];
        break;
      }
    }
    if (!n)
      continue;
    if (c->shape == STUDIO_COLLIDER_POLYGON &&
        studio_polygon_is_convex(c->poly_verts, c->poly_count)) {
      if (count + (size_t)c->poly_count > cap)
        break;
      const float cx = n->transform.translation.x + c->offset.x;
      const float cy = n->transform.translation.y + c->offset.y;
      for (int k = 0; k < c->poly_count; ++k) {
        const MtVec2 a = c->poly_verts[k];
        const MtVec2 b = c->poly_verts[(k + 1) % c->poly_count];
        out[count++] =
            (MtOccluder2){{cx + a.x, cy + a.y}, {cx + b.x, cy + b.y}};
      }
      continue;
    }
    const float cx = n->transform.translation.x + c->offset.x;
    const float cy = n->transform.translation.y + c->offset.y;
    const float hx = c->shape == STUDIO_COLLIDER_CIRCLE
                         ? fmaxf(0.1f, c->radius)
                         : fmaxf(0.1f, c->size.x * 0.5f);
    const float hy = c->shape == STUDIO_COLLIDER_CIRCLE
                         ? fmaxf(0.1f, c->radius)
                         : fmaxf(0.1f, c->size.y * 0.5f);
    const MtVec2 p0 = {cx - hx, cy - hy};
    const MtVec2 p1 = {cx + hx, cy - hy};
    const MtVec2 p2 = {cx + hx, cy + hy};
    const MtVec2 p3 = {cx - hx, cy + hy};
    out[count++] = (MtOccluder2){p0, p1};
    out[count++] = (MtOccluder2){p1, p2};
    out[count++] = (MtOccluder2){p2, p3};
    out[count++] = (MtOccluder2){p3, p0};
  }
  for (int i = 0; i < MT_EDITOR_TILE_CELLS && count + 4 <= cap; ++i) {
    if (!s->tiles.col[i])
      continue;
    const float x0 = (float)(i % MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_COLS / 2);
    const float y0 = (float)(i / MT_EDITOR_TILE_COLS - MT_EDITOR_TILE_ROWS / 2);
    const MtVec2 p0 = {x0, y0};
    const MtVec2 p1 = {x0 + 1.0f, y0};
    const MtVec2 p2 = {x0 + 1.0f, y0 + 1.0f};
    const MtVec2 p3 = {x0, y0 + 1.0f};
    out[count++] = (MtOccluder2){p0, p1};
    out[count++] = (MtOccluder2){p1, p2};
    out[count++] = (MtOccluder2){p2, p3};
    out[count++] = (MtOccluder2){p3, p0};
  }
  return count;
}

static MtColor hex_to_linear_rgb(uint32_t hex) {
  return (MtColor){(float)((hex >> 16) & 0xFFU) / 255.0f,
                   (float)((hex >> 8) & 0xFFU) / 255.0f,
                   (float)(hex & 0xFFU) / 255.0f, 1.0f};
}

MtColor studio_shader_grade_color(MtColor in, StudioShaderPreset preset,
                                  float strength) {
  const float st = SDL_clamp(strength, 0.0f, 1.0f);
  if (preset == STUDIO_SHADER_NONE || st <= 0.001f)
    return in;
  MtColor graded = in;
  const float luma = in.r * 0.299f + in.g * 0.587f + in.b * 0.114f;
  switch (preset) {
  case STUDIO_SHADER_VIGNETTE:
    graded.r = SDL_clamp((in.r - 0.5f) * 1.12f + 0.5f, 0.0f, 1.0f);
    graded.g = SDL_clamp((in.g - 0.5f) * 1.12f + 0.5f, 0.0f, 1.0f);
    graded.b = SDL_clamp((in.b - 0.5f) * 1.14f + 0.5f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_SUNSET:
    graded.r = SDL_clamp(in.r * 1.18f + 0.04f, 0.0f, 1.0f);
    graded.g = SDL_clamp(in.g * 0.94f + 0.02f, 0.0f, 1.0f);
    graded.b = SDL_clamp(in.b * 0.74f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_NIGHT:
    graded.r = SDL_clamp(in.r * 0.68f, 0.0f, 1.0f);
    graded.g = SDL_clamp(in.g * 0.80f, 0.0f, 1.0f);
    graded.b = SDL_clamp(in.b * 1.18f + 0.05f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_SEPIA:
    graded.r = SDL_clamp(luma * 1.12f + 0.06f, 0.0f, 1.0f);
    graded.g = SDL_clamp(luma * 0.96f + 0.02f, 0.0f, 1.0f);
    graded.b = SDL_clamp(luma * 0.72f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_NOIR: {
    const float c = SDL_clamp((luma - 0.5f) * 1.35f + 0.5f, 0.0f, 1.0f);
    graded.r = c;
    graded.g = c;
    graded.b = c;
    break;
  }
  case STUDIO_SHADER_BLOOM:
    graded.r =
        SDL_clamp(in.r * 1.12f + (luma > 0.65f ? 0.14f : 0.0f), 0.0f, 1.0f);
    graded.g =
        SDL_clamp(in.g * 1.12f + (luma > 0.65f ? 0.14f : 0.0f), 0.0f, 1.0f);
    graded.b =
        SDL_clamp(in.b * 1.12f + (luma > 0.65f ? 0.14f : 0.0f), 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_CRT:
    graded.r = SDL_clamp(in.r * 0.94f, 0.0f, 1.0f);
    graded.g = SDL_clamp(in.g * 0.96f, 0.0f, 1.0f);
    graded.b = SDL_clamp(in.b * 0.98f, 0.0f, 1.0f);
    break;
  case STUDIO_SHADER_NONE:
  default:
    return in;
  }
  return (MtColor){in.r + (graded.r - in.r) * st, in.g + (graded.g - in.g) * st,
                   in.b + (graded.b - in.b) * st, in.a};
}

MtColor studio_lighting_sample_point(const Studio *s,
                                     const MtEditorScene *scene, MtVec2 point,
                                     const MtOccluder2 *occluders,
                                     size_t occ_count) {
  if (!s)
    return (MtColor){1.0f, 1.0f, 1.0f, 1.0f};
  const StudioLightingState *st = &s->lighting;
  MtColor acc = {1.0f, 1.0f, 1.0f, 1.0f};
  if (st->enabled) {
    const MtColor amb_col = hex_to_linear_rgb(st->ambient_hex);
    const float amb = SDL_clamp(st->ambient, 0.05f, 1.0f);
    acc.r = amb_col.r * amb;
    acc.g = amb_col.g * amb;
    acc.b = amb_col.b * amb;
    for (int i = 0; i < st->count; ++i) {
      const StudioLight *l = &st->lights[i];
      if (!l->enabled || l->intensity <= 0.001f)
        continue;
      const MtColor lc = hex_to_linear_rgb(l->color_hex);
      float level = 0.0f;
      if (l->kind == STUDIO_LIGHT_DIRECTIONAL) {
        level = l->intensity * 0.75f;
      } else {
        const MtLight2 ml = {.position = studio_light_world_pos(l, scene),
                             .radius = fmaxf(0.25f, l->radius),
                             .intensity = l->intensity};
        const bool use_occ = st->shadows_enabled && l->cast_shadows &&
                             occluders && occ_count > 0;
        if (mt_light2_sample(ml, point, use_occ ? occluders : NULL,
                             use_occ ? occ_count : 0, &level) != MT_SUCCESS)
          level = 0.0f;
        if (use_occ && level <= 0.0001f && st->shadow_strength < 0.999f) {
          float unocc = 0.0f;
          if (mt_light2_sample(ml, point, NULL, 0, &unocc) == MT_SUCCESS)
            level = unocc * (1.0f - SDL_clamp(st->shadow_strength, 0.0f, 1.0f));
        }
        if (level > 0.0001f) {
          const StudioSpriteMaterial mat = {
              .roughness = 0.65f, .metallic = 0.1f, .emissive = 0.0f};
          const MtColor nsh = studio_light2d_normal_shade(
              (MtColor){1.0f, 1.0f, 1.0f, 1.0f},
              (StudioNormal3){0.0f, 0.12f, 0.99f},
              point, ml.position, 1.2f, ml.radius, lc, level, &mat);
          acc.r += nsh.r;
          acc.g += nsh.g;
          acc.b += nsh.b;
          continue;
        }
      }
      acc.r += lc.r * level;
      acc.g += lc.g * level;
      acc.b += lc.b * level;
    }
    acc.r = SDL_clamp(acc.r, 0.04f, 1.0f);
    acc.g = SDL_clamp(acc.g, 0.04f, 1.0f);
    acc.b = SDL_clamp(acc.b, 0.04f, 1.0f);
  }
  return studio_shader_grade_color(acc, st->shader_preset, st->shader_strength);
}

int studio_lighting_load(StudioLightingState *st, const char *scene_path) {
  if (!st || !scene_path || !scene_path[0])
    return -1;
  char path[1024];
  if (SDL_snprintf(path, sizeof(path), "%s.lighting", scene_path) >=
      (int)sizeof(path))
    return -1;
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return 0;
  char line[256];
  if (!fgets(line, sizeof(line), fp) ||
      SDL_strncmp(line, "mathot-lighting-v1", 18) != 0 ||
      (line[18] != '\n' && line[18] != '\r' && line[18] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioLightingState loaded = studio_lighting_defaults();
  int expected_lights = -1;
  bool ok = true;
  while (ok && fgets(line, sizeof(line), fp)) {
    size_t len = SDL_strlen(line);
    while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
      line[--len] = '\0';
    if (len == 0)
      continue;
    if (SDL_strncmp(line, "enabled=", 8) == 0) {
      int v = -1;
      if (sscanf(line + 8, "%d", &v) != 1 || (v != 0 && v != 1)) {
        ok = false;
        break;
      }
      loaded.enabled = v != 0;
    } else if (SDL_strncmp(line, "ambient=", 8) == 0) {
      float a = 0.0f;
      unsigned hex = 0;
      if (sscanf(line + 8, "%f %x", &a, &hex) != 2 || !isfinite(a) ||
          a < 0.05f || a > 1.0f || hex > 0xFFFFFFU) {
        ok = false;
        break;
      }
      loaded.ambient = a;
      loaded.ambient_hex = (uint32_t)hex;
    } else if (SDL_strncmp(line, "shadows=", 8) == 0) {
      int en = -1;
      float s_str = 0.0f;
      if (sscanf(line + 8, "%d %f", &en, &s_str) != 2 || (en != 0 && en != 1) ||
          !isfinite(s_str) || s_str < 0.0f || s_str > 1.0f) {
        ok = false;
        break;
      }
      loaded.shadows_enabled = en != 0;
      loaded.shadow_strength = s_str;
    } else if (SDL_strncmp(line, "shader=", 7) == 0) {
      int pr = -1, gpu = -1;
      float s_str = 0.0f;
      if (sscanf(line + 7, "%d %f %d", &pr, &s_str, &gpu) != 3 || pr < 0 ||
          pr >= STUDIO_SHADER_COUNT || !isfinite(s_str) || s_str < 0.0f ||
          s_str > 1.0f || (gpu != 0 && gpu != 1)) {
        ok = false;
        break;
      }
      loaded.shader_preset = (StudioShaderPreset)pr;
      loaded.shader_strength = s_str;
      loaded.gpu_post_fx = gpu != 0;
    } else if (SDL_strncmp(line, "lights=", 7) == 0) {
      int n = -1;
      if (expected_lights >= 0 || sscanf(line + 7, "%d", &n) != 1 || n < 0 ||
          n > 10000) {
        ok = false;
        break;
      }
      expected_lights = n;
    } else if (SDL_strncmp(line, "light|", 6) == 0) {
      unsigned long long nid = 0;
      int kind_i = -1, cast_i = -1, en_i = -1;
      float px = 0.0f, py = 0.0f, rad = 0.0f, inten = 0.0f;
      unsigned hex = 0;
      if (sscanf(line + 6, "%llu|%d|%f|%f|%f|%f|%x|%d|%d", &nid, &kind_i, &px,
                 &py, &rad, &inten, &hex, &cast_i, &en_i) != 9 ||
          (kind_i != 0 && kind_i != 1) || !isfinite(px) || !isfinite(py) ||
          !isfinite(rad) || !isfinite(inten) || rad < 0.25f || rad > 50.0f ||
          inten < 0.0f || inten > 3.0f || hex > 0xFFFFFFU ||
          (cast_i != 0 && cast_i != 1) || (en_i != 0 && en_i != 1)) {
        ok = false;
        break;
      }
      StudioLight l = {.node_id = (uint64_t)nid,
                       .kind = (StudioLightKind)kind_i,
                       .position = {px, py},
                       .radius = rad,
                       .intensity = inten,
                       .color_hex = (uint32_t)hex,
                       .cast_shadows = cast_i != 0,
                       .enabled = en_i != 0};
      if (studio_lighting_add(&loaded, l) < 0) {
        ok = false;
        break;
      }
    } else {
      ok = false;
      break;
    }
  }
  fclose(fp);
  if (!ok || (expected_lights >= 0 && loaded.count != expected_lights)) {
    studio_lighting_free(&loaded);
    return -1;
  }
  studio_lighting_move(st, &loaded);
  return 1;
}

