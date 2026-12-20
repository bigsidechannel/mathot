#include <math.h>
#include <mathot/math3.h>
#include <stddef.h>

static bool vec3_finite(MtVec3 v) {
  return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

MtVec3 mt_vec3_add(MtVec3 a, MtVec3 b) {
  return (MtVec3){a.x + b.x, a.y + b.y, a.z + b.z};
}

MtVec3 mt_vec3_sub(MtVec3 a, MtVec3 b) {
  return (MtVec3){a.x - b.x, a.y - b.y, a.z - b.z};
}

float mt_vec3_dot(MtVec3 a, MtVec3 b) {
  return (a.x * b.x) + (a.y * b.y) + (a.z * b.z);
}

MtVec3 mt_vec3_cross(MtVec3 a, MtVec3 b) {
  return (MtVec3){
      (a.y * b.z) - (a.z * b.y),
      (a.z * b.x) - (a.x * b.z),
      (a.x * b.y) - (a.y * b.x),
  };
}

MtResult mt_vec3_normalize(MtVec3 value, MtVec3 *out) {
  if (!out || !vec3_finite(value)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float len_sq = mt_vec3_dot(value, value);
  if (!isfinite(len_sq) || len_sq <= 1e-12F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float inv = 1.0F / sqrtf(len_sq);
  *out = (MtVec3){value.x * inv, value.y * inv, value.z * inv};
  return MT_SUCCESS;
}

MtResult mt_quat_from_axis_angle(MtVec3 axis, float radians, MtQuat *out) {
  if (!out || !isfinite(radians)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec3 n = {0};
  if (mt_vec3_normalize(axis, &n) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float half = radians * 0.5F;
  const float s = sinf(half);
  const float c = cosf(half);
  *out = (MtQuat){n.x * s, n.y * s, n.z * s, c};
  return MT_SUCCESS;
}

MtQuat mt_quat_mul(MtQuat a, MtQuat b) {
  return (MtQuat){
      (a.w * b.x) + (a.x * b.w) + (a.y * b.z) - (a.z * b.y),
      (a.w * b.y) - (a.x * b.z) + (a.y * b.w) + (a.z * b.x),
      (a.w * b.z) + (a.x * b.y) - (a.y * b.x) + (a.z * b.w),
      (a.w * b.w) - (a.x * b.x) - (a.y * b.y) - (a.z * b.z),
  };
}

MtVec3 mt_quat_rotate_vec3(MtQuat q, MtVec3 v) {
  const MtVec3 qv = {q.x, q.y, q.z};
  const MtVec3 t0 = mt_vec3_cross(qv, v);
  const MtVec3 t = {t0.x * 2.0F, t0.y * 2.0F, t0.z * 2.0F};
  const MtVec3 ct = mt_vec3_cross(qv, t);
  return (MtVec3){
      v.x + (q.w * t.x) + ct.x,
      v.y + (q.w * t.y) + ct.y,
      v.z + (q.w * t.z) + ct.z,
  };
}

MtMat4 mt_mat4_identity(void) {
  MtMat4 r = {0};
  r.m[0] = 1.0F;
  r.m[5] = 1.0F;
  r.m[10] = 1.0F;
  r.m[15] = 1.0F;
  return r;
}

MtMat4 mt_mat4_mul(MtMat4 a, MtMat4 b) {
  MtMat4 out = {0};
  for (size_t col = 0; col < 4U; ++col) {
    for (size_t row = 0; row < 4U; ++row) {
      float sum = 0.0F;
      for (size_t k = 0; k < 4U; ++k) {
        sum += a.m[(k * 4U) + row] * b.m[(col * 4U) + k];
      }
      out.m[(col * 4U) + row] = sum;
    }
  }
  return out;
}

MtVec4 mt_mat4_mul_vec4(MtMat4 m, MtVec4 v) {
  return (MtVec4){
      (m.m[0] * v.x) + (m.m[4] * v.y) + (m.m[8] * v.z) + (m.m[12] * v.w),
      (m.m[1] * v.x) + (m.m[5] * v.y) + (m.m[9] * v.z) + (m.m[13] * v.w),
      (m.m[2] * v.x) + (m.m[6] * v.y) + (m.m[10] * v.z) + (m.m[14] * v.w),
      (m.m[3] * v.x) + (m.m[7] * v.y) + (m.m[11] * v.z) + (m.m[15] * v.w),
  };
}

MtResult mt_camera3_view_proj(const MtCamera3 *camera, MtMat4 *out) {
  if (!camera || !out || !vec3_finite(camera->position) ||
      !vec3_finite(camera->target) || !vec3_finite(camera->up) ||
      !isfinite(camera->fov_radians) || camera->fov_radians <= 0.05F ||
      camera->fov_radians >= 3.09F || !isfinite(camera->aspect) ||
      camera->aspect <= 0.0F || !isfinite(camera->near_plane) ||
      camera->near_plane <= 0.0F || !isfinite(camera->far_plane) ||
      camera->far_plane <= camera->near_plane) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtVec3 f = {0};
  if (mt_vec3_normalize(mt_vec3_sub(camera->target, camera->position), &f) !=
      MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec3 s = {0};
  if (mt_vec3_normalize(mt_vec3_cross(f, camera->up), &s) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtVec3 u = mt_vec3_cross(s, f);

  MtMat4 view = mt_mat4_identity();
  view.m[0] = s.x;
  view.m[4] = s.y;
  view.m[8] = s.z;
  view.m[1] = u.x;
  view.m[5] = u.y;
  view.m[9] = u.z;
  view.m[2] = -f.x;
  view.m[6] = -f.y;
  view.m[10] = -f.z;
  view.m[12] = -mt_vec3_dot(s, camera->position);
  view.m[13] = -mt_vec3_dot(u, camera->position);
  view.m[14] = mt_vec3_dot(f, camera->position);

  const float tan_half = tanf(camera->fov_radians * 0.5F);
  const float f_len = camera->far_plane - camera->near_plane;
  MtMat4 proj = {0};
  proj.m[0] = 1.0F / (camera->aspect * tan_half);
  proj.m[5] = 1.0F / tan_half;
  proj.m[10] = -(camera->far_plane + camera->near_plane) / f_len;
  proj.m[11] = -1.0F;
  proj.m[14] = -(2.0F * camera->far_plane * camera->near_plane) / f_len;

  *out = mt_mat4_mul(proj, view);
  return MT_SUCCESS;
}

MtResult mt_camera3_in_frustum(const MtCamera3 *camera, MtVec3 center,
                               float radius, bool *out_visible) {
  if (!camera || !out_visible || !vec3_finite(center) || !isfinite(radius) ||
      radius < 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtMat4 vp = {0};
  const MtResult r = mt_camera3_view_proj(camera, &vp);
  if (r != MT_SUCCESS) {
    return r;
  }

  /* Gribb-Hartmann duzlem cikarimi: 6 duzlem (sol, sag, alt, ust, yakin, uzak)
   */
  const float planes[6][4] = {
      {vp.m[3] + vp.m[0], vp.m[7] + vp.m[4], vp.m[11] + vp.m[8],
       vp.m[15] + vp.m[12]},
      {vp.m[3] - vp.m[0], vp.m[7] - vp.m[4], vp.m[11] - vp.m[8],
       vp.m[15] - vp.m[12]},
      {vp.m[3] + vp.m[1], vp.m[7] + vp.m[5], vp.m[11] + vp.m[9],
       vp.m[15] + vp.m[13]},
      {vp.m[3] - vp.m[1], vp.m[7] - vp.m[5], vp.m[11] - vp.m[9],
       vp.m[15] - vp.m[13]},
      {vp.m[3] + vp.m[2], vp.m[7] + vp.m[6], vp.m[11] + vp.m[10],
       vp.m[15] + vp.m[14]},
      {vp.m[3] - vp.m[2], vp.m[7] - vp.m[6], vp.m[11] - vp.m[10],
       vp.m[15] - vp.m[14]},
  };

  for (size_t i = 0; i < 6U; ++i) {
    const float nx = planes[i][0];
    const float ny = planes[i][1];
    const float nz = planes[i][2];
    const float d = planes[i][3];
    const float len = sqrtf((nx * nx) + (ny * ny) + (nz * nz));
    if (len <= 1e-12F) {
      continue;
    }
    const float dist =
        ((nx * center.x) + (ny * center.y) + (nz * center.z) + d) / len;
    if (dist < -radius) {
      *out_visible = false;
      return MT_SUCCESS;
    }
  }
  *out_visible = true;
  return MT_SUCCESS;
}

MtResult mt_orbit_camera3_rotate(MtOrbitCamera3 *orbit, MtVec2 delta_angles) {
  if (!orbit || !isfinite(delta_angles.x) || !isfinite(delta_angles.y) ||
      !isfinite(orbit->yaw) || !isfinite(orbit->pitch)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  orbit->yaw += delta_angles.x;
  orbit->pitch += delta_angles.y;
  if (orbit->pitch > 1.50F) {
    orbit->pitch = 1.50F;
  } else if (orbit->pitch < -1.50F) {
    orbit->pitch = -1.50F;
  }
  return MT_SUCCESS;
}

MtResult mt_orbit_camera3_zoom(MtOrbitCamera3 *orbit, float factor) {
  if (!orbit || !isfinite(factor) || factor <= 0.0F ||
      !isfinite(orbit->distance) || orbit->distance <= 0.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  float d = orbit->distance * factor;
  if (d < 0.25F) {
    d = 0.25F;
  } else if (d > 200.0F) {
    d = 200.0F;
  }
  orbit->distance = d;
  return MT_SUCCESS;
}

MtResult mt_orbit_camera3_to_camera(const MtOrbitCamera3 *orbit,
                                    MtCamera3 *out) {
  if (!orbit || !out || !vec3_finite(orbit->target) || !isfinite(orbit->yaw) ||
      !isfinite(orbit->pitch) || !isfinite(orbit->distance) ||
      orbit->distance <= 0.1F || !isfinite(orbit->fov_radians) ||
      !isfinite(orbit->aspect) || !isfinite(orbit->near_plane) ||
      !isfinite(orbit->far_plane)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const float cp = cosf(orbit->pitch);
  const float sp = sinf(orbit->pitch);
  const float cy = cosf(orbit->yaw);
  const float sy = sinf(orbit->yaw);
  const MtVec3 pos = {
      orbit->target.x + (orbit->distance * cp * sy),
      orbit->target.y + (orbit->distance * sp),
      orbit->target.z + (orbit->distance * cp * cy),
  };
  *out = (MtCamera3){
      .position = pos,
      .target = orbit->target,
      .up = {0.0F, 1.0F, 0.0F},
      .fov_radians = orbit->fov_radians,
      .aspect = orbit->aspect,
      .near_plane = orbit->near_plane,
      .far_plane = orbit->far_plane,
  };
  return MT_SUCCESS;
}
