#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv) {
  if (strcmp(mt_version(), EXPECTED_VERSION) != 0)
    return 1;
  MtVec2 direction;
  if (mt_vec2_normalize((MtVec2){3, 4}, &direction) != MT_SUCCESS ||
      direction.x < 0.59f)
    return 1;
  printf("mathot %s\n", mt_version());
#ifdef MATHOT_HAS_GRAPHICS
  if (mt_renderer_stats(NULL).frames)
    return 1;
  puts("graphics");
#endif
#ifdef MATHOT_HAS_FILES
  if (argc == 2) {
    MtVfs *files = NULL;
    MtResources *resources = NULL;
    MtAsset asset;
    bool ok = mt_vfs_open_package(argv[1], &files) == MT_SUCCESS &&
              mt_resources_create(files, &resources) == MT_SUCCESS &&
              mt_asset_acquire(resources, "images/red.png", MT_ASSET_IMAGE,
                               &asset) == MT_SUCCESS &&
              mt_asset_image(resources, asset)->rgba[0] > 200;
#ifdef MATHOT_HAS_AUDIO
    MtAudio *audio = NULL;
    MtVoice voice;
    float pcm[512];
    ok = ok &&
         mt_audio_create(resources, MT_AUDIO_OFFLINE, &audio) == MT_SUCCESS &&
         mt_asset_acquire(resources, "audio/tone.flac", MT_ASSET_BYTES,
                          &asset) == MT_SUCCESS &&
         mt_audio_play(audio, asset, (MtPlayback){.volume = 1}, &voice) ==
             MT_SUCCESS &&
         mt_audio_mix(audio, pcm, 256) == MT_SUCCESS;
    mt_audio_destroy(audio);
    if (ok)
      puts("audio");
#endif
    mt_resources_destroy(resources);
    mt_vfs_close(files);
    if (!ok)
      return 1;
    puts("files");
  }
#endif
  return 0;
}
