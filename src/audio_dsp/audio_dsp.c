#include <math.h>
#include <mathot/audio_dsp.h>

static float clamp01(float v) {
  if (!isfinite(v) || v < 0.0F) {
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
  if (!listener || !source || !out || !isfinite(listener->position.x) ||
      !isfinite(listener->position.y) || !isfinite(source->position.x) ||
      !isfinite(source->position.y) || !isfinite(source->ref_dist) ||
      source->ref_dist <= 0.0F || !isfinite(source->max_dist) ||
      source->max_dist <= source->ref_dist || !isfinite(source->rolloff) ||
      source->rolloff < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec2 right = {0};
  if (mt_vec2_normalize(listener->right, &right) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const double dx = (double)source->position.x - (double)listener->position.x;
  const double dy = (double)source->position.y - (double)listener->position.y;
  const double dist = hypot(dx, dy);
  if (!isfinite(dist)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  double atten_d = 1.0;
  if (dist >= (double)source->max_dist) {
    atten_d = 0.0;
  } else if (dist > (double)source->ref_dist) {
    const double denom =
        (double)source->ref_dist +
        ((double)source->rolloff * (dist - (double)source->ref_dist));
    atten_d = (isfinite(denom) && denom > 1e-12)
                  ? ((double)source->ref_dist / denom)
                  : 0.0;
  }
  const float atten = clamp01((float)atten_d);

  double pan = 0.0;
  if (dist > 1e-12) {
    const double dir_x = dx / dist;
    const double dir_y = dy / dist;
    pan = (dir_x * (double)right.x) + (dir_y * (double)right.y);
    if (pan < -1.0) {
      pan = -1.0;
    } else if (pan > 1.0) {
      pan = 1.0;
    }
  }

  /* Sabit guc (constant-power) stereo dagitimi */
  const float angle =
      (float)((pan + 1.0) * 0.7853981633974483); /* [0 .. pi/2] */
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
  const double omega = 6.283185307179586 * (double)spec.cutoff_hz;
  const double sr = (double)spec.sample_rate_hz;
  out->alpha = clamp01((float)(omega / (omega + sr)));
  out->state = 0.0F;
  return MT_SUCCESS;
}

MtResult mt_dsp_lowpass_apply(MtLowpassFilter *filter, float *samples,
                              size_t count) {
  if (!filter || (!samples && count > 0U) || !isfinite(filter->alpha) ||
      filter->alpha < 0.0F || filter->alpha > 1.0F ||
      !isfinite(filter->state)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0; i < count; ++i) {
    if (!isfinite(samples[i])) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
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
