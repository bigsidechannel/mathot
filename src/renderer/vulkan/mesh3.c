#include "internal.h"
#include <math.h>
#include <mathot/render3.h>
#include <string.h>

static const uint32_t mesh3_vert_spv[] =
#include "mesh3d.vert.inc"
    ;
static const uint32_t mesh3_frag_spv[] =
#include "mesh3d.frag.inc"
    ;

typedef struct {
  float mvp[16];
  float base_color[4];
  float light_dir_rough[4];
  float cam_pos_metal[4];
} MtMesh3Push;

typedef struct {
  MtVertex3 *verts;
  uint32_t *indices;
  uint32_t vcount;
  uint32_t icount;
  MtMesh3Push push;
} MtMesh3Job;

void mt_vk_mesh3_clear_jobs(MtRenderer *r) {
  if (!r || !r->mesh3_jobs) {
    return;
  }
  MtMesh3Job *jobs = (MtMesh3Job *)r->mesh3_jobs;
  for (uint32_t i = 0; i < r->mesh3_count; ++i) {
    free(jobs[i].verts);
    free(jobs[i].indices);
  }
  free(jobs);
  r->mesh3_jobs = NULL;
  r->mesh3_count = 0;
  r->mesh3_capacity = 0;
}

MtResult mt_vk_prepare_mesh3(MtRenderer *r) {
  if (r->mesh3_pipeline && r->mesh3_format == r->format) {
    return MT_SUCCESS;
  }
  if (r->mesh3_pipeline) {
    vkDestroyPipeline(r->device, r->mesh3_pipeline, NULL);
    r->mesh3_pipeline = VK_NULL_HANDLE;
  }
  if (!r->mesh3_layout) {
    const VkPushConstantRange range = {
        .stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
        .offset = 0,
        .size = sizeof(MtMesh3Push),
    };
    const VkPipelineLayoutCreateInfo li = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .pushConstantRangeCount = 1,
        .pPushConstantRanges = &range,
    };
    MT_VK_TRY(vkCreatePipelineLayout(r->device, &li, NULL, &r->mesh3_layout));
  }

  const VkVertexInputBindingDescription binding = {
      .binding = 0,
      .stride = sizeof(MtVertex3),
      .inputRate = VK_VERTEX_INPUT_RATE_VERTEX,
  };
  const VkVertexInputAttributeDescription attrs[2] = {
      {.location = 0,
       .binding = 0,
       .format = VK_FORMAT_R32G32B32_SFLOAT,
       .offset = (uint32_t)offsetof(MtVertex3, position)},
      {.location = 1,
       .binding = 0,
       .format = VK_FORMAT_R32G32B32_SFLOAT,
       .offset = (uint32_t)offsetof(MtVertex3, normal)},
  };
  const VkPipelineVertexInputStateCreateInfo input = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
      .vertexBindingDescriptionCount = 1,
      .pVertexBindingDescriptions = &binding,
      .vertexAttributeDescriptionCount = 2,
      .pVertexAttributeDescriptions = attrs,
  };

  const MtPipelineSpec spec = {
      .layout = r->mesh3_layout,
      .input = &input,
      .vertex = {mesh3_vert_spv, sizeof(mesh3_vert_spv)},
      .fragment = {mesh3_frag_spv, sizeof(mesh3_frag_spv)},
      .blend = false,
      .cull_back = true,
      .depth_test = true,
  };
  const MtResult res = mt_vk_pipeline(r, &spec, &r->mesh3_pipeline);
  if (res == MT_SUCCESS) {
    r->mesh3_format = r->format;
  }
  return res;
}

