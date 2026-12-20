#include <math.h>
#include <mathot/noise.h>

static uint32_t hash2d(int32_t ix, int32_t iy, uint32_t seed) {
  uint32_t h = seed ^ ((uint32_t)ix * UINT32_C(374761393)) ^
               ((uint32_t)iy * UINT32_C(668265263));
  h = (h ^ (h >> 13U)) * UINT32_C(1274126177);
  return h ^ (h >> 16U);
}

static float hash_unit(int32_t ix, int32_t iy, uint32_t seed) {
  const uint32_t h = hash2d(ix, iy, seed) & UINT32_C(0x00FFFFFF);
  return (float)h / 16777215.0F;
}

static float smoothstep01(float t) { return t * t * (3.0F - (2.0F * t)); }

static uint8_t lerp_u8(uint8_t a, uint8_t b, float t) {
  const float f = (float)a + (((float)b - (float)a) * t);
  if (f <= 0.0F) {
    return 0U;
  }
  if (f >= 255.0F) {
    return 255U;
  }
  return (uint8_t)(f + 0.5F);
}

static bool valid_tex_desc(MtProcTexDesc desc) {
  if (desc.width == 0U || desc.height == 0U || !desc.rgba_out) {
    return false;
  }
  const size_t pixels = (size_t)desc.width * (size_t)desc.height;
  if (pixels / (size_t)desc.width != (size_t)desc.height) {
    return false;
  }
  if (pixels > (SIZE_MAX / 4U)) {
    return false;
  }
  return desc.rgba_size >= (pixels * 4U);
}

float mt_noise_value2(MtNoise2Spec spec) {
  if (!isfinite(spec.pos.x) || !isfinite(spec.pos.y)) {
    return 0.0F;
  }
  const float fx = floorf(spec.pos.x);
  const float fy = floorf(spec.pos.y);
  const int32_t ix = (int32_t)fx;
  const int32_t iy = (int32_t)fy;
  const float tx = smoothstep01(spec.pos.x - fx);
  const float ty = smoothstep01(spec.pos.y - fy);

  const float v00 = hash_unit(ix, iy, spec.seed);
  const float v10 = hash_unit(ix + 1, iy, spec.seed);
  const float v01 = hash_unit(ix, iy + 1, spec.seed);
  const float v11 = hash_unit(ix + 1, iy + 1, spec.seed);

  const float bottom = v00 + ((v10 - v00) * tx);
  const float top = v01 + ((v11 - v01) * tx);
  return bottom + ((top - bottom) * ty);
}

float mt_noise_fbm2(MtFbm2Spec spec) {
  if (!isfinite(spec.pos.x) || !isfinite(spec.pos.y) || spec.octaves == 0U ||
      spec.octaves > 12U || !isfinite(spec.lacunarity) ||
      spec.lacunarity <= 0.0F || !isfinite(spec.gain) || spec.gain <= 0.0F ||
      spec.gain > 1.0F) {
    return 0.0F;
  }
  float sum = 0.0F;
  float norm = 0.0F;
  float freq = 1.0F;
  float amp = 1.0F;
  for (uint32_t i = 0U; i < spec.octaves; ++i) {
    const MtNoise2Spec sample = {
        .seed = spec.seed + (i * UINT32_C(1013904223)),
        .pos = {spec.pos.x * freq, spec.pos.y * freq},
    };
    sum += mt_noise_value2(sample) * amp;
    norm += amp;
    freq *= spec.lacunarity;
    amp *= spec.gain;
  }
  return norm > 0.0F ? (sum / norm) : 0.0F;
}

MtResult mt_proc_tex_checker(MtProcTexDesc desc, MtCheckerSpec spec) {
  if (!valid_tex_desc(desc) || spec.cell_size == 0U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (uint32_t y = 0U; y < desc.height; ++y) {
    const uint32_t cy = y / spec.cell_size;
    for (uint32_t x = 0U; x < desc.width; ++x) {
      const uint32_t cx = x / spec.cell_size;
      const MtRgba8 c = ((cx + cy) & 1U) == 0U ? spec.color_a : spec.color_b;
      const size_t idx = (((size_t)y * (size_t)desc.width) + (size_t)x) * 4U;
      desc.rgba_out[idx + 0U] = c.r;
      desc.rgba_out[idx + 1U] = c.g;
      desc.rgba_out[idx + 2U] = c.b;
      desc.rgba_out[idx + 3U] = c.a;
    }
  }
  return MT_SUCCESS;
}

MtResult mt_proc_tex_noise(MtProcTexDesc desc, MtNoiseTexSpec spec) {
  if (!valid_tex_desc(desc) || !isfinite(spec.scale) || spec.scale <= 0.0F ||
      spec.octaves == 0U || spec.octaves > 12U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float inv_w = 1.0F / (float)desc.width;
  const float inv_h = 1.0F / (float)desc.height;
  for (uint32_t y = 0U; y < desc.height; ++y) {
    for (uint32_t x = 0U; x < desc.width; ++x) {
      const MtFbm2Spec fbm = {
          .seed = spec.seed,
          .pos = {(float)x * inv_w * spec.scale, (float)y * inv_h * spec.scale},
          .octaves = spec.octaves,
          .lacunarity = 2.0F,
          .gain = 0.5F,
      };
      const float t = mt_noise_fbm2(fbm);
      const size_t idx = (((size_t)y * (size_t)desc.width) + (size_t)x) * 4U;
      desc.rgba_out[idx + 0U] = lerp_u8(spec.low.r, spec.high.r, t);
      desc.rgba_out[idx + 1U] = lerp_u8(spec.low.g, spec.high.g, t);
      desc.rgba_out[idx + 2U] = lerp_u8(spec.low.b, spec.high.b, t);
      desc.rgba_out[idx + 3U] = lerp_u8(spec.low.a, spec.high.a, t);
    }
  }
  return MT_SUCCESS;
}
