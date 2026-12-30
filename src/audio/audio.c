#include "backend.h"
#include <math.h>
#include <mathot/audio.h>
#include <stdlib.h>

typedef struct Voice {
  ma_decoder decoder;
  ma_sound sound;
  struct Voice *next;
  MtAsset owner;
  MtVoice handle;
  MtAudioBus bus;
  float base_volume;
  float attenuation;
  float pan;
} Voice;

struct MtAudio {
  ma_engine engine;
  MtResources *resources;
  Voice *voices;
  MtAudioMode mode;
  MtAudioBusMixer mixer;
};

static uint64_t next_voice = 1;

static MtResult audio_error(const char *operation, ma_result status) {
  return MT_FAIL(NULL, MT_ERROR_IO, "audio", operation,
                 ma_result_description(status));
}

static bool valid_bus(MtAudioBus bus) {
  return bus == MT_AUDIO_BUS_MUSIC || bus == MT_AUDIO_BUS_SFX ||
         bus == MT_AUDIO_BUS_VOICE;
}

static bool valid_unit(float v) {
  return isfinite(v) && v >= 0.0f && v <= 1.0f;
}

static bool valid_pan(float p) {
  return isfinite(p) && p >= -1.0f && p <= 1.0f;
}

static bool valid_mixer(const MtAudioBusMixer *m) {
  if (!m || !valid_unit(m->master))
    return false;
  for (int i = 0; i < MT_AUDIO_BUS_COUNT; ++i) {
    if (!valid_unit(m->buses[i].volume))
      return false;
  }
  return true;
}

static void apply_voice_volume(const MtAudio *audio, Voice *voice) {
  float bus_gain = 1.0f;
  if (mt_audio_bus_mixer_gain(&audio->mixer, voice->bus, &bus_gain) !=
      MT_SUCCESS)
    bus_gain = 0.0f;
  ma_sound_set_volume(&voice->sound,
                      voice->base_volume * voice->attenuation * bus_gain);
}

MtResult mt_audio_create(MtResources *resources, MtAudioMode mode,
                         MtAudio **out) {
  if (!resources || !out ||
      (mode != MT_AUDIO_DEVICE && mode != MT_AUDIO_OFFLINE))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "create",
                   "Invalid audio parameters");
  MtAudio *audio = calloc(1, sizeof(*audio));
  if (!audio)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "audio", "create",
                   "Cannot allocate audio engine");
  ma_engine_config config = ma_engine_config_init();
  config.sampleRate = 48000;
  config.channels = 2;
  config.noDevice = mode == MT_AUDIO_OFFLINE;
  ma_result status = ma_engine_init(&config, &audio->engine);
  if (status != MA_SUCCESS) {
    free(audio);
    return audio_error("ma_engine_init", status);
  }
  audio->mode = mode;
  audio->resources = resources;
  audio->mixer = mt_audio_bus_mixer_default();
  *out = audio;
  return MT_SUCCESS;
}

static Voice *find_voice(const MtAudio *audio, MtVoice handle) {
  if (audio)
    for (Voice *v = audio->voices; v; v = v->next)
      if (v->handle.id == handle.id)
        return v;
  return NULL;
}

static void remove_voice(MtAudio *audio, Voice **link) {
  Voice *v = *link;
  *link = v->next;
  // Veri kaynağı ve baytlar ses düğümü ayrıldıktan sonra bırakılır.
  ma_sound_uninit(&v->sound);
  ma_decoder_uninit(&v->decoder);
  mt_asset_release(audio->resources, v->owner);
  free(v);
}

void mt_audio_collect(MtAudio *audio) {
  if (!audio)
    return;
  Voice **link = &audio->voices;
  while (*link) {
    if (ma_sound_at_end(&(*link)->sound))
      remove_voice(audio, link);
    else
      link = &(*link)->next;
  }
}

void mt_audio_stop_all(MtAudio *audio) {
  if (!audio)
    return;
  while (audio->voices)
    remove_voice(audio, &audio->voices);
}

void mt_audio_destroy(MtAudio *audio) {
  if (!audio)
    return;
  mt_audio_stop_all(audio);
  ma_engine_uninit(&audio->engine);
  free(audio);
}

MtResult mt_audio_play_bus(MtAudio *audio, MtAsset asset, MtVoiceSpec spec,
                           MtVoice *out) {
  const MtBlob *blob = audio ? mt_asset_bytes(audio->resources, asset) : NULL;
  if (!blob || !out || !valid_bus(spec.bus) || !valid_unit(spec.volume) ||
      !valid_pan(spec.pan))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "play",
                   "Expected audio bytes, valid bus, volume, pan and output");
  Voice *v = next_voice ? calloc(1, sizeof(*v)) : NULL;
  if (!v)
    return MT_FAIL(NULL, MT_ERROR_OUT_OF_MEMORY, "audio", "play",
                   "Cannot allocate playback");
  MtResult result = mt_asset_retain(audio->resources, asset, &v->owner);
  if (result != MT_SUCCESS) {
    free(v);
    return result;
  }
  ma_decoder_config decoder = ma_decoder_config_init(ma_format_f32, 2, 48000);
  ma_result status =
      ma_decoder_init_memory(blob->bytes, blob->size, &decoder, &v->decoder);
  if (status == MA_SUCCESS) {
    status = ma_sound_init_from_data_source(&audio->engine, &v->decoder,
                                            MA_SOUND_FLAG_NO_SPATIALIZATION,
                                            NULL, &v->sound);
    if (status == MA_SUCCESS) {
      v->bus = spec.bus;
      v->base_volume = spec.volume;
      v->attenuation = 1.0f;
      v->pan = spec.pan;
      ma_sound_set_pan_mode(&v->sound, ma_pan_mode_balance);
      ma_sound_set_pan(&v->sound, spec.pan);
      apply_voice_volume(audio, v);
      ma_sound_set_looping(&v->sound, spec.loop);
      status = ma_sound_start(&v->sound);
      if (status == MA_SUCCESS) {
        v->handle.id = next_voice++;
        v->next = audio->voices;
        audio->voices = v;
        *out = v->handle;
        return MT_SUCCESS;
      }
      ma_sound_uninit(&v->sound);
    }
    ma_decoder_uninit(&v->decoder);
  }
  mt_asset_release(audio->resources, v->owner);
  free(v);
  return audio_error("play", status);
}

