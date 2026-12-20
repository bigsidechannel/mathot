#include <mathot/graphics2_adv.h>
#include <mathot/ui.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static bool vec2_ok(MtVec2 v) { return isfinite(v.x) && isfinite(v.y); }

static double cross2d(double ax, double ay, double bx, double by) {
  return ax * by - ay * bx;
}

static bool segments_intersect(MtVec2 p1, MtVec2 p2, MtVec2 q1, MtVec2 q2) {
  const double rx = (double)p2.x - (double)p1.x;
  const double ry = (double)p2.y - (double)p1.y;
  const double sx = (double)q2.x - (double)q1.x;
  const double sy = (double)q2.y - (double)q1.y;
  const double denom = cross2d(rx, ry, sx, sy);
  if (fabs(denom) < 1e-12)
    return false;
  const double qpx = (double)q1.x - (double)p1.x;
  const double qpy = (double)q1.y - (double)p1.y;
  const double t = cross2d(qpx, qpy, sx, sy) / denom;
  const double u = cross2d(qpx, qpy, rx, ry) / denom;
  return t > 1e-6 && t < 1.0 - 1e-6 && u >= 0.0 && u <= 1.0;
}

MtResult mt_light2_sample(MtLight2 light, MtVec2 point,
                          const MtOccluder2 *occluders, size_t occluder_count,
                          float *out_level) {
  if (out_level == NULL || !vec2_ok(light.position) || !vec2_ok(point) ||
      !isfinite(light.radius) || light.radius <= 0.0f ||
      !isfinite(light.intensity) || light.intensity < 0.0f ||
      (occluder_count > 0 && occluders == NULL)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const double dist = hypot((double)point.x - (double)light.position.x,
                            (double)point.y - (double)light.position.y);
  if (dist >= (double)light.radius) {
    *out_level = 0.0f;
    return MT_SUCCESS;
  }
  for (size_t i = 0; i < occluder_count; ++i) {
    if (!vec2_ok(occluders[i].a) || !vec2_ok(occluders[i].b))
      return MT_ERROR_INVALID_ARGUMENT;
    if (segments_intersect(light.position, point, occluders[i].a,
                           occluders[i].b)) {
      *out_level = 0.0f;
      return MT_SUCCESS;
    }
  }
  const double norm = 1.0 - dist / (double)light.radius;
  *out_level = (float)((double)light.intensity * norm * norm);
  return MT_SUCCESS;
}

MtResult mt_skeleton2_solve(const MtBone2 *bones, size_t count,
                            MtTransform2 *out_world) {
  if (count == 0 || bones == NULL || out_world == NULL)
    return MT_ERROR_INVALID_ARGUMENT;
  for (size_t i = 0; i < count; ++i) {
    const MtBone2 b = bones[i];
    if (b.parent < -1 || (b.parent >= 0 && (size_t)b.parent >= i) ||
        !vec2_ok(b.local.translation) || !vec2_ok(b.local.scale) ||
        !isfinite(b.local.radians)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (b.parent < 0) {
      out_world[i] = b.local;
    } else {
      const MtTransform2 pw = out_world[(size_t)b.parent];
      out_world[i] = (MtTransform2){
          .scale = {pw.scale.x * b.local.scale.x, pw.scale.y * b.local.scale.y},
          .radians = pw.radians + b.local.radians,
          .translation = mt_transform2_point(pw, b.local.translation),
      };
    }
  }
  return MT_SUCCESS;
}

MtResult mt_skeleton2_blend(MtSkeletonBlendSpec spec, MtBone2 *out_pose) {
  if (spec.count == 0 || spec.pose_a == NULL || spec.pose_b == NULL ||
      out_pose == NULL || !isfinite(spec.weight) || spec.weight < 0.0f ||
      spec.weight > 1.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float a = 1.0f - spec.weight;
  const float b = spec.weight;
  for (size_t i = 0; i < spec.count; ++i) {
    if (spec.pose_a[i].parent != spec.pose_b[i].parent)
      return MT_ERROR_INVALID_ARGUMENT;
    const MtTransform2 ta = spec.pose_a[i].local;
    const MtTransform2 tb = spec.pose_b[i].local;
    out_pose[i] = (MtBone2){
        .parent = spec.pose_a[i].parent,
        .local =
            {
                .scale = {ta.scale.x * a + tb.scale.x * b,
                          ta.scale.y * a + tb.scale.y * b},
                .radians = ta.radians * a + tb.radians * b,
                .translation = {ta.translation.x * a + tb.translation.x * b,
                                ta.translation.y * a + tb.translation.y * b},
            },
    };
  }
  return MT_SUCCESS;
}

MtResult mt_richtext_wrap(const char *utf8, MtRichTextLayout layout,
                          MtRichTextMetrics *out) {
  if (utf8 == NULL || out == NULL || !isfinite(layout.scale) ||
      layout.scale <= 0.0f || !isfinite(layout.max_width) ||
      layout.max_width <= 0.0f) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t len = strlen(utf8);
  char *plain = calloc(len + 1, 1);
  if (plain == NULL)
    return MT_ERROR_OUT_OF_MEMORY;

  /* [color=...] ve [/color] etiketlerini ayıkla. */
  size_t plen = 0;
  for (size_t i = 0; i < len;) {
    if (utf8[i] == '[') {
      size_t end = i + 1;
      while (end < len && utf8[end] != ']')
        ++end;
      if (end < len &&
          ((end - i >= 7 && memcmp(utf8 + i, "[color=", 7) == 0) ||
           (end - i == 7 && memcmp(utf8 + i, "[/color]", 8) == 0))) {
        i = end + 1;
        continue;
      }
    }
    plain[plen++] = utf8[i++];
  }
  plain[plen] = '\0';

  MtVec2 single_h = {0};
  const MtResult hres = mt_ui_text_measure("A", layout.scale, &single_h);
  if (hres != MT_SUCCESS) {
    free(plain);
    return hres;
  }
  MtVec2 full = {0};
  const MtResult mres = mt_ui_text_measure(plain, layout.scale, &full);
  if (mres != MT_SUCCESS) {
    free(plain);
    return mres;
  }

  size_t lines = 1;
  float cur_w = 0.0f;
  float best_w = 0.0f;
  size_t pos = 0;
  while (pos < plen) {
    if (plain[pos] == '\n') {
      if (cur_w > best_w)
        best_w = cur_w;
      cur_w = 0.0f;
      ++lines;
      ++pos;
      continue;
    }
    size_t word_end = pos;
    while (word_end < plen && plain[word_end] != ' ' && plain[word_end] != '\n')
      ++word_end;
    const size_t wlen = word_end - pos;
    if (wlen > 0) {
      char *word = calloc(wlen + 1, 1);
      if (word == NULL) {
        free(plain);
        return MT_ERROR_OUT_OF_MEMORY;
      }
      for (size_t k = 0; k < wlen; ++k)
        word[k] = plain[pos + k];
      MtVec2 wm = {0};
      (void)mt_ui_text_measure(word, layout.scale, &wm);
      free(word);
      const float sep = cur_w > 0.0f ? single_h.x : 0.0f;
      if (cur_w > 0.0f && cur_w + sep + wm.x > layout.max_width) {
        if (cur_w > best_w)
          best_w = cur_w;
        cur_w = wm.x;
        ++lines;
      } else {
        cur_w += sep + wm.x;
      }
    }
    pos = word_end;
    while (pos < plen && plain[pos] == ' ')
      ++pos;
  }
  if (cur_w > best_w)
    best_w = cur_w;
  free(plain);

  *out = (MtRichTextMetrics){
      .line_count = plen == 0 ? 0 : lines,
      .max_width = best_w,
      .total_height = plen == 0 ? 0.0f : (float)lines * single_h.y,
  };
  return MT_SUCCESS;
}
