#version 450

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;

layout(push_constant) uniform Push3D {
  mat4 mvp;
  mat4 model;
  vec4 base_color;
  vec4 light_dir_rough;
} pc;

layout(location = 0) out vec3 out_world_normal;
layout(location = 1) out vec3 out_world_pos;

void main() {
  vec4 wp = pc.model * vec4(in_pos, 1.0);
  out_world_pos = wp.xyz;
  out_world_normal = normalize(mat3(pc.model) * in_normal);
  gl_Position = pc.mvp * vec4(in_pos, 1.0);
}
