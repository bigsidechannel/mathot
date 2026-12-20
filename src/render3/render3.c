#include <math.h>
#include <mathot/render3.h>
#include <stddef.h>

static float clamp01(float v) {
  if (v < 0.0F) {
    return 0.0F;
  }
  if (v > 1.0F) {
    return 1.0F;
  }
  return v;
}

static uint8_t to_u8(float v) { return (uint8_t)lroundf(clamp01(v) * 255.0F); }

static const MtVertex3 k_cube_verts[24] = {
    /* +Z on yuz */
    {{-0.5F, -0.5F, 0.5F}, {0.0F, 0.0F, 1.0F}},
    {{0.5F, -0.5F, 0.5F}, {0.0F, 0.0F, 1.0F}},
    {{0.5F, 0.5F, 0.5F}, {0.0F, 0.0F, 1.0F}},
    {{-0.5F, 0.5F, 0.5F}, {0.0F, 0.0F, 1.0F}},
    /* -Z arka yuz */
    {{0.5F, -0.5F, -0.5F}, {0.0F, 0.0F, -1.0F}},
    {{-0.5F, -0.5F, -0.5F}, {0.0F, 0.0F, -1.0F}},
    {{-0.5F, 0.5F, -0.5F}, {0.0F, 0.0F, -1.0F}},
    {{0.5F, 0.5F, -0.5F}, {0.0F, 0.0F, -1.0F}},
    /* +X sag yuz */
    {{0.5F, -0.5F, 0.5F}, {1.0F, 0.0F, 0.0F}},
    {{0.5F, -0.5F, -0.5F}, {1.0F, 0.0F, 0.0F}},
    {{0.5F, 0.5F, -0.5F}, {1.0F, 0.0F, 0.0F}},
    {{0.5F, 0.5F, 0.5F}, {1.0F, 0.0F, 0.0F}},
    /* -X sol yuz */
    {{-0.5F, -0.5F, -0.5F}, {-1.0F, 0.0F, 0.0F}},
    {{-0.5F, -0.5F, 0.5F}, {-1.0F, 0.0F, 0.0F}},
    {{-0.5F, 0.5F, 0.5F}, {-1.0F, 0.0F, 0.0F}},
    {{-0.5F, 0.5F, -0.5F}, {-1.0F, 0.0F, 0.0F}},
    /* +Y ust yuz */
    {{-0.5F, 0.5F, 0.5F}, {0.0F, 1.0F, 0.0F}},
    {{0.5F, 0.5F, 0.5F}, {0.0F, 1.0F, 0.0F}},
    {{0.5F, 0.5F, -0.5F}, {0.0F, 1.0F, 0.0F}},
    {{-0.5F, 0.5F, -0.5F}, {0.0F, 1.0F, 0.0F}},
    /* -Y alt yuz */
    {{-0.5F, -0.5F, -0.5F}, {0.0F, -1.0F, 0.0F}},
    {{0.5F, -0.5F, -0.5F}, {0.0F, -1.0F, 0.0F}},
    {{0.5F, -0.5F, 0.5F}, {0.0F, -1.0F, 0.0F}},
    {{-0.5F, -0.5F, 0.5F}, {0.0F, -1.0F, 0.0F}},
};

static const uint32_t k_cube_indices[36] = {
    0,  1,  2,  0,  2,  3,  4,  5,  6,  4,  6,  7,  8,  9,  10, 8,  10, 11,
    12, 13, 14, 12, 14, 15, 16, 17, 18, 16, 18, 19, 20, 21, 22, 20, 22, 23,
};

MtMesh3 mt_mesh3_unit_cube(void) {
  return (MtMesh3){
      .vertices = k_cube_verts,
      .vertex_count = 24U,
      .indices = k_cube_indices,
      .index_count = 36U,
  };
}

