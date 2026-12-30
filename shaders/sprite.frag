#version 450
layout(binding = 0) uniform sampler2D tex;
layout(location = 0) in vec2 uv;
layout(location = 1) in vec4 color;
layout(location = 2) in vec2 ndc_pos;
layout(location = 0) out vec4 pixel;

layout(push_constant) uniform SpriteLighting2D {
    vec4 ambient_params;  // rgb = ambient color, a = active light count (0 = unlit)
    vec4 light_pos[3];    // xy = NDC pos, z = radius in NDC, w = intensity
    vec4 light_col[3];    // rgb = light color, w = falloff exponent
    vec4 material_params; // x = sdf_mode, y = sdf_edge, z = emissive_boost, w = aspect
} pc;

void main() {
    vec4 sampled = texture(tex, uv);
    float alpha = sampled.a * color.a;
    if (pc.material_params.x > 0.5) {
        float w = max(pc.material_params.y, 0.02);
        alpha = smoothstep(0.5 - w, 0.5 + w, sampled.a) * color.a;
    }

    vec3 base = sampled.rgb * color.rgb;
    int light_count = int(pc.ambient_params.a + 0.5);
    if (light_count <= 0) {
        pixel = vec4(base, alpha);
        return;
    }

    float aspect = pc.material_params.w > 0.0 ? pc.material_params.w : 1.0;
    vec3 lit = pc.ambient_params.rgb;
    int clamped_count = min(light_count, 3);
    for (int i = 0; i < clamped_count; ++i) {
        vec2 delta = ndc_pos - pc.light_pos[i].xy;
        delta.x *= aspect;
        float radius = max(pc.light_pos[i].z, 0.001);
        float dist = length(delta) / radius;
        float atten = clamp(1.0 - dist * dist, 0.0, 1.0);
        float power = max(pc.light_col[i].w, 0.5);
        atten = pow(atten, power) * max(pc.light_pos[i].w, 0.0);
        lit += pc.light_col[i].rgb * atten;
    }

    vec3 final_rgb = base * lit + base * max(pc.material_params.z, 0.0);
    pixel = vec4(clamp(final_rgb, 0.0, 1.0), alpha);
}
