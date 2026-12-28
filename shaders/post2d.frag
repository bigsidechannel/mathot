#version 450

layout(binding = 0) uniform sampler2D u_scene;

layout(push_constant) uniform Post2D {
  vec4 params;
  vec4 tint;
  vec4 resolution;
  vec4 region;
} pc;

layout(location = 0) out vec4 out_color;

void main() {
  vec2 uv = gl_FragCoord.xy * pc.resolution.zw;
  vec4 base = texture(u_scene, uv);
  if (uv.x < pc.region.x || uv.y < pc.region.y || uv.x > pc.region.z ||
      uv.y > pc.region.w) {
    out_color = base;
    return;
  }

  vec2 reg_size = max(pc.region.zw - pc.region.xy, vec2(1e-5));
  vec2 local_uv = clamp((uv - pc.region.xy) / reg_size, 0.0, 1.0);
  int fx = int(pc.params.x + 0.5);
  float st = clamp(pc.params.y, 0.0, 1.0);
  vec3 rgb = base.rgb;
  vec3 graded = rgb;

  if (fx == 1) {
    vec2 centered = local_uv - vec2(0.5);
    float dist = length(centered) * 1.41421356;
    float vig = 1.0 - smoothstep(0.35, 1.05, dist) * 0.72;
    graded = clamp((rgb - vec3(0.5)) * 1.10 + vec3(0.5), 0.0, 1.0) * vig;
  } else if (fx == 2) {
    vec3 warm = vec3(rgb.r * 1.20 + 0.05, rgb.g * 0.92 + 0.02, rgb.b * 0.70);
    float horizon = mix(1.06, 0.88, local_uv.y);
    graded = clamp(warm * horizon, 0.0, 1.0);
  } else if (fx == 3) {
    vec3 cool = vec3(rgb.r * 0.62, rgb.g * 0.78, rgb.b * 1.22 + 0.04);
    float dist = length(local_uv - vec2(0.5)) * 1.41421356;
    float vig = 1.0 - smoothstep(0.45, 1.10, dist) * 0.35;
    graded = clamp(cool * vig, 0.0, 1.0);
  } else if (fx == 4) {
    graded = vec3(
        dot(rgb, vec3(0.393, 0.769, 0.189)),
        dot(rgb, vec3(0.349, 0.686, 0.168)),
        dot(rgb, vec3(0.272, 0.534, 0.131)));
    graded = clamp(graded, 0.0, 1.0);
  } else if (fx == 5) {
    float luma = dot(rgb, vec3(0.299, 0.587, 0.114));
    float c = clamp((luma - 0.5) * 1.38 + 0.5, 0.0, 1.0);
    float dist = length(local_uv - vec2(0.5)) * 1.41421356;
    float vig = 1.0 - smoothstep(0.40, 1.05, dist) * 0.45;
    graded = vec3(c * vig);
  } else if (fx == 6) {
    float threshold = pc.params.z > 0.0 ? pc.params.z : 0.65;
    float radius = pc.params.w > 0.0 ? pc.params.w : 2.5;
    vec2 texel = pc.resolution.zw * radius;
    vec3 bloom = vec3(0.0);
    const vec2 offs[9] = vec2[9](
        vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(-1.0, 0.0),
        vec2(0.0, 1.0), vec2(0.0, -1.0), vec2(0.7, 0.7),
        vec2(-0.7, 0.7), vec2(0.7, -0.7), vec2(-0.7, -0.7));
    for (int i = 0; i < 9; ++i) {
      vec2 suv = clamp(uv + offs[i] * texel, pc.region.xy, pc.region.zw);
      vec3 s = texture(u_scene, suv).rgb;
      float luma = dot(s, vec3(0.299, 0.587, 0.114));
      float weight = smoothstep(threshold, threshold + 0.35, luma);
      bloom += s * weight;
    }
    graded = clamp(rgb + bloom * (0.28 / 9.0) * 4.5, 0.0, 1.0);
  } else if (fx == 7) {
    float aberr = pc.params.w > 0.0 ? pc.params.w : 1.5;
    vec2 shift = vec2(pc.resolution.z * aberr, 0.0);
    vec2 uvr = clamp(uv + shift, pc.region.xy, pc.region.zw);
    vec2 uvb = clamp(uv - shift, pc.region.xy, pc.region.zw);
    vec3 crt = vec3(texture(u_scene, uvr).r, rgb.g, texture(u_scene, uvb).b);
    float scan = 0.86 + 0.14 * cos(gl_FragCoord.y * 3.14159265);
    float dist = length(local_uv - vec2(0.5)) * 1.41421356;
    float vig = 1.0 - smoothstep(0.50, 1.08, dist) * 0.42;
    graded = clamp(crt * scan * vig, 0.0, 1.0);
  }

  rgb = mix(rgb, graded, st);
  rgb *= mix(vec3(1.0), pc.tint.rgb, clamp(pc.tint.a, 0.0, 1.0));
  out_color = vec4(clamp(rgb, 0.0, 1.0), base.a);
}