MtColor mt_pbr_shade(MtVec3 normal, MtVec3 view_dir,
                     const MtDraw3Params *params) {
  if (!params) {
    return (MtColor){0.0F, 0.0F, 0.0F, 1.0F};
  }
  MtVec3 n = {0.0F, 1.0F, 0.0F};
  MtVec3 v = {0.0F, 0.0F, 1.0F};
  MtVec3 l = {0.0F, 1.0F, 0.0F};
  (void)mt_vec3_normalize(normal, &n);
  (void)mt_vec3_normalize(view_dir, &v);
  (void)mt_vec3_normalize(params->light.direction, &l);

  const float ndl = fmaxf(0.0F, mt_vec3_dot(n, l));
  MtVec3 h = {0.0F, 1.0F, 0.0F};
  (void)mt_vec3_normalize(mt_vec3_add(l, v), &h);
  const float ndh = fmaxf(0.0F, mt_vec3_dot(n, h));

  const float rough = clamp01(params->material.roughness);
  const float metal = clamp01(params->material.metallic);
  const float shininess = 4.0F + ((1.0F - rough) * 60.0F);
  const float spec_pow = ndl > 0.0F ? powf(ndh, shininess) : 0.0F;
  const float spec_scale = (0.15F + (0.85F * metal)) * (1.0F - (0.6F * rough));
  const float diff_scale = (1.0F - (0.75F * metal)) * ndl;

  const float amb = clamp01(params->light.ambient);
  const float inten = fmaxf(0.0F, params->light.intensity);
  const MtColor base = params->material.base_color;
  const MtColor lc = params->light.color;

  const float r = (base.r * (amb + (diff_scale * inten * lc.r))) +
                  (spec_pow * spec_scale * inten * lc.r);
  const float g = (base.g * (amb + (diff_scale * inten * lc.g))) +
                  (spec_pow * spec_scale * inten * lc.g);
  const float b = (base.b * (amb + (diff_scale * inten * lc.b))) +
                  (spec_pow * spec_scale * inten * lc.b);
  return (MtColor){clamp01(r), clamp01(g), clamp01(b), clamp01(base.a)};
}

