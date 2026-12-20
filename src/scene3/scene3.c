#include <math.h>
#include <mathot/scene3.h>
#include <stddef.h>
#include <string.h>

static uint32_t read_u32_le(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8U) | ((uint32_t)p[2] << 16U) |
         ((uint32_t)p[3] << 24U);
}

static bool bytes_contain(const uint8_t *haystack, size_t hlen,
                          const char *needle) {
  const size_t nlen = strlen(needle);
  if (nlen == 0U || nlen > hlen) {
    return false;
  }
  for (size_t i = 0; i + nlen <= hlen; ++i) {
    bool match = true;
    for (size_t j = 0; j < nlen; ++j) {
      if (haystack[i + j] != (uint8_t)needle[j]) {
        match = false;
        break;
      }
    }
    if (match) {
      return true;
    }
  }
  return false;
}

static MtMat4 trs_matrix(MtVec3 pos, MtQuat q, MtVec3 scale) {
  const float xx = q.x * q.x;
  const float yy = q.y * q.y;
  const float zz = q.z * q.z;
  const float xy = q.x * q.y;
  const float xz = q.x * q.z;
  const float yz = q.y * q.z;
  const float wx = q.w * q.x;
  const float wy = q.w * q.y;
  const float wz = q.w * q.z;

  MtMat4 m = mt_mat4_identity();
  m.m[0] = (1.0F - (2.0F * (yy + zz))) * scale.x;
  m.m[1] = (2.0F * (xy + wz)) * scale.x;
  m.m[2] = (2.0F * (xz - wy)) * scale.x;

  m.m[4] = (2.0F * (xy - wz)) * scale.y;
  m.m[5] = (1.0F - (2.0F * (xx + zz))) * scale.y;
  m.m[6] = (2.0F * (yz + wx)) * scale.y;

  m.m[8] = (2.0F * (xz + wy)) * scale.z;
  m.m[9] = (2.0F * (yz - wx)) * scale.z;
  m.m[10] = (1.0F - (2.0F * (xx + yy))) * scale.z;

  m.m[12] = pos.x;
  m.m[13] = pos.y;
  m.m[14] = pos.z;
  return m;
}

MtResult mt_scene3_init(MtScene3 *scene) {
  if (!scene) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  *scene = (MtScene3){0};
  return MT_SUCCESS;
}

MtResult mt_scene3_add_node(MtScene3 *scene, const MtScene3Node *node,
                            size_t *out_index) {
  if (!scene || !node || scene->count >= MT_SCENE3_MAX_NODES) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (node->parent < -1 ||
      (node->parent >= 0 && (size_t)node->parent >= scene->count)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  if (!isfinite(node->material.metallic) || node->material.metallic < 0.0F ||
      node->material.metallic > 1.0F || !isfinite(node->material.roughness) ||
      node->material.roughness < 0.0F || node->material.roughness > 1.0F) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t idx = scene->count;
  scene->nodes[idx] = *node;
  scene->nodes[idx].name[MT_SCENE3_NAME_MAX - 1] = '\0';
  scene->count = idx + 1U;
  if (out_index) {
    *out_index = idx;
  }
  return MT_SUCCESS;
}

MtResult mt_scene3_world_matrix(const MtScene3 *scene, size_t index,
                                MtMat4 *out) {
  if (!scene || !out || index >= scene->count) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  size_t chain[MT_SCENE3_MAX_NODES];
  size_t depth = 0;
  int32_t cur = (int32_t)index;
  while (cur >= 0) {
    if ((size_t)cur >= scene->count || depth >= MT_SCENE3_MAX_NODES) {
      return MT_ERROR_INVALID_ARGUMENT;
    }
    chain[depth++] = (size_t)cur;
    cur = scene->nodes[cur].parent;
  }

  MtMat4 world = mt_mat4_identity();
  for (size_t i = depth; i > 0U; --i) {
    const MtScene3Node *n = &scene->nodes[chain[i - 1U]];
    const MtMat4 local = trs_matrix(n->position, n->rotation, n->scale);
    world = mt_mat4_mul(world, local);
  }
  *out = world;
  return MT_SUCCESS;
}

MtResult mt_gltf_inspect(const uint8_t *data, size_t size, MtGltfInfo *out) {
  if (!data || !out || size < 20U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  /* glTF 2.0 ikili sihirli degeri: "glTF" (0x46546C67) */
  const uint32_t magic = read_u32_le(data);
  const uint32_t version = read_u32_le(data + 4U);
  const uint32_t total = read_u32_le(data + 8U);
  if (magic != 0x46546C67U || version != 2U || total > size || total < 20U) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const uint32_t json_len = read_u32_le(data + 12U);
  const uint32_t json_type = read_u32_le(data + 16U);
  /* "JSON" = 0x4E4F534A */
  if (json_type != 0x4E4F534AU || (size_t)json_len > (size_t)(total - 20U)) {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const uint8_t *json_ptr = data + 20U;
  uint32_t bin_len = 0;
  const size_t next_off = 20U + (size_t)json_len;
  if (next_off + 8U <= (size_t)total) {
    const uint32_t c_len = read_u32_le(data + next_off);
    const uint32_t c_type = read_u32_le(data + next_off + 4U);
    /* "BIN\0" = 0x004E4942 */
    if (c_type == 0x004E4942U &&
        (size_t)c_len <= ((size_t)total - (next_off + 8U))) {
      bin_len = c_len;
    }
  }

  *out = (MtGltfInfo){
      .version = version,
      .total_bytes = total,
      .json_bytes = json_len,
      .bin_bytes = bin_len,
      .has_scenes = bytes_contain(json_ptr, json_len, "\"scenes\""),
      .has_nodes = bytes_contain(json_ptr, json_len, "\"nodes\""),
      .has_meshes = bytes_contain(json_ptr, json_len, "\"meshes\""),
      .has_materials = bytes_contain(json_ptr, json_len, "\"materials\""),
  };
  return MT_SUCCESS;
}
