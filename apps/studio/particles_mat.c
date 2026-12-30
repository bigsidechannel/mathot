#include "engine_systems.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint64_t pt_fnv(uint64_t h, const void *data, size_t n) {
  const unsigned char *p = (const unsigned char *)data;
  for (size_t i = 0; i < n; ++i) {
    h ^= (uint64_t)p[i];
    h *= 1099511628211ULL;
  }
  return h;
}

static float pt_rand01(uint32_t *state) {
  uint32_t x = *state ? *state : 0xA3C59AC3U;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *state = x;
  return (float)(x & 0xFFFFFFU) / 16777215.0f;
}

static float clamp01(float v) {
  if (!isfinite(v) || v < 0.0f)
    return 0.0f;
  if (v > 1.0f)
    return 1.0f;
  return v;
}

void studio_particles_init(StudioParticleBank *b, int pool_cap) {
  if (!b)
    return;
  memset(b, 0, sizeof *b);
  if (pool_cap <= 0)
    pool_cap = 256;
  b->pool = SDL_calloc((size_t)pool_cap, sizeof(StudioParticle));
  b->pool_capacity = b->pool ? pool_cap : 0;
  b->rng_state = 0x13579BDFU;
}

void studio_particles_clear(StudioParticleBank *b) {
  if (!b)
    return;
  b->emitter_count = 0;
  b->active_count = 0;
  if (b->pool && b->pool_capacity > 0)
    memset(b->pool, 0, (size_t)b->pool_capacity * sizeof(StudioParticle));
}

void studio_particles_free(StudioParticleBank *b) {
  if (!b)
    return;
  SDL_free(b->emitters);
  SDL_free(b->pool);
  memset(b, 0, sizeof *b);
}

bool studio_particles_copy(StudioParticleBank *dst,
                           const StudioParticleBank *src) {
  if (!dst || !src)
    return false;
  if (dst == src)
    return true;
  if (!dst->pool || dst->pool_capacity <= 0)
    studio_particles_init(dst,
                          src->pool_capacity > 0 ? src->pool_capacity : 256);
  else
    studio_particles_clear(dst);
  if (src->emitter_count > 0) {
    if (src->emitter_count > dst->emitter_capacity) {
      StudioParticleEmitter *next =
          SDL_realloc(dst->emitters, (size_t)src->emitter_count *
                                         sizeof(StudioParticleEmitter));
      if (!next)
        return false;
      dst->emitters = next;
      dst->emitter_capacity = src->emitter_count;
    }
    memcpy(dst->emitters, src->emitters,
           (size_t)src->emitter_count * sizeof(StudioParticleEmitter));
    dst->emitter_count = src->emitter_count;
  }
  dst->rng_state = src->rng_state ? src->rng_state : 0x13579BDFU;
  return true;
}

