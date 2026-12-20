#version 450

layout(location = 0) in vec3 in_normal;
layout(location = 1) in vec3 in_pos;

layout(push_constant) uniform Push3D {
  mat4 mvp;
  vec4 base_color;
  vec4 light_dir_rough;
  vec4 cam_pos_metal;
} pc;

layout(location = 0) out vec4 out_color;

void main() {
  vec3 n = normalize(in_normal);
  vec3 l = normalize(pc.light_dir_rough.xyz);
  float roughness = clamp(pc.light_dir_rough.w, 0.05, 1.0);
  float metallic = clamp(pc.cam_pos_metal.w, 0.0, 1.0);
  vec3 v = normalize(pc.cam_pos_metal.xyz - in_pos);
  vec3 h = normalize(l + v);
  float ndl = max(dot(n, l), 0.0);
  float ndh = max(dot(n, h), 0.0);
  float shininess = mix(64.0, 4.0, roughness);
  float spec = ndl > 0.0 ? pow(ndh, shininess) * (0.15 + 0.85 * metallic) * (1.0 - 0.6 * roughness) : 0.0;
  float diff = (1.0 - 0.75 * metallic) * ndl;
  vec3 lit = pc.base_color.rgb * (0.22 + diff) + vec3(spec);
  out_color = vec4(clamp(lit, 0.0, 1.0), pc.base_color.a);
}
