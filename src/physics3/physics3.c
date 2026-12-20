#include <math.h>
#include <mathot/physics3.h>

static bool vec3_ok(MtVec3 v) {
  return isfinite(v.x) && isfinite(v.y) && isfinite(v.z);
}

static bool aabb3_ok(MtAabb3 b) {
  return vec3_ok(b.min) && vec3_ok(b.max) && b.min.x <= b.max.x &&
         b.min.y <= b.max.y && b.min.z <= b.max.z;
}

static bool sphere3_ok(MtSphere3 s) {
  return vec3_ok(s.center) && isfinite(s.radius) && s.radius >= 0.0F;
}

MtResult mt_collide_aabb3(MtAabb3 a, MtAabb3 b, bool *out_hit) {
  if (!out_hit || !aabb3_ok(a) || !aabb3_ok(b)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *out_hit = (a.min.x <= b.max.x && a.max.x >= b.min.x) &&
             (a.min.y <= b.max.y && a.max.y >= b.min.y) &&
             (a.min.z <= b.max.z && a.max.z >= b.min.z);
  return MT_SUCCESS;
}

MtResult mt_collide_sphere3(MtSphere3 a, MtSphere3 b, bool *out_hit) {
  if (!out_hit || !sphere3_ok(a) || !sphere3_ok(b)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const MtVec3 d = mt_vec3_sub(b.center, a.center);
  const float r = a.radius + b.radius;
  *out_hit = mt_vec3_dot(d, d) <= (r * r);
  return MT_SUCCESS;
}

MtResult mt_raycast_aabb3(MtRay3 ray, MtAabb3 box, MtRayHit3 *out) {
  if (!out || !vec3_ok(ray.origin) || !isfinite(ray.max_dist) ||
      ray.max_dist <= 0.0F || !aabb3_ok(box)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec3 dir = {0};
  if (mt_vec3_normalize(ray.direction, &dir) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  *out = (MtRayHit3){0};
  float tmin = 0.0F;
  float tmax = ray.max_dist;
  MtVec3 hit_normal = {0.0F, 0.0F, 0.0F};

  const float o[3] = {ray.origin.x, ray.origin.y, ray.origin.z};
  const float d[3] = {dir.x, dir.y, dir.z};
  const float bmin[3] = {box.min.x, box.min.y, box.min.z};
  const float bmax[3] = {box.max.x, box.max.y, box.max.z};

  for (int axis = 0; axis < 3; ++axis) {
    if (fabsf(d[axis]) < 1e-8F) {
      if (o[axis] < bmin[axis] || o[axis] > bmax[axis]) {
        return MT_SUCCESS;
      }
    } else {
      const float inv = 1.0F / d[axis];
      float t1 = (bmin[axis] - o[axis]) * inv;
      float t2 = (bmax[axis] - o[axis]) * inv;
      float nsign = -1.0F;
      if (t1 > t2) {
        const float tmp = t1;
        t1 = t2;
        t2 = tmp;
        nsign = 1.0F;
      }
      if (t1 > tmin) {
        tmin = t1;
        hit_normal = (MtVec3){
            axis == 0 ? nsign : 0.0F,
            axis == 1 ? nsign : 0.0F,
            axis == 2 ? nsign : 0.0F,
        };
      }
      if (t2 < tmax) {
        tmax = t2;
      }
      if (tmin > tmax) {
        return MT_SUCCESS;
      }
    }
  }

  out->hit = true;
  out->distance = tmin;
  out->point = (MtVec3){
      ray.origin.x + (dir.x * tmin),
      ray.origin.y + (dir.y * tmin),
      ray.origin.z + (dir.z * tmin),
  };
  out->normal = hit_normal;
  return MT_SUCCESS;
}

MtResult mt_raycast_sphere3(MtRay3 ray, MtSphere3 sphere, MtRayHit3 *out) {
  if (!out || !vec3_ok(ray.origin) || !isfinite(ray.max_dist) ||
      ray.max_dist <= 0.0F || !sphere3_ok(sphere)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtVec3 dir = {0};
  if (mt_vec3_normalize(ray.direction, &dir) != MT_SUCCESS) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  *out = (MtRayHit3){0};
  const MtVec3 oc = mt_vec3_sub(ray.origin, sphere.center);
  const float b = mt_vec3_dot(oc, dir);
  const float c = mt_vec3_dot(oc, oc) - (sphere.radius * sphere.radius);
  const float disc = (b * b) - c;
  if (disc < 0.0F) {
    return MT_SUCCESS;
  }
  const float root = sqrtf(disc);
  float t = -b - root;
  if (t < 0.0F) {
    t = -b + root;
  }
  if (t < 0.0F || t > ray.max_dist) {
    return MT_SUCCESS;
  }

  out->hit = true;
  out->distance = t;
  out->point = (MtVec3){
      ray.origin.x + (dir.x * t),
      ray.origin.y + (dir.y * t),
      ray.origin.z + (dir.z * t),
  };
  MtVec3 n = {0};
  if (mt_vec3_normalize(mt_vec3_sub(out->point, sphere.center), &n) ==
      MT_SUCCESS) {
    out->normal = n;
  }
  return MT_SUCCESS;
}
