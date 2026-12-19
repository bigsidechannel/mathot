#include <mathot/mathot.h>
#include "check.h"
#include <math.h>

static float amplitude(MtAudio *audio) {
  enum { FRAMES = 2400 };
  float pcm[FRAMES * 2];
  CHECK(mt_audio_mix(audio, pcm, FRAMES) == MT_SUCCESS);
  double sum = 0;
  for (size_t i = 0; i < (size_t)FRAMES * 2; ++i) {
    CHECK(isfinite(pcm[i]));
    sum += (double)pcm[i] * pcm[i];
  }
  return (float)sqrt(sum / (FRAMES * 2));
}

static void playback(MtResources *resources, MtAudio *audio, const char *path) {
  MtAsset asset = {0};
  CHECK(mt_asset_acquire(resources, path, MT_ASSET_BYTES, &asset) ==
        MT_SUCCESS);
  MtVoice a = {0}, b = {0};
  CHECK(mt_audio_play(audio, asset, (MtPlayback){1, true}, &a) == MT_SUCCESS);
  float loud = amplitude(audio);
  CHECK(loud > 0.03f);
  CHECK(mt_audio_volume(audio, a, 0.5f) == MT_SUCCESS);
  CHECK(mt_audio_volume(audio, a, NAN) == MT_ERROR_INVALID_ARGUMENT);
  CHECK(mt_audio_volume(audio, a, -1) == MT_ERROR_INVALID_ARGUMENT);
  float quiet = amplitude(audio);
  printf("%s RMS %.4f -> %.4f\n", path, (double)loud, (double)quiet);
  CHECK(quiet > 0.45f * loud && quiet < 0.55f * loud);
  CHECK(mt_audio_volume(audio, a, 0) == MT_SUCCESS);
  CHECK(amplitude(audio) < 0.0001f);
  CHECK(mt_audio_play(audio, asset, (MtPlayback){1, true}, &b) == MT_SUCCESS);
  CHECK(a.id != b.id);
  CHECK(mt_asset_release(resources, asset) == MT_SUCCESS);
  CHECK(mt_audio_playing(audio, a) && mt_audio_playing(audio, b));
  CHECK(mt_audio_stop(audio, a) == MT_SUCCESS);
  CHECK(!mt_audio_playing(audio, a) && mt_audio_playing(audio, b));
  CHECK(mt_audio_stop(audio, a) == MT_ERROR_INVALID_ARGUMENT);
  for (unsigned i = 0; i < 7; ++i)
    CHECK(amplitude(audio) > 0.03f);
  CHECK(mt_audio_stop(audio, b) == MT_SUCCESS);
  CHECK(amplitude(audio) < 0.0001f);
}

int main(int argc, char **argv) {
  CHECK(argc == 2);
  MtVfs *files = NULL;
  MtResources *resources = NULL;
  MtAudio *audio = NULL;
  CHECK(mt_vfs_open(argv[1], &files) == MT_SUCCESS);
  CHECK(mt_resources_create(files, &resources) == MT_SUCCESS);
  CHECK(mt_audio_create(resources, MT_AUDIO_OFFLINE, &audio) == MT_SUCCESS);
  CHECK(amplitude(audio) == 0);
  playback(resources, audio, "audio/tone.wav");
  playback(resources, audio, "audio/tone.flac");
  playback(resources, audio, "audio/tone.mp3");
  CHECK(mt_resources_stats(resources).released == 3);
  MtAsset asset;
  MtVoice voice = {0};
  CHECK(mt_asset_acquire(resources, "config/app.toml", MT_ASSET_BYTES,
                         &asset) == MT_SUCCESS);
  CHECK(mt_audio_play(audio, asset, (MtPlayback){1, false}, &voice) ==
        MT_ERROR_IO);
  CHECK(voice.id == 0 && mt_asset_release(resources, asset) == MT_SUCCESS);
  CHECK(mt_asset_acquire(resources, "audio/tone.wav", MT_ASSET_BYTES, &asset) ==
        MT_SUCCESS);
  CHECK(mt_audio_play(audio, asset, (MtPlayback){1, false}, &voice) ==
        MT_SUCCESS);
  CHECK(mt_asset_release(resources, asset) == MT_SUCCESS);
  for (unsigned i = 0; i < 7; ++i)
    amplitude(audio);
  CHECK(!mt_audio_playing(audio, voice));
  mt_audio_collect(audio);
  CHECK(mt_resources_stats(resources).released == 5);
  mt_audio_destroy(audio);
  mt_resources_destroy(resources);
  mt_vfs_close(files);
  return 0;
}