void mt_vk_record_mesh3(MtRenderer *r) {
  if (!r || r->mesh3_count == 0U || !r->mesh3_pipeline) {
    return;
  }
  MtMesh3Job *jobs = (MtMesh3Job *)r->mesh3_jobs;
  size_t total_vbytes = 0;
  size_t total_ibytes = 0;
  for (uint32_t i = 0; i < r->mesh3_count; ++i) {
    total_vbytes += (size_t)jobs[i].vcount * sizeof(MtVertex3);
    total_ibytes += (size_t)jobs[i].icount * sizeof(uint32_t);
  }
  if (total_vbytes == 0U || total_ibytes == 0U) {
    return;
  }

  if (r->mesh3_vb.size < total_vbytes) {
    mt_vk_free_buffer(r, &r->mesh3_vb);
    if (mt_vk_buffer(r, total_vbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,
                     &r->mesh3_vb) != MT_SUCCESS) {
      return;
    }
  }
  if (r->mesh3_ib.size < total_ibytes) {
    mt_vk_free_buffer(r, &r->mesh3_ib);
    if (mt_vk_buffer(r, total_ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT,
                     &r->mesh3_ib) != MT_SUCCESS) {
      return;
    }
  }

  void *vmap = NULL;
  void *imap = NULL;
  if (vmaMapMemory(r->allocator, r->mesh3_vb.allocation, &vmap) != VK_SUCCESS) {
    return;
  }
  if (vmaMapMemory(r->allocator, r->mesh3_ib.allocation, &imap) != VK_SUCCESS) {
    vmaUnmapMemory(r->allocator, r->mesh3_vb.allocation);
    return;
  }

  uint8_t *vdst = (uint8_t *)vmap;
  uint8_t *idst = (uint8_t *)imap;
  size_t voff = 0;
  size_t ioff = 0;
  for (uint32_t i = 0; i < r->mesh3_count; ++i) {
    const size_t vb = (size_t)jobs[i].vcount * sizeof(MtVertex3);
    const size_t ib = (size_t)jobs[i].icount * sizeof(uint32_t);
    const uint8_t *vs = (const uint8_t *)jobs[i].verts;
    const uint8_t *is = (const uint8_t *)jobs[i].indices;
    for (size_t k = 0; k < vb; ++k) {
      vdst[voff + k] = vs[k];
    }
    for (size_t k = 0; k < ib; ++k) {
      idst[ioff + k] = is[k];
    }
    voff += vb;
    ioff += ib;
  }
  vmaUnmapMemory(r->allocator, r->mesh3_vb.allocation);
  vmaUnmapMemory(r->allocator, r->mesh3_ib.allocation);

  vkCmdBindPipeline(r->command, VK_PIPELINE_BIND_POINT_GRAPHICS,
                    r->mesh3_pipeline);
  const VkDeviceSize zero = 0;
  vkCmdBindVertexBuffers(r->command, 0, 1, &r->mesh3_vb.buffer, &zero);
  vkCmdBindIndexBuffer(r->command, r->mesh3_ib.buffer, 0, VK_INDEX_TYPE_UINT32);

  int32_t base_v = 0;
  uint32_t first_i = 0;
  for (uint32_t i = 0; i < r->mesh3_count; ++i) {
    vkCmdPushConstants(r->command, r->mesh3_layout,
                       VK_SHADER_STAGE_VERTEX_BIT |
                           VK_SHADER_STAGE_FRAGMENT_BIT,
                       0, sizeof(MtMesh3Push), &jobs[i].push);
    vkCmdDrawIndexed(r->command, jobs[i].icount, 1, first_i, base_v, 0);
    r->stats.draw_calls++;
    base_v += (int32_t)jobs[i].vcount;
    first_i += jobs[i].icount;
  }
  mt_vk_mesh3_clear_jobs(r);
}

void mt_vk_drop_mesh3(MtRenderer *r) {
  if (!r) {
    return;
  }
  mt_vk_mesh3_clear_jobs(r);
  mt_vk_free_buffer(r, &r->mesh3_vb);
  mt_vk_free_buffer(r, &r->mesh3_ib);
  if (r->mesh3_pipeline) {
    vkDestroyPipeline(r->device, r->mesh3_pipeline, NULL);
    r->mesh3_pipeline = VK_NULL_HANDLE;
  }
  if (r->mesh3_layout) {
    vkDestroyPipelineLayout(r->device, r->mesh3_layout, NULL);
    r->mesh3_layout = VK_NULL_HANDLE;
  }
}

