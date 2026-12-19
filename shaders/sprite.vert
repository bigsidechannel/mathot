#version 450
layout(location = 0) in vec2 center;
layout(location = 1) in vec2 axis_x;
layout(location = 2) in vec2 axis_y;
layout(location = 3) in vec4 tint;

layout(location = 0) out vec2 uv;
layout(location = 1) out vec4 color;

void main() {
    const vec2 corners[6] = vec2[6](
        vec2(0, 0), vec2(0, 1), vec2(1, 0),
        vec2(1, 0), vec2(0, 1), vec2(1, 1));
    uv = corners[gl_VertexIndex];
    color = tint;
    gl_Position = vec4(center + (uv.x - 0.5) * axis_x +
                      (0.5 - uv.y) * axis_y, 0, 1);
}
