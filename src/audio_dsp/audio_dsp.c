#include <math.h>
#include <mathot/audio_dsp.h>

static float clamp01(float v) {
  if (v < 0.0F) {
    return 0.0F;
  }
  if (v > 1.0F) {
    return 1.0F;
  }
  return v;
}

MtResult mt_audio_spatial_gains(const MtSpatialListener *listener,
                                const MtSpatialSource *source,
                                MtStereoGains *out) {
  if (!listener || !source || !out || !isfinite(source->ref_dist) ||
      source->ref_dist <= 0.0F || !isfinite(source->max_dist) ||
      source->max_dist <= source->ref_dist || !isfinite(source->rolloff) ||
      source->rolloff < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec2 right = {0};
  if (mt_vec2_normalize(listener->right, &right) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const MtVec2 delta = mt_vec2_sub(source->position, listener->position);
  const float dist_sq = (delta.x * delta.x) + (delta.y * delta.y);
  if (!isfinite(dist_sq)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float dist = sqrtf(dist_sq);

  float atten = 1.0F;
  if (dist >= source->max_dist) {
    atten = 0.0F;
  } else if (dist > source->ref_dist) {
    const float denom =
        source->ref_dist + (source->rolloff * (dist - source->ref_dist));
    atten = denom > 1e-6F ? clamp01(source->ref_dist / denom) : 0.0F;
  }

  float pan = 0.0F;
  if (dist > 1e-6F) {
    const MtVec2 dir = {delta.x / dist, delta.y / dist};
    pan = (dir.x * right.x) + (dir.y * right.y);
    if (pan < -1.0F) {
      pan = -1.0F;
    } else if (pan > 1.0F) {
      pan = 1.0F;
    }
  }

  /* Sabit guc (constant-power) stereo dagitimi */
  const float angle = (pan + 1.0F) * 0.78539816F; /* [0 .. pi/2] */
  out->attenuation = atten;
  out->left = atten * cosf(angle);
  out->right = atten * sinf(angle);
  return MT_SUCCESS;
}

MtResult mt_audio_mixer_gain(const MtAudioMixer *mixer, MtAudioBus bus,
                             float *out_gain) {
  if (!mixer || !out_gain || !isfinite(mixer->master) ||
      !isfinite(mixer->music) || !isfinite(mixer->sfx) ||
      !isfinite(mixer->voice)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  float bus_gain = 0.0F;
  if (bus == MT_AUDIO_BUS_MUSIC) {
    bus_gain = mixer->music;
  } else if (bus == MT_AUDIO_BUS_SFX) {
    bus_gain = mixer->sfx;
  } else if (bus == MT_AUDIO_BUS_VOICE) {
    bus_gain = mixer->voice;
  } else {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (mixer->muted) {
    *out_gain = 0.0F;
    return MT_SUCCESS;
  }
  *out_gain = clamp01(mixer->master) * clamp01(bus_gain);
  return MT_SUCCESS;
}

MtResult mt_dsp_lowpass_init(MtLowpassSpec spec, MtLowpassFilter *out) {
  if (!out || !isfinite(spec.cutoff_hz) || spec.cutoff_hz <= 0.0F ||
      !isfinite(spec.sample_rate_hz) || spec.sample_rate_hz <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float dt = 1.0F / spec.sample_rate_hz;
  const float rc = 1.0F / (6.2831853F * spec.cutoff_hz);
  out->alpha = clamp01(dt / (rc + dt));
  out->state = 0.0F;
  return MT_SUCCESS;
}

MtResult mt_dsp_lowpass_apply(MtLowpassFilter *filter, float *samples,
                              size_t count) {
  if (!filter || (!samples && count > 0U) || !isfinite(filter->alpha) ||
      filter->alpha < 0.0F || filter->alpha > 1.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  float y = filter->state;
  const float a = filter->alpha;
  for (size_t i = 0; i < count; ++i) {
    y += a * (samples[i] - y);
    samples[i] = y;
  }
  filter->state = y;
  return MT_SUCCESS;
}

MtAudioBusMixer mt_audio_bus_mixer_default(void) {
  return (MtAudioBusMixer){
      .master = 1.0F,
      .muted = false,
      .buses =
          {
              [MT_AUDIO_BUS_MUSIC] = {.volume = 1.0F,
                                      .muted = false,
                                      .solo = false},
              [MT_AUDIO_BUS_SFX] = {.volume = 1.0F,
                                    .muted = false,
                                    .solo = false},
              [MT_AUDIO_BUS_VOICE] = {.volume = 1.0F,
                                      .muted = false,
                                      .solo = false},
          },
  };
}

MtResult mt_audio_bus_mixer_gain(const MtAudioBusMixer *mixer, MtAudioBus bus,
                                 float *out_gain) {
  if (!mixer || !out_gain ||
      (bus != MT_AUDIO_BUS_MUSIC && bus != MT_AUDIO_BUS_SFX &&
       bus != MT_AUDIO_BUS_VOICE) ||
      !isfinite(mixer->master)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  bool any_solo = false;
  for (int i = 0; i < MT_AUDIO_BUS_COUNT; ++i) {
    if (!isfinite(mixer->buses[i].volume)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (mixer->buses[i].solo) {
      any_solo = true;
    }
  }
  if (mixer->muted) {
    *out_gain = 0.0F;
    return MT_SUCCESS;
  }
  const MtAudioBusState *state = &mixer->buses[bus];
  if (state->muted || (any_solo && !state->solo)) {
    *out_gain = 0.0F;
    return MT_SUCCESS;
  }
  *out_gain = clamp01(mixer->master) * clamp01(state->volume);
  return MT_SUCCESS;
}
