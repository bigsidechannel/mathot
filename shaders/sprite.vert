#version 450
layout(location = 0) in vec2 center;
layout(location = 1) in vec2 axis_x;
layout(location = 2) in vec2 axis_y;
layout(location = 3) in vec4 tint;
layout(location = 4) in vec4 uv_rect;

layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 color;
layout(location = 2) out vec2 ndc_pos;

void main() {
    const vec2 corners[6] = vec2[6](
        vec2(0, 0), vec2(0, 1), vec2(1, 0),
        vec2(1, 0), vec2(0, 1), vec2(1, 1));
    const vec2 c = corners[gl_VertexIndex];
    uv = mix(uv_rect.xy, uv_rect.zw, c);
    color = tint;
    vec2 pos = center + (c.x - 0.5) * axis_x + (0.5 - c.y) * axis_y;
    ndc_pos = pos;
    gl_Position = vec4(pos, 0, 1);
}
