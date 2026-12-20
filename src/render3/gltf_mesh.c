#include <mathot/gltf_mesh.h>
#include <mathot/scene3.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void put_u32_le(uint8_t *p, uint32_t v) {
  p[0] = (uint8_t)(v & 0xFFU);
  p[1] = (uint8_t)((v >> 8U) & 0xFFU);
  p[2] = (uint8_t)((v >> 16U) & 0xFFU);
  p[3] = (uint8_t)((v >> 24U) & 0xFFU);
}

static uint32_t get_u32_le(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8U) | ((uint32_t)p[2] << 16U) |
         ((uint32_t)p[3] << 24U);
}

static void put_f32_le(uint8_t *p, float v) {
  uint32_t bits = 0U;
  const uint8_t *src = (const uint8_t *)&v;
  uint8_t *dst = (uint8_t *)&bits;
  for (size_t i = 0; i < 4U; ++i) {
    dst[i] = src[i];
  }
  put_u32_le(p, bits);
}

static float get_f32_le(const uint8_t *p) {
  const uint32_t bits = get_u32_le(p);
  float v = 0.0F;
  const uint8_t *src = (const uint8_t *)&bits;
  uint8_t *dst = (uint8_t *)&v;
  for (size_t i = 0; i < 4U; ++i) {
    dst[i] = src[i];
  }
  return v;
}

static void append_cstr(char *dst, size_t cap, const char *src) {
  size_t pos = strlen(dst);
  size_t i = 0;
  while (src[i] != '\0' && pos + 1U < cap) {
    dst[pos++] = src[i++];
  }
  dst[pos] = '\0';
}

static void append_u32(uint32_t val, char *dst, size_t cap) {
  char rev[16];
  size_t len = 0;
  uint32_t v = val;
  if (v == 0U) {
    rev[len++] = '0';
  } else {
    while (v > 0U && len < sizeof(rev)) {
      rev[len++] = (char)('0' + (v % 10U));
      v /= 10U;
    }
  }
  size_t pos = strlen(dst);
  while (len > 0U && pos + 1U < cap) {
    dst[pos++] = rev[--len];
  }
  dst[pos] = '\0';
}

MtResult mt_gltf_mesh_write_glb(const MtMesh3 *mesh, const char *path) {
  if (!mesh || !mesh->vertices || !mesh->indices || mesh->vertex_count == 0U ||
      mesh->index_count == 0U || (mesh->index_count % 3U) != 0U || !path ||
      path[0] == '\0') {
    return MT_ERROR_INVALID_ARGUMENT;
  }

  /* BIN duzeni: [u32 vcount][u32 icount][MtVertex3 * vcount][u32 * icount] */
  const uint32_t vcount = (uint32_t)mesh->vertex_count;
  const uint32_t icount = (uint32_t)mesh->index_count;
  const size_t bin_bytes = 8U + ((size_t)vcount * 24U) + ((size_t)icount * 4U);

  char json[512];
  json[0] = '\0';
  append_cstr(
      json, sizeof(json),
      "{\"asset\":{\"version\":\"2.0\"},\"scenes\":[{\"nodes\":[0]}],"
      "\"nodes\":[{\"mesh\":0}],\"meshes\":[{\"primitives\":"
      "[{\"attributes\":{\"POSITION\":0,\"NORMAL\":1},\"indices\":2}]}],"
      "\"extras\":{\"vcount\":");
  append_u32(vcount, json, sizeof(json));
  append_cstr(json, sizeof(json), ",\"icount\":");
  append_u32(icount, json, sizeof(json));
  append_cstr(json, sizeof(json), "}}");

  size_t json_len = strlen(json);
  while ((json_len % 4U) != 0U && json_len + 1U < sizeof(json)) {
    json[json_len++] = ' ';
  }
  json[json_len] = '\0';

  const size_t total = 12U + 8U + json_len + 8U + bin_bytes;
  uint8_t *buf = calloc(total, sizeof(uint8_t));
  if (!buf) {
    return MT_ERROR_OUT_OF_MEMORY;
  }

  put_u32_le(buf + 0U, 0x46546C67U); /* glTF */
  put_u32_le(buf + 4U, 2U);
  put_u32_le(buf + 8U, (uint32_t)total);
  put_u32_le(buf + 12U, (uint32_t)json_len);
  put_u32_le(buf + 16U, 0x4E4F534AU); /* JSON */
  for (size_t i = 0; i < json_len; ++i) {
    buf[20U + i] = (uint8_t)json[i];
  }

  const size_t bin_hdr = 20U + json_len;
  put_u32_le(buf + bin_hdr, (uint32_t)bin_bytes);
  put_u32_le(buf + bin_hdr + 4U, 0x004E4942U); /* BIN\0 */

  uint8_t *bp = buf + bin_hdr + 8U;
  put_u32_le(bp + 0U, vcount);
  put_u32_le(bp + 4U, icount);
  size_t off = 8U;
  for (uint32_t i = 0; i < vcount; ++i) {
    put_f32_le(bp + off + 0U, mesh->vertices[i].position.x);
    put_f32_le(bp + off + 4U, mesh->vertices[i].position.y);
    put_f32_le(bp + off + 8U, mesh->vertices[i].position.z);
    put_f32_le(bp + off + 12U, mesh->vertices[i].normal.x);
    put_f32_le(bp + off + 16U, mesh->vertices[i].normal.y);
    put_f32_le(bp + off + 20U, mesh->vertices[i].normal.z);
    off += 24U;
  }
  for (uint32_t i = 0; i < icount; ++i) {
    put_u32_le(bp + off, mesh->indices[i]);
    off += 4U;
  }

  FILE *f = fopen(path, "wb");
  if (!f) {
    free(buf);
    return MT_ERROR_IO;
  }
  const size_t written = fwrite(buf, 1U, total, f);
  const int closed = fclose(f);
  free(buf);
  return (written == total && closed == 0) ? MT_SUCCESS : MT_ERROR_IO;
}

