#include "theme.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define REQUIRE(expr)                                                          \
  do {                                                                         \
    if (!(expr)) {                                                             \
      fprintf(stderr, "studio_theme_metrics failure at %d: %s\n", __LINE__,    \
              #expr);                                                          \
      return 1;                                                                \
    }                                                                          \
  } while (0)

static int test_theme_tokens(void) {
  const StudioTheme *th = studio_theme_current();
  REQUIRE(th != nullptr);
  REQUIRE(studio_theme_validate(th));
  REQUIRE(th->space_xs == 4.0f && th->space_sm == 8.0f &&
          th->space_md == 12.0f && th->space_lg == 16.0f);
  REQUIRE(th->toolbar_height == 44.0f && th->statusbar_height == 24.0f &&
          th->section_header_height == 32.0f && th->tab_bar_height == 30.0f);
  REQUIRE(th->control_height == 28.0f && th->control_height_compact == 24.0f);
  REQUIRE(th->outliner_default_w == 240.0f &&
          th->inspector_default_w == 320.0f && th->bottom_default_h == 240.0f);

  /* Negative: NULL or tampered theme token must be rejected. */
  REQUIRE(!studio_theme_validate(nullptr));
  StudioTheme bad = *th;
  bad.toolbar_height = 40.0f;
  REQUIRE(!studio_theme_validate(&bad));
  bad = *th;
  bad.space_lg = 0.0f;
  REQUIRE(!studio_theme_validate(&bad));
  return 0;
}

static int test_scale_and_metrics_matrix(void) {
  const StudioTheme *th = studio_theme_current();
  REQUIRE(studio_ui_scale_valid(1.0f));
  REQUIRE(studio_ui_scale_valid(1.25f));
  REQUIRE(studio_ui_scale_valid(1.5f));
  REQUIRE(studio_ui_scale_valid(2.0f));
  REQUIRE(!studio_ui_scale_valid(0.0f));
  REQUIRE(!studio_ui_scale_valid(-1.0f));
  REQUIRE(!studio_ui_scale_valid(0.5f));
  REQUIRE(!studio_ui_scale_valid(2.5f));
  REQUIRE(!studio_ui_scale_valid(NAN));
  REQUIRE(!studio_ui_scale_valid(INFINITY));

  REQUIRE(studio_ui_scale_sanitize(NAN) == 1.0f);
  REQUIRE(studio_ui_scale_sanitize(-3.0f) == 1.0f);
  REQUIRE(studio_ui_scale_sanitize(0.0f) == 1.0f);
  REQUIRE(studio_ui_scale_sanitize(0.75f) == 1.0f);
  REQUIRE(studio_ui_scale_sanitize(3.5f) == 2.0f);

  /* Positive matrix: 4 viewport sizes x 4 scales. */
  const uint32_t widths[4] = {960U, 1360U, 1920U, 2560U};
  const uint32_t heights[4] = {660U, 824U, 1080U, 1440U};
  const float scales[4] = {1.0f, 1.25f, 1.5f, 2.0f};
  for (size_t wi = 0; wi < 4U; ++wi) {
    for (size_t si = 0; si < 4U; ++si) {
      StudioMetrics m = {0};
      REQUIRE(
          studio_metrics_resolve(th, scales[si], widths[wi], heights[wi], &m));
      REQUIRE(m.ui_scale == scales[si]);
      REQUIRE(m.space_xs < m.space_sm && m.space_sm < m.space_md &&
              m.space_md < m.space_lg);
      REQUIRE(m.control_compact_h <= m.control_std_h);
      REQUIRE(m.row_h <= m.row_pitch);
      REQUIRE(m.outliner_default_w >= m.outliner_min_w);
      REQUIRE(m.inspector_default_w >= m.inspector_min_w);
      REQUIRE(m.bottom_default_h >= m.bottom_min_h);
      REQUIRE(m.outliner_default_w + m.inspector_default_w + m.viewport_min_w <=
              (float)widths[wi] + 0.5f);
      const float body_h = (float)heights[wi] - m.toolbar_h - m.statusbar_h;
      REQUIRE(m.bottom_default_h + m.viewport_min_h <= body_h + 0.5f);

      if (widths[wi] == 1360U && scales[si] == 1.0f) {
        REQUIRE(!m.compact);
        REQUIRE(m.toolbar_h == 44.0f && m.statusbar_h == 24.0f &&
                m.section_header_h == 32.0f && m.control_h == 28.0f);
        REQUIRE(m.outliner_default_w == 240.0f &&
                m.inspector_default_w == 320.0f &&
                m.bottom_default_h == 240.0f);
      }
      if (widths[wi] == 960U && scales[si] == 1.0f) {
        REQUIRE(m.compact);
        REQUIRE(m.control_h == 24.0f);
      }
    }
  }

  /* Negative: invalid args must return false without mutating out. */
  StudioMetrics sentinel = {.ui_scale = 1.5f, .toolbar_h = 66.0f};
  StudioMetrics copy = sentinel;
  REQUIRE(!studio_metrics_resolve(nullptr, 1.0f, 1360U, 824U, &copy));
  REQUIRE(memcmp(&copy, &sentinel, sizeof(copy)) == 0);
  REQUIRE(!studio_metrics_resolve(th, 1.0f, 1360U, 824U, nullptr));
  REQUIRE(!studio_metrics_resolve(th, 1.0f, 319U, 824U, &copy));
  REQUIRE(memcmp(&copy, &sentinel, sizeof(copy)) == 0);
  REQUIRE(!studio_metrics_resolve(th, 1.0f, 1360U, 239U, &copy));
  REQUIRE(memcmp(&copy, &sentinel, sizeof(copy)) == 0);
  StudioTheme bad = *th;
  bad.statusbar_height = -1.0f;
  REQUIRE(!studio_metrics_resolve(&bad, 1.0f, 1360U, 824U, &copy));
  REQUIRE(memcmp(&copy, &sentinel, sizeof(copy)) == 0);
  return 0;
}

static int test_rect_snap_and_hit_boundaries(void) {
  StudioMetrics m = {0};
  REQUIRE(
      studio_metrics_resolve(studio_theme_current(), 1.0f, 1360U, 824U, &m));

  const MtRect ctrl =
      studio_metric_control_rect(10.8f, 20.4f, 96.9f, &m, false);
  REQUIRE(ctrl.x == 10.0f && ctrl.y == 20.0f && ctrl.width == 96.0f &&
          ctrl.height == 28.0f);
  REQUIRE(studio_metric_rects_equal(ctrl, studio_metric_snap_rect(ctrl)));

  const MtRect cctrl =
      studio_metric_control_rect(10.8f, 20.4f, 96.9f, &m, true);
  REQUIRE(cctrl.height == 24.0f);

  const MtRect row = studio_metric_row_rect(8.3f, 70.7f, 224.5f, &m);
  REQUIRE(row.x == 8.0f && row.y == 70.0f && row.width == 224.0f &&
          row.height == 30.0f);

  const MtRect inset = studio_metric_inset_rect(ctrl, 2.0f);
  REQUIRE(inset.x == 12.0f && inset.y == 22.0f && inset.width == 92.0f &&
          inset.height == 24.0f);

  /* Half-open boundary containment [x, x+w) x [y, y+h). */
  REQUIRE(studio_metric_rect_contains(ctrl, (MtVec2){10.0f, 20.0f}));
  REQUIRE(studio_metric_rect_contains(ctrl, (MtVec2){105.99f, 47.99f}));
  REQUIRE(!studio_metric_rect_contains(ctrl, (MtVec2){9.99f, 20.0f}));
  REQUIRE(!studio_metric_rect_contains(ctrl, (MtVec2){10.0f, 19.99f}));
  REQUIRE(!studio_metric_rect_contains(ctrl, (MtVec2){106.0f, 20.0f}));
  REQUIRE(!studio_metric_rect_contains(ctrl, (MtVec2){10.0f, 48.0f}));
  REQUIRE(!studio_metric_rect_contains(ctrl, (MtVec2){NAN, 25.0f}));
  REQUIRE(!studio_metric_rect_contains(ctrl, (MtVec2){25.0f, INFINITY}));

  /* Non-finite or zero-area rectangles. */
  const MtRect nan_r =
      studio_metric_snap_rect((MtRect){NAN, 0.0f, 10.0f, 10.0f});
  REQUIRE(nan_r.width == 0.0f && nan_r.height == 0.0f);
  REQUIRE(!studio_metric_rect_contains(nan_r, (MtVec2){0.0f, 0.0f}));
  REQUIRE(!studio_metric_rects_overlap(ctrl,
                                       (MtRect){106.0f, 20.0f, 20.0f, 28.0f}));
  REQUIRE(
      studio_metric_rects_overlap(ctrl, (MtRect){105.0f, 20.0f, 20.0f, 28.0f}));
  return 0;
}

int main(void) {
  if (test_theme_tokens() != 0 || test_scale_and_metrics_matrix() != 0 ||
      test_rect_snap_and_hit_boundaries() != 0)
    return 1;
  puts("STUDIO_THEME_METRICS_CPU_OK sizes=4 scales=4 boundaries=1 negative=1");
  return 0;
}
