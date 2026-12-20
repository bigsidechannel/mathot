#include <mathot/math2.h>
#include <math.h>
#include <float.h>
#include <stddef.h>

MtVec2 mt_vec2_add(MtVec2 a, MtVec2 b) {
  return (MtVec2){a.x + b.x, a.y + b.y};
}

MtVec2 mt_vec2_sub(MtVec2 a, MtVec2 b) {
  return (MtVec2){a.x - b.x, a.y - b.y};
}

MtResult mt_vec2_normalize(MtVec2 value, MtVec2 *out) {
  if (!out || !isfinite(value.x) || !isfinite(value.y) ||
      (value.x == 0 && value.y == 0))
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "math", "normalize",
                   "Expected a nonzero finite vector and output");
  // İki FLT_MAX bileşeninin uzunluğu float aralığını aşabilir.
  const double length = hypot((double)value.x, (double)value.y);
  *out = (MtVec2){(float)(value.x / length), (float)(value.y / length)};
  return MT_SUCCESS;
}

MtTransform2 mt_transform2_identity(void) {
  return (MtTransform2){.scale = {1, 1}};
}

MtVec2 mt_transform2_point(MtTransform2 transform, MtVec2 point) {
  const float c = cosf(transform.radians);
  const float s = sinf(transform.radians);
  const float x = point.x * transform.scale.x;
  const float y = point.y * transform.scale.y;
  return mt_vec2_add((MtVec2){c * x - s * y, s * x + c * y},
                     transform.translation);
}

static MtResult camera_point(MtCamera2 camera, uint32_t width, uint32_t height,
                             MtVec2 point, MtVec2 *out, bool to_screen) {
  if (!out || !width || !height || !isfinite(point.x) || !isfinite(point.y) ||
      !isfinite(camera.position.x) || !isfinite(camera.position.y) ||
      !isfinite(camera.radians) || !isfinite(camera.zoom) || camera.zoom <= 0)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "math", "camera",
                   "Expected a finite point, valid camera, extent and output");

  // Ara değerler float aralığını aşsa bile sonucun temsilini denetle.
  const double c = cos(camera.radians), s = sin(camera.radians);
  const double cx = width * 0.5, cy = height * 0.5;
  double x, y;
  if (to_screen) {
    const double dx = (double)point.x - camera.position.x;
    const double dy = (double)point.y - camera.position.y;
    x = cx + (c * dx + s * dy) * camera.zoom;
    y = cy - (c * dy - s * dx) * camera.zoom;
  } else {
    const double dx = (point.x - cx) / camera.zoom;
    const double dy = (cy - point.y) / camera.zoom;
    x = camera.position.x + c * dx - s * dy;
    y = camera.position.y + s * dx + c * dy;
  }
  if (fabs(x) > FLT_MAX || fabs(y) > FLT_MAX)
    return MT_FAIL(NULL, MT_ERROR_INVALID_ARGUMENT, "math", "camera",
                   "Camera result exceeds float range");
  *out = (MtVec2){(float)x, (float)y};
  return MT_SUCCESS;
}

MtResult mt_camera2_world_to_screen(MtCamera2 camera, uint32_t width,
                                    uint32_t height, MtVec2 world,
                                    MtVec2 *out) {
  return camera_point(camera, width, height, world, out, true);
}

MtResult mt_camera2_screen_to_world(MtCamera2 camera, uint32_t width,
                                    uint32_t height, MtVec2 screen,
                                    MtVec2 *out) {
  return camera_point(camera, width, height, screen, out, false);
}