MtResult mt_renderer_mesh3(MtRenderer *renderer, const MtCamera3 *camera,
                           const MtMesh3 *mesh, const MtDraw3Params *params) {
  if (!renderer || !camera || !mesh || !mesh->vertices || !mesh->indices ||
      mesh->vertex_count == 0U || mesh->index_count == 0U ||
      (mesh->index_count % 3U) != 0U || !params) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  MtMat4 vp = {0};
  const MtResult cr = mt_camera3_view_proj(camera, &vp);
  if (cr != MT_SUCCESS) {
    return cr;
  }
  /* Vulkan clip uzayi: Y asagi artar ve Z [0, 1] araligindadir */
  vp.m[1] = -vp.m[1];
  vp.m[5] = -vp.m[5];
  vp.m[9] = -vp.m[9];
  vp.m[13] = -vp.m[13];
  vp.m[2] = (0.5F * vp.m[2]) + (0.5F * vp.m[3]);
  vp.m[6] = (0.5F * vp.m[6]) + (0.5F * vp.m[7]);
  vp.m[10] = (0.5F * vp.m[10]) + (0.5F * vp.m[11]);
  vp.m[14] = (0.5F * vp.m[14]) + (0.5F * vp.m[15]);

  if (renderer->mesh3_count == renderer->mesh3_capacity) {
    const uint32_t next_cap =
        renderer->mesh3_capacity > 0U ? (renderer->mesh3_capacity * 2U) : 8U;
    MtMesh3Job *grown =
        realloc(renderer->mesh3_jobs, (size_t)next_cap * sizeof(MtMesh3Job));
    if (!grown) {
      return MT_ERROR_OUT_OF_MEMORY;
    }
    renderer->mesh3_jobs = grown;
    renderer->mesh3_capacity = next_cap;
  }

  MtVertex3 *verts = calloc(mesh->vertex_count, sizeof(MtVertex3));
  uint32_t *inds = calloc(mesh->index_count, sizeof(uint32_t));
  if (!verts || !inds) {
    free(verts);
    free(inds);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  for (size_t i = 0; i < mesh->vertex_count; ++i) {
    const MtVertex3 v = mesh->vertices[i];
    const MtVec4 wp =
        mt_mat4_mul_vec4(params->model, (MtVec4){v.position.x, v.position.y,
                                                 v.position.z, 1.0F});
    const MtVec4 wn = mt_mat4_mul_vec4(
        params->model, (MtVec4){v.normal.x, v.normal.y, v.normal.z, 0.0F});
    verts[i].position = (MtVec3){wp.x, wp.y, wp.z};
    verts[i].normal = (MtVec3){wn.x, wn.y, wn.z};
  }
  for (size_t i = 0; i < mesh->index_count; ++i) {
    inds[i] = mesh->indices[i];
  }

  MtMesh3Push push = {0};
  for (size_t i = 0; i < 16U; ++i) {
    push.mvp[i] = vp.m[i];
  }
  push.base_color[0] = params->material.base_color.r;
  push.base_color[1] = params->material.base_color.g;
  push.base_color[2] = params->material.base_color.b;
  push.base_color[3] = params->material.base_color.a;
  push.light_dir_rough[0] = params->light.direction.x;
  push.light_dir_rough[1] = params->light.direction.y;
  push.light_dir_rough[2] = params->light.direction.z;
  push.light_dir_rough[3] = params->material.roughness;
  push.cam_pos_metal[0] = camera->position.x;
  push.cam_pos_metal[1] = camera->position.y;
  push.cam_pos_metal[2] = camera->position.z;
  push.cam_pos_metal[3] = params->material.metallic;

  MtMesh3Job *jobs = (MtMesh3Job *)renderer->mesh3_jobs;
  jobs[renderer->mesh3_count++] = (MtMesh3Job){
      .verts = verts,
      .indices = inds,
      .vcount = (uint32_t)mesh->vertex_count,
      .icount = (uint32_t)mesh->index_count,
      .push = push,
  };
  return MT_SUCCESS;
}

MtResult mt_renderer_scene3(MtRenderer *renderer, const MtCamera3 *camera,
                            const MtScene3 *scene, const MtMesh3 *mesh,
                            MtDirLight3 light) {
  if (!renderer || !camera || !scene || !mesh) {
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
    const MtResult dr = mt_renderer_mesh3(renderer, camera, mesh, &params);
    if (dr != MT_SUCCESS) {
      return dr;
    }
  }
  return MT_SUCCESS;
}
