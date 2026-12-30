#include <math.h>
#include <mathot/spline.h>

static float clamp01(float v) {
  if (!isfinite(v) || v < 0.0F) {
    return 0.0F;
  }
  if (v > 1.0F) {
    return 1.0F;
  }
  return v;
}

static double seg_length_d(MtVec2 a, MtVec2 b) {
  const double dx = (double)b.x - (double)a.x;
  const double dy = (double)b.y - (double)a.y;
  return hypot(dx, dy);
}

static MtVec2 unit_dir(MtVec2 a, MtVec2 b) {
  const double dx = (double)b.x - (double)a.x;
  const double dy = (double)b.y - (double)a.y;
  const double len = hypot(dx, dy);
  if (isfinite(len) && len > 1e-6) {
    return (MtVec2){(float)(dx / len), (float)(dy / len)};
  }
  return (MtVec2){1.0F, 0.0F};
}

static MtVec2 first_valid_tangent(const MtPath2 *path) {
  for (uint32_t i = 0U; i < (path->count - 1U); ++i) {
    if (seg_length_d(path->points[i], path->points[i + 1U]) > 1e-6) {
      return unit_dir(path->points[i], path->points[i + 1U]);
    }
  }
  return (MtVec2){1.0F, 0.0F};
}

static MtVec2 last_valid_tangent(const MtPath2 *path) {
  for (uint32_t i = path->count - 1U; i > 0U; --i) {
    if (seg_length_d(path->points[i - 1U], path->points[i]) > 1e-6) {
      return unit_dir(path->points[i - 1U], path->points[i]);
    }
  }
  return (MtVec2){1.0F, 0.0F};
}

MtVec2 mt_bezier2_eval(MtCubicBezier2 curve, float t) {
  const float u = clamp01(t);
  const float inv = 1.0F - u;
  const float b0 = inv * inv * inv;
  const float b1 = 3.0F * inv * inv * u;
  const float b2 = 3.0F * inv * u * u;
  const float b3 = u * u * u;
  return (MtVec2){
      (b0 * curve.p0.x) + (b1 * curve.p1.x) + (b2 * curve.p2.x) +
          (b3 * curve.p3.x),
      (b0 * curve.p0.y) + (b1 * curve.p1.y) + (b2 * curve.p2.y) +
          (b3 * curve.p3.y),
  };
}

MtVec2 mt_bezier2_tangent(MtCubicBezier2 curve, float t) {
  const float u = clamp01(t);
  const float inv = 1.0F - u;
  const float k0 = 3.0F * inv * inv;
  const float k1 = 6.0F * inv * u;
  const float k2 = 3.0F * u * u;
  return (MtVec2){
      (k0 * (curve.p1.x - curve.p0.x)) + (k1 * (curve.p2.x - curve.p1.x)) +
          (k2 * (curve.p3.x - curve.p2.x)),
      (k0 * (curve.p1.y - curve.p0.y)) + (k1 * (curve.p2.y - curve.p1.y)) +
          (k2 * (curve.p3.y - curve.p2.y)),
  };
}

static float catmull_scalar(float p0, float p1, float p2, float p3, float t) {
  const float t2 = t * t;
  const float t3 = t2 * t;
  return 0.5F * ((2.0F * p1) + ((-p0 + p2) * t) +
                 (((2.0F * p0) - (5.0F * p1) + (4.0F * p2) - p3) * t2) +
                 ((-p0 + (3.0F * p1) - (3.0F * p2) + p3) * t3));
}

MtVec2 mt_catmull_rom2_eval(MtCatmullRom2 seg, float t) {
  const float u = clamp01(t);
  return (MtVec2){
      catmull_scalar(seg.p0.x, seg.p1.x, seg.p2.x, seg.p3.x, u),
      catmull_scalar(seg.p0.y, seg.p1.y, seg.p2.y, seg.p3.y, u),
  };
}