StudioParticleEmitter studio_particle_preset(StudioParticlePreset preset) {
  StudioParticleEmitter e = {.preset = preset,
                             .rate = 24.0f,
                             .lifetime = 0.8f,
                             .speed_min = 1.0f,
                             .speed_max = 3.0f,
                             .angle_min_deg = 70.0f,
                             .angle_max_deg = 110.0f,
                             .gravity = {0.0f, 1.0f},
                             .size_start = 0.25f,
                             .size_end = 0.05f,
                             .color_start_hex = 0xFF9933U,
                             .color_end_hex = 0xAA2200U,
                             .looping = true,
                             .enabled = true};
  if (preset == STUDIO_PARTICLE_SMOKE) {
    e.rate = 12.0f;
    e.lifetime = 1.8f;
    e.speed_min = 0.4f;
    e.speed_max = 1.0f;
    e.size_start = 0.2f;
    e.size_end = 0.8f;
    e.color_start_hex = 0x888888U;
    e.color_end_hex = 0x333333U;
  } else if (preset == STUDIO_PARTICLE_SPARKS) {
    e.rate = 40.0f;
    e.lifetime = 0.45f;
    e.speed_min = 3.0f;
    e.speed_max = 6.5f;
    e.angle_min_deg = 0.0f;
    e.angle_max_deg = 360.0f;
    e.gravity = (MtVec2){0.0f, -9.8f};
    e.color_start_hex = 0xFFEE66U;
    e.color_end_hex = 0xFF6600U;
  } else if (preset == STUDIO_PARTICLE_RAIN) {
    e.rate = 60.0f;
    e.lifetime = 1.0f;
    e.speed_min = 7.0f;
    e.speed_max = 9.0f;
    e.angle_min_deg = 255.0f;
    e.angle_max_deg = 265.0f;
    e.gravity = (MtVec2){0.0f, -4.0f};
    e.color_start_hex = 0x88CCFFU;
    e.color_end_hex = 0x4488CCU;
  } else if (preset == STUDIO_PARTICLE_EXPLOSION) {
    e.rate = 0.0f;
    e.lifetime = 0.6f;
    e.speed_min = 2.0f;
    e.speed_max = 8.0f;
    e.angle_min_deg = 0.0f;
    e.angle_max_deg = 360.0f;
    e.gravity = (MtVec2){0.0f, -2.0f};
    e.looping = false;
    e.color_start_hex = 0xFFFFAAU;
    e.color_end_hex = 0xCC2200U;
  }
  return e;
}

int studio_particles_add_emitter(StudioParticleBank *b,
                                 StudioParticleEmitter e) {
  if (!b)
    return -1;
  if (b->emitter_count >= b->emitter_capacity) {
    int cap = b->emitter_capacity > 0 ? b->emitter_capacity * 2 : 8;
    StudioParticleEmitter *next =
        SDL_realloc(b->emitters, (size_t)cap * sizeof(StudioParticleEmitter));
    if (!next)
      return -1;
    b->emitters = next;
    b->emitter_capacity = cap;
  }
  b->emitters[b->emitter_count] = e;
  return b->emitter_count++;
}

static void spawn_one(StudioParticleBank *b, const StudioParticleEmitter *e) {
  if (!b->pool || b->pool_capacity <= 0)
    return;
  for (int i = 0; i < b->pool_capacity; ++i) {
    if (!b->pool[i].alive) {
      const float r_ang = pt_rand01(&b->rng_state);
      const float r_spd = pt_rand01(&b->rng_state);
      const float deg =
          e->angle_min_deg + (e->angle_max_deg - e->angle_min_deg) * r_ang;
      const float rad = deg * 3.14159265f / 180.0f;
      const float spd = e->speed_min + (e->speed_max - e->speed_min) * r_spd;
      b->pool[i] =
          (StudioParticle){.pos = e->pos,
                           .vel = {cosf(rad) * spd, sinf(rad) * spd},
                           .gravity = e->gravity,
                           .age = 0.0f,
                           .lifetime = e->lifetime > 0.01f ? e->lifetime : 0.5f,
                           .size_start = e->size_start,
                           .size_end = e->size_end,
                           .color_start = e->color_start_hex,
                           .color_end = e->color_end_hex,
                           .preset = e->preset,
                           .alive = true};
      b->active_count++;
      return;
    }
  }
}

void studio_particles_burst(StudioParticleBank *b, int emitter_idx, int count) {
  if (!b || emitter_idx < 0 || emitter_idx >= b->emitter_count || count <= 0)
    return;
  for (int i = 0; i < count; ++i)
    spawn_one(b, &b->emitters[emitter_idx]);
}

