#ifdef __APPLE__
#define _POSIX_C_SOURCE 200809L
#endif
#include <mathot/mathot.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#elif defined(__APPLE__)
#include <time.h>
#else
#include <threads.h>
#include <time.h>
#endif

static bool play(MtAudio *audio, MtResources *resources, const char *path,
                 float volume) {
  MtAsset asset;
  if (mt_asset_acquire(resources, path, MT_ASSET_BYTES, &asset) != MT_SUCCESS)
    return false;
  MtVoice voice;
  MtResult result =
      mt_audio_play(audio, asset, (MtPlayback){volume, false}, &voice);
  mt_asset_release(resources, asset);
  if (result != MT_SUCCESS || !mt_audio_playing(audio, voice))
    return false;
  for (int i = 0; i < 500 && mt_audio_playing(audio, voice); ++i) {
#ifdef _WIN32
    Sleep(10);
#elif defined(__APPLE__)
    nanosleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
#else
    thrd_sleep(&(struct timespec){.tv_nsec = 10000000}, NULL);
#endif
  }
  if (mt_audio_playing(audio, voice))
    return false;
  mt_audio_collect(audio);
  puts(path);
  return true;
}

int main(int argc, char **argv) {
  if (argc < 2 || argc > 3 || (argc == 3 && strcmp(argv[2], "--silent") != 0)) {
    puts("Usage: mathot_play <fixture directory> [--silent]");
    return EXIT_FAILURE;
  }
  const float volume = argc == 3 ? 0.0f : 0.25f;
  MtVfs *files = NULL;
  MtResources *resources = NULL;
  MtAudio *audio = NULL;
  bool ok = mt_vfs_open(argv[1], &files) == MT_SUCCESS &&
            mt_resources_create(files, &resources) == MT_SUCCESS &&
            mt_audio_create(resources, MT_AUDIO_DEVICE, &audio) == MT_SUCCESS &&
            play(audio, resources, "audio/tone.wav", volume) &&
            play(audio, resources, "audio/tone.flac", volume) &&
            play(audio, resources, "audio/tone.mp3", volume);
  mt_audio_destroy(audio);
  mt_resources_destroy(resources);
  mt_vfs_close(files);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