MtResult mt_render3_clear(MtRender3Target *target, MtColor clear) {
  if (!target || !target->rgba || !target->depth || target->width == 0U ||
      target->height == 0U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t total = (size_t)target->width * (size_t)target->height;
  const uint8_t cr = to_u8(clear.r);
  const uint8_t cg = to_u8(clear.g);
  const uint8_t cb = to_u8(clear.b);
  const uint8_t ca = to_u8(clear.a);
  for (size_t i = 0; i < total; ++i) {
    target->rgba[(i * 4U) + 0U] = cr;
    target->rgba[(i * 4U) + 1U] = cg;
    target->rgba[(i * 4U) + 2U] = cb;
    target->rgba[(i * 4U) + 3U] = ca;
    target->depth[i] = 1.0F;
  }
  return MT_SUCCESS;
}

static float edge_fn(MtVec2 a, MtVec2 b, MtVec2 c) {
  return ((c.x - a.x) * (b.y - a.y)) - ((c.y - a.y) * (b.x - a.x));
}

MtResult mt_render3_draw_mesh(MtRender3Target *target, const MtCamera3 *camera,
                              const MtMesh3 *mesh,
                              const MtDraw3Params *params) {
  if (!target || !target->rgba || !target->depth || target->width == 0U ||
      target->height == 0U || !camera || !mesh || !mesh->vertices ||
      !mesh->indices || (mesh->index_count % 3U) != 0U || !params) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtMat4 vp = {0};
  const MtResult cr = mt_camera3_view_proj(camera, &vp);
  if (cr != MT_SUCCESS) {
    return cr;
  }
  const MtMat4 mvp = mt_mat4_mul(vp, params->model);
  const float fw = (float)target->width;
  const float fh = (float)target->height;

  for (size_t t = 0; t + 2U < mesh->index_count; t += 3U) {
    const uint32_t i0 = mesh->indices[t + 0U];
    const uint32_t i1 = mesh->indices[t + 1U];
    const uint32_t i2 = mesh->indices[t + 2U];
    if (i0 >= mesh->vertex_count || i1 >= mesh->vertex_count ||
        i2 >= mesh->vertex_count) {
      return MT_ERROR_INVALID_ARGUMENT;
    }

    const MtVertex3 v0 = mesh->vertices[i0];
    const MtVertex3 v1 = mesh->vertices[i1];
    const MtVertex3 v2 = mesh->vertices[i2];

    const MtVec4 c0 = mt_mat4_mul_vec4(
        mvp, (MtVec4){v0.position.x, v0.position.y, v0.position.z, 1.0F});
    const MtVec4 c1 = mt_mat4_mul_vec4(
        mvp, (MtVec4){v1.position.x, v1.position.y, v1.position.z, 1.0F});
    const MtVec4 c2 = mt_mat4_mul_vec4(
        mvp, (MtVec4){v2.position.x, v2.position.y, v2.position.z, 1.0F});
    if (c0.w <= 1e-4F || c1.w <= 1e-4F || c2.w <= 1e-4F) {
      continue;
    }

    const float sx0 = ((c0.x / c0.w) * 0.5F + 0.5F) * fw;
    const float sy0 = (0.5F - ((c0.y / c0.w) * 0.5F)) * fh;
    const float sz0 = ((c0.z / c0.w) * 0.5F) + 0.5F;

    const float sx1 = ((c1.x / c1.w) * 0.5F + 0.5F) * fw;
    const float sy1 = (0.5F - ((c1.y / c1.w) * 0.5F)) * fh;
    const float sz1 = ((c1.z / c1.w) * 0.5F) + 0.5F;

    const float sx2 = ((c2.x / c2.w) * 0.5F + 0.5F) * fw;
    const float sy2 = (0.5F - ((c2.y / c2.w) * 0.5F)) * fh;
    const float sz2 = ((c2.z / c2.w) * 0.5F) + 0.5F;

    const MtVec2 p0 = {sx0, sy0};
    const MtVec2 p1 = {sx1, sy1};
    const MtVec2 p2 = {sx2, sy2};
    const float area = edge_fn(p0, p1, p2);
    if (area >= -1e-5F) {
      /* Arka yuz budamasi (ekran y asagi artar, CCW alan negatiftir) */
      continue;
    }
    const float inv_area = 1.0F / area;

    /* Dunya uzayi yuzey normali ve PBR golgeleme */
    const MtVec4 wn4 = mt_mat4_mul_vec4(
        params->model, (MtVec4){v0.normal.x, v0.normal.y, v0.normal.z, 0.0F});
    const MtVec4 wp4 =
        mt_mat4_mul_vec4(params->model, (MtVec4){v0.position.x, v0.position.y,
                                                 v0.position.z, 1.0F});
    const MtVec3 view_dir =
        mt_vec3_sub(camera->position, (MtVec3){wp4.x, wp4.y, wp4.z});
    const MtColor shaded =
        mt_pbr_shade((MtVec3){wn4.x, wn4.y, wn4.z}, view_dir, params);
    const uint8_t pr = to_u8(shaded.r);
    const uint8_t pg = to_u8(shaded.g);
    const uint8_t pb = to_u8(shaded.b);
    const uint8_t pa = to_u8(shaded.a);

    const float minxf = fmaxf(0.0F, fminf(sx0, fminf(sx1, sx2)));
    const float maxxf = fminf(fw - 1.0F, fmaxf(sx0, fmaxf(sx1, sx2)));
    const float minyf = fmaxf(0.0F, fminf(sy0, fminf(sy1, sy2)));
    const float maxyf = fminf(fh - 1.0F, fmaxf(sy0, fmaxf(sy1, sy2)));
    if (minxf > maxxf || minyf > maxyf) {
      continue;
    }

    const uint32_t x0 = (uint32_t)minxf;
    const uint32_t x1 = (uint32_t)maxxf;
    const uint32_t y0 = (uint32_t)minyf;
    const uint32_t y1 = (uint32_t)maxyf;

    for (uint32_t py = y0; py <= y1; ++py) {
      const float cy = (float)py + 0.5F;
      for (uint32_t px = x0; px <= x1; ++px) {
        const MtVec2 pc = {(float)px + 0.5F, cy};
        const float w0 = edge_fn(p1, p2, pc) * inv_area;
        const float w1 = edge_fn(p2, p0, pc) * inv_area;
        const float w2 = edge_fn(p0, p1, pc) * inv_area;
        if (w0 < 0.0F || w1 < 0.0F || w2 < 0.0F) {
          continue;
        }
        const float z = (w0 * sz0) + (w1 * sz1) + (w2 * sz2);
        if (z < 0.0F || z > 1.0F) {
          continue;
        }
        const size_t pidx = ((size_t)py * (size_t)target->width) + (size_t)px;
        if (z < target->depth[pidx]) {
          target->depth[pidx] = z;
          target->rgba[(pidx * 4U) + 0U] = pr;
          target->rgba[(pidx * 4U) + 1U] = pg;
          target->rgba[(pidx * 4U) + 2U] = pb;
          target->rgba[(pidx * 4U) + 3U] = pa;
        }
      }
    }
  }
  return MT_SUCCESS;
}

MtResult mt_render3_draw_scene(MtRender3Target *target, const MtCamera3 *camera,
                               const MtScene3 *scene, const MtMesh3 *mesh,
                               MtDirLight3 light) {
  if (!target || !camera || !scene || !mesh) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  for (size_t i = 0; i < scene->count; ++i) {
    MtMat4 world = {0};
    const MtResult wr = mt_scene3_world_matrix(scene, i, &world);
    if (wr != MT_SUCCESS) {
      return wr;
    }
    const MtDraw3Params params = {
        .model = world,
        .material = scene->nodes[i].material,
        .light = light,
    };
    const MtResult dr = mt_render3_draw_mesh(target, camera, mesh, &params);
    if (dr != MT_SUCCESS) {
      return dr;
    }
  }
  return MT_SUCCESS;
}
