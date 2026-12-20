#include <math.h>
#include <mathot/tween.h>

static float clamp01(float v) {
  if (v < 0.0F) {
    return 0.0F;
  }
  if (v > 1.0F) {
    return 1.0F;
  }
  return v;
}

static float next_signed_unit(uint64_t *state) {
  uint64_t x = *state;
  x ^= x << 13U;
  x ^= x >> 7U;
  x ^= x << 17U;
  *state = x;
  const uint32_t top = (uint32_t)(x >> 40U);
  return (((float)top / 8388607.5F) - 1.0F);
}

float mt_ease(MtEaseInput input) {
  const float x = clamp01(input.t);
  switch (input.kind) {
  case MT_EASE_IN_QUAD:
    return x * x;
  case MT_EASE_OUT_QUAD:
    return 1.0F - ((1.0F - x) * (1.0F - x));
  case MT_EASE_IN_OUT_QUAD:
    return x < 0.5F ? (2.0F * x * x)
                    : (1.0F - (powf((-2.0F * x) + 2.0F, 2.0F) * 0.5F));
  case MT_EASE_IN_CUBIC:
    return x * x * x;
  case MT_EASE_OUT_CUBIC: {
    const float u = 1.0F - x;
    return 1.0F - (u * u * u);
  }
  case MT_EASE_IN_OUT_CUBIC:
    return x < 0.5F ? (4.0F * x * x * x)
                    : (1.0F - (powf((-2.0F * x) + 2.0F, 3.0F) * 0.5F));
  case MT_EASE_IN_SINE:
    return 1.0F - cosf(x * 1.5707963F);
  case MT_EASE_OUT_SINE:
    return sinf(x * 1.5707963F);
  case MT_EASE_IN_OUT_SINE:
    return -0.5F * (cosf(3.1415926F * x) - 1.0F);
  case MT_EASE_OUT_BACK: {
    const float c1 = 1.70158F;
    const float c3 = c1 + 1.0F;
    const float u = x - 1.0F;
    return 1.0F + (c3 * u * u * u) + (c1 * u * u);
  }
  case MT_EASE_OUT_BOUNCE: {
    const float n1 = 7.5625F;
    const float d1 = 2.75F;
    if (x < (1.0F / d1)) {
      return n1 * x * x;
    }
    if (x < (2.0F / d1)) {
      const float u = x - (1.5F / d1);
      return (n1 * u * u) + 0.75F;
    }
    if (x < (2.5F / d1)) {
      const float u = x - (2.25F / d1);
      return (n1 * u * u) + 0.9375F;
    }
    const float u = x - (2.625F / d1);
    return (n1 * u * u) + 0.984375F;
  }
  case MT_EASE_LINEAR:
  default:
    return x;
  }
}

MtResult mt_tween_init(MtTweenSpec spec, MtTween *out) {
  if (!out || !isfinite(spec.from) || !isfinite(spec.to) ||
      !isfinite(spec.duration) || spec.duration <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtTween){
      .from = spec.from,
      .to = spec.to,
      .duration = spec.duration,
      .elapsed = 0.0F,
      .ease = spec.ease,
      .loop = spec.loop,
      .ping_pong = spec.ping_pong,
      .reverse = false,
      .finished = false,
  };
  return MT_SUCCESS;
}

MtResult mt_tween_step(MtTween *tween, float dt, float *out_value) {
  if (!tween || !out_value || !isfinite(dt) || dt < 0.0F ||
      !isfinite(tween->duration) || tween->duration <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!tween->finished) {
    tween->elapsed += dt;
    while (tween->elapsed >= tween->duration) {
      if (tween->loop) {
        tween->elapsed -= tween->duration;
        if (tween->ping_pong) {
          tween->reverse = !tween->reverse;
        }
      } else {
        tween->elapsed = tween->duration;
        tween->finished = true;
        break;
      }
    }
  }
  float norm = clamp01(tween->elapsed / tween->duration);
  if (tween->reverse) {
    norm = 1.0F - norm;
  }
  const float k = mt_ease((MtEaseInput){tween->ease, norm});
  *out_value = tween->from + ((tween->to - tween->from) * k);
  return MT_SUCCESS;
}

MtResult mt_camera_rig2_init(MtCamera2 base, MtCameraRig2 *out) {
  if (!out || !isfinite(base.position.x) || !isfinite(base.position.y) ||
      !isfinite(base.radians) || !isfinite(base.zoom) || base.zoom <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out = (MtCameraRig2){
      .base = base,
      .trauma = 0.0F,
      .decay_rate = 1.8F,
      .max_offset = 0.45F,
      .max_angle = 0.06F,
      .rng_state = UINT64_C(0x9E3779B97F4A7C15),
  };
  return MT_SUCCESS;
}

MtResult mt_camera_rig2_shake(MtCameraRig2 *rig, float trauma) {
  if (!rig || !isfinite(trauma) || trauma < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  rig->trauma = clamp01(rig->trauma + trauma);
  return MT_SUCCESS;
}

MtResult mt_camera_rig2_step(MtCameraRig2 *rig, MtCameraFollowSpec spec,
                             MtCamera2 *out_camera) {
  if (!rig || !out_camera || !isfinite(spec.target.x) ||
      !isfinite(spec.target.y) || !isfinite(spec.stiffness) ||
      spec.stiffness < 0.0F || !isfinite(spec.dt) || spec.dt < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float alpha = 1.0F - expf(-spec.stiffness * spec.dt);
  rig->base.position.x += (spec.target.x - rig->base.position.x) * alpha;
  rig->base.position.y += (spec.target.y - rig->base.position.y) * alpha;

  if (rig->trauma > 0.0F) {
    rig->trauma = clamp01(rig->trauma - (rig->decay_rate * spec.dt));
  }
  const float shake = rig->trauma * rig->trauma;
  MtCamera2 cam = rig->base;
  if (shake > 1e-6F) {
    cam.position.x +=
        next_signed_unit(&rig->rng_state) * rig->max_offset * shake;
    cam.position.y +=
        next_signed_unit(&rig->rng_state) * rig->max_offset * shake;
    cam.radians += next_signed_unit(&rig->rng_state) * rig->max_angle * shake;
  }
  *out_camera = cam;
  return MT_SUCCESS;
}
