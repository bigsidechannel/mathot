#version 450

layout(location = 0) in vec3 in_world_normal;
layout(location = 1) in vec3 in_world_pos;

layout(push_constant) uniform Push3D {
  mat4 mvp;
  mat4 model;
  vec4 base_color;
  vec4 light_dir_rough;
} pc;

layout(location = 0) out vec4 out_color;

void main() {
  vec3 n = normalize(in_world_normal);
  vec3 l = normalize(pc.light_dir_rough.xyz);
  float roughness = clamp(pc.light_dir_rough.w, 0.05, 1.0);
  vec3 v = normalize(-in_world_pos);
  vec3 h = normalize(l + v);
  float ndl = max(dot(n, l), 0.0);
  float ndh = max(dot(n, h), 0.0);
  float shininess = mix(64.0, 4.0, roughness);
  float spec = ndl > 0.0 ? pow(ndh, shininess) * (1.0 - 0.6 * roughness) : 0.0;
  vec3 lit = pc.base_color.rgb * (0.2 + 0.8 * ndl) + vec3(spec * 0.45);
  out_color = vec4(clamp(lit, 0.0, 1.0), pc.base_color.a);
}
