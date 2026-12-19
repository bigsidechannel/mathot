#include <mathot/math2.h>
#include <math.h>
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