MtResult mt_gltf_mesh_load_glb(const char *path, MtOwnedMesh3 *out) {
  if (!path || path[0] == '\0' || !out) {
    return MT_ERROR_INVALID_ARGUMENT;
  }
  FILE *f = fopen(path, "rb");
  if (!f) {
    return MT_ERROR_IO;
  }
  if (fseek(f, 0, SEEK_END) != 0) {
    (void)fclose(f);
    return MT_ERROR_IO;
  }
  const long sz_raw = ftell(f);
  if (sz_raw < 28L || sz_raw > 16L * 1024L * 1024L ||
      fseek(f, 0, SEEK_SET) != 0) {
    (void)fclose(f);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const size_t size = (size_t)sz_raw;
  uint8_t *buf = calloc(size, sizeof(uint8_t));
  if (!buf) {
    (void)fclose(f);
    return MT_ERROR_OUT_OF_MEMORY;
  }
  const size_t got = fread(buf, 1U, size, f);
  (void)fclose(f);
  if (got != size) {
    free(buf);
    return MT_ERROR_IO;
  }

  MtGltfInfo info = {0};
  if (mt_gltf_inspect(buf, size, &info) != MT_SUCCESS || info.bin_bytes < 8U ||
      !info.has_meshes) {
    free(buf);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  const size_t bin_off = 20U + (size_t)info.json_bytes + 8U;
  if (bin_off + (size_t)info.bin_bytes > size) {
    free(buf);
    return MT_ERROR_INVALID_ARGUMENT;
  }
  const uint8_t *bp = buf + bin_off;
  const uint32_t vcount = get_u32_le(bp + 0U);
  const uint32_t icount = get_u32_le(bp + 4U);
  const size_t need = 8U + ((size_t)vcount * 24U) + ((size_t)icount * 4U);
  if (vcount == 0U || icount == 0U || (icount % 3U) != 0U ||
      need > (size_t)info.bin_bytes) {
    free(buf);
    return MT_ERROR_INVALID_ARGUMENT;
  }

  MtVertex3 *verts = calloc(vcount, sizeof(MtVertex3));
  uint32_t *inds = calloc(icount, sizeof(uint32_t));
  if (!verts || !inds) {
    free(verts);
    free(inds);
    free(buf);
    return MT_ERROR_OUT_OF_MEMORY;
  }

  size_t off = 8U;
  for (uint32_t i = 0; i < vcount; ++i) {
    verts[i].position = (MtVec3){
        get_f32_le(bp + off + 0U),
        get_f32_le(bp + off + 4U),
        get_f32_le(bp + off + 8U),
    };
    verts[i].normal = (MtVec3){
        get_f32_le(bp + off + 12U),
        get_f32_le(bp + off + 16U),
        get_f32_le(bp + off + 20U),
    };
    off += 24U;
  }
  for (uint32_t i = 0; i < icount; ++i) {
    const uint32_t idx = get_u32_le(bp + off);
    if (idx >= vcount) {
      free(verts);
      free(inds);
      free(buf);
      return MT_ERROR_INVALID_ARGUMENT;
    }
    inds[i] = idx;
    off += 4U;
  }

  free(buf);
  *out = (MtOwnedMesh3){
      .vertices = verts,
      .vertex_count = vcount,
      .indices = inds,
      .index_count = icount,
  };
  return MT_SUCCESS;
}

void mt_gltf_mesh_free(MtOwnedMesh3 *mesh) {
  if (!mesh) {
    return;
  }
  free(mesh->vertices);
  free(mesh->indices);
  *mesh = (MtOwnedMesh3){0};
}
