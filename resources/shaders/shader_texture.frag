#version 410 core
uniform vec3 camera_pos;
uniform sampler2D wall_texture;
struct Light { vec3 direct_dir; vec3 direct_val; vec3 ambient_val; };
uniform Light light;
struct Material { vec3 ambient; vec3 diffuse; vec3 specular; float shininess; };
uniform Material material;
in vec3 world_pos;
in vec3 world_normal;
in vec2 v_uv;
out vec4 fragment_color;
vec4 clamp4(vec4 v) { return clamp(v, vec4(0.0), vec4(1.0)); }
void main() {
    vec3 N = normalize(world_normal);
    vec3 L = normalize(-light.direct_dir);
    vec3 V = normalize(camera_pos - world_pos);
    vec3 H = normalize(L + V);
    vec3 ambient = material.ambient * light.ambient_val;
    float diff = max(dot(N, L), 0.0);
    vec3 diffuse = material.diffuse * diff * light.direct_val;
    float spec = pow(max(dot(N, H), 0.0), material.shininess);
    vec3 specular = material.specular * spec * light.direct_val;
    vec4 tex_color = texture(wall_texture, v_uv);
    vec3 final_color = tex_color.rgb * (ambient + diffuse) + specular;
    fragment_color = clamp4(vec4(final_color, 1.0));
}