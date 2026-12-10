#version 410 core
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
uniform mat4 model;
uniform mat4 vp;
uniform mat3 tr_inv_model;
uniform vec3 camera_pos;
struct Light { vec3 direct_dir; vec3 direct_val; vec3 ambient_val; };
uniform Light light;
struct Material { vec3 ambient; vec3 diffuse; vec3 specular; float shininess; };
uniform Material material;
out vec4 vertex_color;
void main() {
    vec4 world = model * vec4(pos, 1.0);
    vec3 N = normalize(tr_inv_model * normal);
    vec3 L = normalize(-light.direct_dir);
    vec3 V = normalize(camera_pos - world.xyz);
    vec3 H = normalize(L + V);
    vec3 ambient = material.ambient * light.ambient_val;
    float diff = max(dot(N, L), 0.0);
    vec3 diffuse = material.diffuse * diff * light.direct_val;
    float spec = pow(max(dot(N, H), 0.0), material.shininess);
    vec3 specular = material.specular * spec * light.direct_val;
    vec3 color = ambient + diffuse + specular;
    vertex_color = vec4(clamp(color, 0.0, 1.0), 1.0);
    gl_Position = vp * world;
}