void studio_particles_step(StudioParticleBank *b, float dt) {
  if (!b || !isfinite(dt) || dt <= 0.0f)
    return;
  for (int i = 0; i < b->emitter_count; ++i) {
    StudioParticleEmitter *e = &b->emitters[i];
    if (!e->enabled || !e->looping || e->rate <= 0.0f)
      continue;
    e->spawn_accum += e->rate * dt;
    while (e->spawn_accum >= 1.0f) {
      spawn_one(b, e);
      e->spawn_accum -= 1.0f;
    }
  }
  int alive = 0;
  for (int i = 0; i < b->pool_capacity; ++i) {
    StudioParticle *p = &b->pool[i];
    if (!p->alive)
      continue;
    p->age += dt;
    if (p->age >= p->lifetime) {
      p->alive = false;
      continue;
    }
    p->vel.x += p->gravity.x * dt;
    p->vel.y += p->gravity.y * dt;
    p->pos.x += p->vel.x * dt;
    p->pos.y += p->vel.y * dt;
    alive++;
  }
  b->active_count = alive;
}

uint64_t studio_particles_hash(const StudioParticleBank *b, uint64_t seed) {
  if (!b)
    return seed;
  uint64_t h = pt_fnv(seed, &b->emitter_count, sizeof b->emitter_count);
  for (int i = 0; i < b->emitter_count; ++i)
    h = pt_fnv(h, &b->emitters[i], sizeof b->emitters[i]);
  return h;
}

bool studio_particles_write_fp(const StudioParticleBank *b, FILE *fp) {
  if (!b || !fp)
    return false;
  bool ok =
      fprintf(fp, "mathot-particles-v1\ncount=%d\n", b->emitter_count) >= 0;
  for (int i = 0; ok && i < b->emitter_count; ++i) {
    const StudioParticleEmitter *e = &b->emitters[i];
    ok = fprintf(fp,
                 "emitter=%u %d %.3f %.3f %.2f %.3f %.2f %.2f %.1f %.1f %.2f "
                 "%.2f %.3f %.3f %06X %06X %d %d\n",
                 e->node_id, (int)e->preset, (double)e->pos.x, (double)e->pos.y,
                 (double)e->rate, (double)e->lifetime, (double)e->speed_min,
                 (double)e->speed_max, (double)e->angle_min_deg,
                 (double)e->angle_max_deg, (double)e->gravity.x,
                 (double)e->gravity.y, (double)e->size_start,
                 (double)e->size_end, e->color_start_hex & 0xFFFFFFU,
                 e->color_end_hex & 0xFFFFFFU, e->looping ? 1 : 0,
                 e->enabled ? 1 : 0) >= 0;
  }
  return ok;
}

bool studio_particles_save(const StudioParticleBank *b,
                           const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return false;
  char dst[1100], tmp[1120];
  if (SDL_snprintf(dst, sizeof dst, "%s.particles", scene_path) >=
          (int)sizeof dst ||
      SDL_snprintf(tmp, sizeof tmp, "%s.tmp", dst) >= (int)sizeof tmp)
    return false;
  FILE *fp = fopen(tmp, "wb");
  if (!fp)
    return false;
  bool ok = studio_particles_write_fp(b, fp);
  if (ok && fflush(fp) != 0)
    ok = false;
  if (fclose(fp) != 0)
    ok = false;
  if (!ok) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  if (!SDL_RenamePath(tmp, dst)) {
    (void)SDL_RemovePath(tmp);
    return false;
  }
  return true;
}

