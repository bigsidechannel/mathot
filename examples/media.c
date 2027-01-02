#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>

enum { frames = 2400 };

typedef struct {
  MtImage image;
  float stereo[2 * frames];
} Sample;

static bool sample(MtVfs *files, MtRenderer *renderer, Sample *out) {
  MtResources *resources = NULL;
  MtAudio *audio = NULL;
  MtTexture texture = {0};
  MtVoice voice;
  MtAsset first, second, tone;
  bool ok = false;
  if (mt_resources_create(files, &resources) != MT_SUCCESS ||
      mt_asset_acquire(resources, "images/red.png", MT_ASSET_IMAGE, &first) !=
          MT_SUCCESS ||
      mt_asset_acquire(resources, "images/red.png", MT_ASSET_IMAGE, &second) !=
          MT_SUCCESS ||
      mt_resources_stats(resources).loaded != 1 ||
      mt_asset_release(resources, first) != MT_SUCCESS ||
      mt_asset_acquire(resources, "audio/tone.flac", MT_ASSET_BYTES, &tone) !=
          MT_SUCCESS ||
      mt_audio_create(resources, MT_AUDIO_OFFLINE, &audio) != MT_SUCCESS ||
      mt_audio_play(audio, tone, (MtPlayback){.volume = 1}, &voice) !=
          MT_SUCCESS ||
      mt_asset_release(resources, tone) != MT_SUCCESS ||
      mt_audio_mix(audio, out->stereo, frames) != MT_SUCCESS)
    goto done;

  const MtImage *image = mt_asset_image(resources, second);
  if (!image || mt_texture_create(renderer, *image, &texture) != MT_SUCCESS ||
      mt_renderer_background(renderer, texture) != MT_SUCCESS ||
      mt_renderer_capture(renderer, (MtColor){0, 0, 0, 1}, &out->image) !=
          MT_SUCCESS)
    goto done;
  ok = out->image.rgba && out->image.rgba[0] > 200;
done:
  if (texture.id)
    mt_texture_release(renderer, texture);
  mt_audio_destroy(audio);
  mt_resources_destroy(resources);
  return ok;
}

int main(int argc, char **argv) {
  if (argc != 3) {
    fputs("Usage: mathot_media <folder> <package>\n", stderr);
    return 1;
  }
  MtVfs *folder = NULL, *pak = NULL;
  MtWindow *window = NULL;
  MtRenderer *renderer = NULL;
  Sample a = {0}, b = {0};
  int status = 1;
  if (mt_vfs_open(argv[1], &folder) == MT_SUCCESS &&
      mt_vfs_open_package(argv[2], &pak) == MT_SUCCESS &&
      mt_window_create((MtWindowConfig){.title = "mathot media",
                                        .width = 320,
                                        .height = 200},
                       &window) == MT_SUCCESS &&
      mt_renderer_create(window, &renderer) == MT_SUCCESS &&
      sample(folder, renderer, &a) && sample(pak, renderer, &b) &&
      a.image.width == b.image.width && a.image.height == b.image.height &&
      memcmp(a.image.rgba, b.image.rgba,
             (size_t)a.image.width * a.image.height * 4) == 0) {
    bool audible = false, equal = true;
    for (size_t i = 0; i < sizeof(a.stereo) / sizeof(a.stereo[0]); ++i) {
      if (a.stereo[i] != b.stereo[i])
        equal = false;
      if (a.stereo[i] > 0.01f)
        audible = true;
    }
    if (equal && audible) {
      printf("Identical output: %ux%u RGBA and %d stereo frames\n",
             a.image.width, a.image.height, frames);
      status = 0;
    }
  }
  if (status)
    fputs("Could not verify matching image and audio.\n", stderr);
  mt_image_free(&a.image);
  mt_image_free(&b.image);
  mt_renderer_destroy(renderer);
  mt_window_destroy(window);
  mt_vfs_close(pak);
  mt_vfs_close(folder);
  return status;
}