MtResult mt_path2_init(MtPath2Spec spec, MtPath2 *out) {
  if (!out || !spec.points || spec.count < 2U ||
      spec.count > MT_PATH2_MAX_POINTS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtPath2 path = {
      .count = spec.count, .total_length = 0.0F, .closed = spec.closed};
  double total_d = 0.0;
  for (uint32_t i = 0U; i < spec.count; ++i) {
    if (!isfinite(spec.points[i].x) || !isfinite(spec.points[i].y)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    path.points[i] = spec.points[i];
    if (i == 0U) {
      path.cum_lengths[0] = 0.0F;
    } else {
      const double seg = seg_length_d(path.points[i - 1U], path.points[i]);
      total_d += seg;
      const float cum_f = (float)total_d;
      if (!isfinite(seg) || !isfinite(cum_f)) {
        return MT_ERROR_INVALID_ARGUMENT;
      }
      path.cum_lengths[i] = cum_f;
    }
  }
  if (spec.closed) {
    const double seg =
        seg_length_d(path.points[spec.count - 1U], path.points[0]);
    total_d += seg;
    if (!isfinite(seg)) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
  }
  const float total_f = (float)total_d;
  if (!isfinite(total_f)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  path.total_length = total_f;
  *out = path;
  return MT_SUCCESS;
}

MtResult mt_path2_sample_distance(const MtPath2 *path, float distance,
                                  MtPathSample2 *out_sample) {
  if (!path || !out_sample || path->count < 2U ||
      path->count > MT_PATH2_MAX_POINTS || !isfinite(distance) ||
      !isfinite(path->total_length) || path->total_length < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (path->total_length <= 1e-6F) {
    *out_sample = (MtPathSample2){
        .position = path->points[0],
        .tangent = {1.0F, 0.0F},
    };
    return MT_SUCCESS;
  }

  float d = distance;
  if (path->closed) {
    d = fmodf(d, path->total_length);
    if (d < 0.0F) {
      d += path->total_length;
    }
    if (d >= path->total_length) {
      d = 0.0F;
    }
  } else {
    if (d <= 0.0F) {
      *out_sample = (MtPathSample2){
          .position = path->points[0],
          .tangent = first_valid_tangent(path),
      };
      return MT_SUCCESS;
    }
    if (d >= path->total_length) {
      *out_sample = (MtPathSample2){
          .position = path->points[path->count - 1U],
          .tangent = last_valid_tangent(path),
      };
      return MT_SUCCESS;
    }
  }

  for (uint32_t i = 0U; i < (path->count - 1U); ++i) {
    if (!isfinite(path->cum_lengths[i]) ||
        !isfinite(path->cum_lengths[i + 1U])) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    if (d <= path->cum_lengths[i + 1U]) {
      const float seg_len = path->cum_lengths[i + 1U] - path->cum_lengths[i];
      const float local_t = seg_len > 1e-6F
                                ? clamp01((d - path->cum_lengths[i]) / seg_len)
                                : 0.0F;
      const MtVec2 a = path->points[i];
      const MtVec2 b = path->points[i + 1U];
      *out_sample = (MtPathSample2){
          .position = {a.x + ((b.x - a.x) * local_t),
                       a.y + ((b.y - a.y) * local_t)},
          .tangent = unit_dir(a, b),
      };
      return MT_SUCCESS;
    }
  }

  /* Kapali yolun son -> ilk segmenti */
  const MtVec2 a = path->points[path->count - 1U];
  const MtVec2 b = path->points[0];
  const float base = path->cum_lengths[path->count - 1U];
  if (!isfinite(base)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float seg_len = path->total_length - base;
  const float local_t = seg_len > 1e-6F ? clamp01((d - base) / seg_len) : 0.0F;
  *out_sample = (MtPathSample2){
      .position = {a.x + ((b.x - a.x) * local_t),
                   a.y + ((b.y - a.y) * local_t)},
      .tangent = unit_dir(a, b),
  };
  return MT_SUCCESS;
}
