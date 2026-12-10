#version 410 core
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
uniform mat4 model;
uniform mat4 vp;
uniform mat3 tr_inv_model;
out vec3 world_pos;
out vec3 world_normal;
out vec2 v_uv;
void main() {
    vec4 p = model * vec4(pos, 1.0);
    world_pos = p.xyz;
    world_normal = normalize(tr_inv_model * normal);
    v_uv = uv;
    gl_Position = vp * p;
}