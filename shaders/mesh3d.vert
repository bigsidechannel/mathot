#version 450

layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_normal;

layout(push_constant) uniform Push3D {
  mat4 mvp;
  vec4 base_color;
  vec4 light_dir_rough;
  vec4 cam_pos_metal;
} pc;

layout(location = 0) out vec3 out_normal;
layout(location = 1) out vec3 out_pos;

void main() {
  out_pos = in_pos;
  out_normal = normalize(in_normal);
  gl_Position = pc.mvp * vec4(in_pos, 1.0);
}
