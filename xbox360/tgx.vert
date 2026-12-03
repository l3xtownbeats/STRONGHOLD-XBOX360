#version 450
layout(location = 0) in vec2 a_position;
layout(location = 1) in vec2 a_uv;
layout(location = 0) out vec2 v_uv;
layout(push_constant) uniform Push { vec4 uv_rect; } pc;

void main()
{
    gl_Position = vec4(a_position, 0.0, 1.0);
    v_uv = mix(pc.uv_rect.xy, pc.uv_rect.zw, a_uv);
}