int studio_particles_load(StudioParticleBank *b, const char *scene_path) {
  if (!b || !scene_path || !scene_path[0])
    return -1;
  char src[1100];
  if (SDL_snprintf(src, sizeof src, "%s.particles", scene_path) >=
      (int)sizeof src)
    return -1;
  FILE *fp = fopen(src, "rb");
  if (!fp)
    return 0;
  char line[512];
  if (!fgets(line, sizeof line, fp) ||
      strncmp(line, "mathot-particles-v1", 19) != 0 ||
      (line[19] != '\n' && line[19] != '\r' && line[19] != '\0')) {
    fclose(fp);
    return -1;
  }
  StudioParticleBank parsed;
  studio_particles_init(&parsed, b->pool_capacity > 0 ? b->pool_capacity : 256);
  bool ok = true;
  while (ok && fgets(line, sizeof line, fp)) {
    if (line[0] == '\n' || line[0] == '\r' || line[0] == '#' ||
        strncmp(line, "count=", 6) == 0)
      continue;
    if (strncmp(line, "emitter=", 8) == 0) {
      StudioParticleEmitter e = {0};
      int pr = 0, lp = 0, en = 0;
      unsigned cs = 0, ce = 0;
      if (sscanf(line + 8,
                 "%u %d %f %f %f %f %f %f %f %f %f %f %f %f %X %X %d %d",
                 &e.node_id, &pr, &e.pos.x, &e.pos.y, &e.rate, &e.lifetime,
                 &e.speed_min, &e.speed_max, &e.angle_min_deg, &e.angle_max_deg,
                 &e.gravity.x, &e.gravity.y, &e.size_start, &e.size_end, &cs,
                 &ce, &lp, &en) != 18 ||
          pr < 0 || pr >= STUDIO_PARTICLE_PRESET_COUNT) {
        ok = false;
      } else {
        e.preset = (StudioParticlePreset)pr;
        e.color_start_hex = cs;
        e.color_end_hex = ce;
        e.looping = lp != 0;
        e.enabled = en != 0;
        ok = studio_particles_add_emitter(&parsed, e) >= 0;
      }
    } else {
      ok = false;
    }
  }
  fclose(fp);
  if (!ok) {
    studio_particles_free(&parsed);
    return -1;
  }
  studio_particles_free(b);
  *b = parsed;
  return 1;
}

MtColor studio_light2d_normal_shade(MtColor albedo, StudioNormal3 normal_ts,
                                    MtVec2 frag_pos, MtVec2 light_pos,
                                    float light_z, float radius,
                                    MtColor light_color, float intensity,
                                    const StudioSpriteMaterial *mat) {
  const float nlen =
      sqrtf(normal_ts.x * normal_ts.x + normal_ts.y * normal_ts.y +
            normal_ts.z * normal_ts.z);
  const StudioNormal3 N =
      nlen > 1e-6f ? (StudioNormal3){normal_ts.x / nlen, normal_ts.y / nlen,
                                     normal_ts.z / nlen}
                   : (StudioNormal3){0.0f, 0.0f, 1.0f};
  const float dx = light_pos.x - frag_pos.x;
  const float dy = light_pos.y - frag_pos.y;
  const float dz = light_z > 0.01f ? light_z : 0.5f;
  const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
  const float atten =
      (radius > 0.0f && dist < radius) ? (1.0f - dist / radius) : 0.0f;
  const StudioNormal3 L = {dx / dist, dy / dist, dz / dist};
  float ndl = N.x * L.x + N.y * L.y + N.z * L.z;
  if (ndl < 0.0f)
    ndl = 0.0f;

  /* Half-vector with view = (0, 0, 1) for 2D orthographic Blinn-Phong */
  const float hx = L.x;
  const float hy = L.y;
  const float hz = L.z + 1.0f;
  const float hlen = sqrtf(hx * hx + hy * hy + hz * hz);
  float ndh = hlen > 1e-6f ? (N.x * hx + N.y * hy + N.z * hz) / hlen : 0.0f;
  if (ndh < 0.0f)
    ndh = 0.0f;
  const float rough = mat ? clamp01(mat->roughness) : 0.5f;
  const float shininess = 4.0f + (1.0f - rough) * 60.0f;
  const float spec =
      powf(ndh, shininess) * (mat ? (0.2f + 0.8f * mat->metallic) : 0.25f);
  const float emissive = mat ? clamp01(mat->emissive) : 0.0f;
  const float power = atten * intensity;

  MtColor out;
  out.r = clamp01(albedo.r * (emissive + light_color.r * ndl * power) +
                  light_color.r * spec * power);
  out.g = clamp01(albedo.g * (emissive + light_color.g * ndl * power) +
                  light_color.g * spec * power);
  out.b = clamp01(albedo.b * (emissive + light_color.b * ndl * power) +
                  light_color.b * spec * power);
  out.a = albedo.a;
  return out;
}
