#include <mathot/audio.h>
#include "backend.h"
#include <stdlib.h>

typedef struct Voice {
  ma_decoder decoder;
  ma_sound sound;
  struct Voice *next;
  MtAsset owner;
  MtVoice handle;
} Voice;

struct MtAudio {
  ma_engine engine;
  MtResources *resources;
  Voice *voices;
  MtAudioMode mode;
};

static uint64_t next_voice = 1;

static MtResult audio_error(const char *operation, ma_result status) {
  return MT_FAIL(NULL, MT_ERROR_IO, "audio", operation,
                 ma_result_description(status));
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

void mt_audio_destroy(MtAudio *audio) {
  if (!audio)
    return;
  while (audio->voices)
    remove_voice(audio, &audio->voices);
  ma_engine_uninit(&audio->engine);
  free(audio);
}

MtResult mt_audio_play(MtAudio *audio, MtAsset asset, MtPlayback playback,
                       MtVoice *out) {
  const MtBlob *blob = audio ? mt_asset_bytes(audio->resources, asset) : NULL;
  if (!blob || !out || !(playback.volume >= 0 && playback.volume <= 1))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "play",
                   "Expected audio bytes, output and volume in [0,1]");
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
      ma_sound_set_volume(&v->sound, playback.volume);
      ma_sound_set_looping(&v->sound, playback.loop);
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

MtResult mt_audio_volume(MtAudio *audio, MtVoice handle, float volume) {
  Voice *voice = find_voice(audio, handle);
  if (!voice || !(volume >= 0 && volume <= 1))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "audio", "volume",
                   "Invalid playback or volume");
  ma_sound_set_volume(&voice->sound, volume);
  return MT_SUCCESS;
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
