#include <mathot/mathot.h>
#include <stdio.h>
#include <string.h>

static void mark_ready(void *context) { *(bool *)context = true; }

int main(int argc, char **argv) {
  if (strcmp(mt_version(), EXPECTED_VERSION) != 0)
    return 1;
  MtJobQueue *queue = NULL;
  bool ready = false;
  if (mt_job_queue_create(1, &queue) != MT_SUCCESS)
    return 1;
  MtResult queued = mt_job_queue_submit(queue, mark_ready, &ready);
  if (mt_job_queue_destroy(queue) != MT_SUCCESS || queued != MT_SUCCESS ||
      !ready)
    return 1;
  MtVec2 direction;
  if (mt_vec2_normalize((MtVec2){3, 4}, &direction) != MT_SUCCESS ||
      direction.x < 0.59f)
    return 1;
  const MtCamera2 camera = {.position = {10, 20}, .zoom = 2};
  MtVec2 pixel, world;
  if (mt_camera2_world_to_screen(camera, 640, 360, (MtVec2){15, 23}, &pixel) !=
          MT_SUCCESS ||
      pixel.x != 330 || pixel.y != 174 ||
      mt_camera2_screen_to_world(camera, 640, 360, pixel, &world) !=
          MT_SUCCESS ||
      world.x != 15 || world.y != 23)
    return 1;
  static const MtAnimFrame frames[] = {
      {.frame_index = 2, .duration_ns = 100000000ULL},
      {.frame_index = 5, .duration_ns = 100000000ULL},
  };
  const MtAnimClip clip = {
      .frames = frames, .frame_count = 2, .mode = MT_ANIM_LOOP};
  MtAnimState anim;
  uint32_t anim_frame = 0;
  if (mt_anim_init(clip, &anim) != MT_SUCCESS ||
      mt_anim_step(clip, &anim, 150000000ULL) != MT_SUCCESS ||
      mt_anim_current_frame(clip, &anim, &anim_frame) != MT_SUCCESS ||
      anim_frame != 5)
    return 1;
  MtHit2 hit;
  if (mt_collide_aabb2((MtAabb2){{0, 0}, {2, 2}}, (MtAabb2){{2, 0}, {4, 2}},
                       &hit) != MT_SUCCESS ||
      !hit.hit || !hit.touching)
    return 1;
  static const uint32_t tile_data[4] = {1, 2, 0, 3};
  const MtTilemap2 map = {.tiles = tile_data,
                          .columns = 2,
                          .rows = 2,
                          .origin = {0, 0},
                          .tile_size = {2, 2}};
  MtTileCoord cell;
  if (mt_tilemap_world_to_cell(map, (MtVec2){2.5f, 2.5f}, &cell) !=
          MT_SUCCESS ||
      cell.column != 1 || cell.row != 1)
    return 1;
  uint32_t generated[16], scratch[16];
  const MtProcGen2D generator = {.columns = 4, .rows = 4};
  const MtCaveSpec cave = {.scratch = {scratch, 16}, .wall_percent = 0};
  if (mt_procgen2d_cave(generator, cave, (MtProcGrid){generated, 16}) !=
          MT_SUCCESS ||
      generated[0] != 1 || generated[5] != 0)
    return 1;
  MtParticlePool2 *particles = NULL;
  if (mt_particles2_create((MtParticleConfig){.capacity = 4, .seed = 7},
                           &particles) != MT_SUCCESS)
    return 1;
  mt_particles2_destroy(particles);
  if (mt_particles2_live_bytes() != 0)
    return 1;
  MtRect ctrl;
  if (mt_ui_control_rect("Başlat", 1.5f, (MtVec2){4, 2}, (MtVec2){0, 0},
                         &ctrl) != MT_SUCCESS ||
      ctrl.width <= 0 || ctrl.height <= 0)
    return 1;
  MtSave *save = NULL;
  int64_t val = 0;
  if (mt_save_create(&save) != MT_SUCCESS ||
      mt_save_set(save, "k",
                  (MtSaveValue){.type = MT_SAVE_INT, .integer = 7}) !=
          MT_SUCCESS ||
      mt_save_get_int(save, "k", &val) != MT_SUCCESS || val != 7)
    return 1;
  mt_save_destroy(save);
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