MtResult mt_audio_play(MtAudio *audio, MtAsset asset, MtPlayback playback,
                       MtVoice *out) {
  return mt_audio_play_bus(audio, asset,
                           (MtVoiceSpec){.bus = MT_AUDIO_BUS_SFX,
                                         .volume = playback.volume,
                                         .pan = 0.0f,
                                         .loop = playback.loop},
                           out);
}

MtResult mt_audio_volume(MtAudio *audio, MtVoice handle, float volume) {
  Voice *voice = find_voice(audio, handle);
  if (!voice || !valid_unit(volume))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "volume",
                   "Invalid playback or volume");
  voice->base_volume = volume;
  apply_voice_volume(audio, voice);
  return MT_SUCCESS;
}

MtResult mt_audio_pan(MtAudio *audio, MtVoice handle, float pan) {
  Voice *voice = find_voice(audio, handle);
  if (!voice || !valid_pan(pan))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "pan",
                   "Invalid playback or pan");
  voice->pan = pan;
  ma_sound_set_pan(&voice->sound, pan);
  return MT_SUCCESS;
}

MtResult mt_audio_set_spatial(MtAudio *audio, MtVoice handle,
                              const MtSpatialListener *listener,
                              const MtSpatialSource *source) {
  Voice *voice = find_voice(audio, handle);
  if (!voice || !listener || !source)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "spatial",
                   "Invalid playback or spatial parameters");
  MtStereoGains gains = {0};
  MtResult res = mt_audio_spatial_gains(listener, source, &gains);
  if (res != MT_SUCCESS)
    return res;
  MtVec2 right = {0};
  res = mt_vec2_normalize(listener->right, &right);
  if (res != MT_SUCCESS)
    return res;
  const MtVec2 delta = mt_vec2_sub(source->position, listener->position);
  const float dist = sqrtf((delta.x * delta.x) + (delta.y * delta.y));
  float pan = 0.0f;
  if (dist > 1e-6f) {
    const MtVec2 dir = {delta.x / dist, delta.y / dist};
    pan = (dir.x * right.x) + (dir.y * right.y);
    if (pan < -1.0f)
      pan = -1.0f;
    else if (pan > 1.0f)
      pan = 1.0f;
  }
  voice->attenuation = gains.attenuation;
  voice->pan = pan;
  ma_sound_set_pan(&voice->sound, pan);
  apply_voice_volume(audio, voice);
  return MT_SUCCESS;
}

MtResult mt_audio_set_mixer(MtAudio *audio, const MtAudioBusMixer *mixer) {
  if (!audio || !valid_mixer(mixer))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "mixer",
                   "Invalid audio engine or mixer parameters");
  audio->mixer = *mixer;
  for (Voice *v = audio->voices; v; v = v->next)
    apply_voice_volume(audio, v);
  return MT_SUCCESS;
}

MtResult mt_audio_stop_bus(MtAudio *audio, MtAudioBus bus) {
  if (!audio || !valid_bus(bus))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "stop_bus",
                   "Invalid audio engine or bus");
  Voice **link = &audio->voices;
  while (*link) {
    if ((*link)->bus == bus)
      remove_voice(audio, link);
    else
      link = &(*link)->next;
  }
  return MT_SUCCESS;
}

size_t mt_audio_voice_count(const MtAudio *audio) {
  size_t count = 0;
  if (audio)
    for (const Voice *v = audio->voices; v; v = v->next)
      ++count;
  return count;
}

bool mt_audio_playing(const MtAudio *audio, MtVoice handle) {
  const Voice *voice = find_voice(audio, handle);
  return voice && ma_sound_is_playing(&voice->sound) &&
         !ma_sound_at_end(&voice->sound);
}

MtResult mt_audio_stop(MtAudio *audio, MtVoice handle) {
  Voice **link = audio ? &audio->voices : NULL;
  while (link && *link && (*link)->handle.id != handle.id)
    link = &(*link)->next;
  if (!link || !*link)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "stop",
                   "Invalid playback");
  remove_voice(audio, link);
  return MT_SUCCESS;
}

MtResult mt_audio_mix(MtAudio *audio, float *stereo, uint32_t frames) {
  if (!audio || audio->mode != MT_AUDIO_OFFLINE || !frames || !stereo)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "mix",
                   "Expected offline engine, output and frames");
  // Etkin ses yoksa miniaudio kalan kareleri sessizlikle doldurur.
  ma_result status =
      ma_engine_read_pcm_frames(&audio->engine, stereo, frames, NULL);
  return status == MA_SUCCESS ? MT_SUCCESS : audio_error("mix", status);
}
