#include <mathot/editor.h>
#include <mathot/mathot.h>
#include "check.h"
#include <math.h>
#include <string.h>

static void check_preview_isolation_and_diagnostics(void) {
  MtEditorScene authored = {0};
  mt_editor_scene_init(&authored);
  CHECK(mt_editor_scene_add(&authored,
                            (MtEditorNode){.id = 10,
                                           .name = "Oyuncu",
                                           .asset = "assets/yok.png",
                                           .transform = {.scale = {1, 1},
                                                         .translation = {2, 3}},
                                           .visible = true}) == MT_SUCCESS);

  /* #45: 20 tur başlat/duraklat/adım/durdur; düzenlenen sahne bozulmamalı. */
  MtEditorPreview preview = {0};
  for (int round = 0; round < 20; ++round) {
    CHECK(mt_editor_preview_start(&authored, &preview) == MT_SUCCESS);
    CHECK(preview.mode == MT_PREVIEW_PLAYING);
    CHECK(mt_editor_preview_pause(&preview) == MT_SUCCESS);
    CHECK(mt_editor_preview_step(&preview, 100000000ULL, (MtVec2){5, -2}) ==
          MT_SUCCESS);
    CHECK(mt_editor_preview_resume(&preview) == MT_SUCCESS);
    CHECK(mt_editor_preview_step(&preview, 100000000ULL, (MtVec2){5, -2}) ==
          MT_SUCCESS);
    CHECK(fabsf(preview.runtime.nodes[0].transform.translation.x - 3.0f) <
          1e-5f);
    CHECK(authored.nodes[0].transform.translation.x == 2.0f);
    mt_editor_preview_stop(&preview);
    CHECK(preview.mode == MT_PREVIEW_STOPPED && preview.runtime.count == 0);
  }

  /* #46: Eksik varlık ilgili nesne kimliğiyle (10) raporlanmalı. */
  MtEditorDiagnostic diags[4];
  size_t count = 0;
  CHECK(mt_editor_scene_diagnose(&authored, ".", diags, 4, &count) ==
        MT_SUCCESS);
  CHECK(count == 1 && diags[0].node_id == 10 &&
        diags[0].status == MT_EDITOR_ASSET_MISSING &&
        strcmp(diags[0].asset, "assets/yok.png") == 0);

  mt_editor_scene_free(&authored);
}

static void check_content_tools(void) {
  /* #48: Zaman çizelgesi -> MtAnimClip */
  MtEditorTimeline tl = {.mode = MT_ANIM_LOOP};
  CHECK(mt_editor_timeline_add(
            &tl, (MtAnimFrame){.frame_index = 1, .duration_ns = 50000000ULL}) ==
        MT_SUCCESS);
  CHECK(mt_editor_timeline_add(
            &tl, (MtAnimFrame){.frame_index = 2, .duration_ns = 50000000ULL}) ==
        MT_SUCCESS);
  MtAnimClip clip = {0};
  MtAnimState anim = {0};
  uint32_t frame = 0;
  CHECK(mt_editor_timeline_clip(&tl, &clip) == MT_SUCCESS);
  CHECK(mt_anim_init(clip, &anim) == MT_SUCCESS);
  CHECK(mt_anim_step(clip, &anim, 60000000ULL) == MT_SUCCESS);
  CHECK(mt_anim_current_frame(clip, &anim, &frame) == MT_SUCCESS && frame == 2);

  /* #49: Karo boyama -> çarpışma kutuları */
  MtEditorTileCanvas canvas = {0};
  CHECK(mt_editor_tile_canvas_create(
            (MtTilemap2){
                .columns = 4, .rows = 4, .origin = {0, 0}, .tile_size = {2, 2}},
            &canvas) == MT_SUCCESS);
  CHECK(mt_editor_tile_canvas_paint(&canvas, (MtTileCoord){1, 2}, 1) ==
        MT_SUCCESS);
  CHECK(mt_editor_tile_canvas_paint(&canvas, (MtTileCoord){3, 0}, 2) ==
        MT_SUCCESS);
  MtAabb2 boxes[4];
  size_t box_count = 0;
  CHECK(mt_editor_tile_canvas_colliders(&canvas, boxes, 4, &box_count) ==
        MT_SUCCESS);
  CHECK(box_count == 2);
  mt_editor_tile_canvas_free(&canvas);
}

int main(void) {
  check_preview_isolation_and_diagnostics();
  check_content_tools();
  return 0;
}
