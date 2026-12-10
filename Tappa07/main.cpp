#include "glad/glad.h"
#include <SFML/Window.hpp>
#include <SFML/Window/Mouse.hpp>
#include <SFML/Graphics/Image.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <iostream>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <string>
#include "hotshaders.hh"
#include "matrices.hh"

const int MAZE_W = 21;
const int MAZE_H = 21;
const float WALL_HEIGHT = 2.0f;
const float PLAYER_RADIUS = 0.2f;
const float MOUSE_SENSITIVITY = 0.15f;

class Setup
{
public:
    sf::Window* window;
    Setup ()
    {
        sf::ContextSettings settings;
        settings.depthBits = 32;
        settings.stencilBits = 8;
        settings.antiAliasingLevel = 4;
        settings.attributeFlags = sf::ContextSettings::Attribute::Core;
        settings.majorVersion = 4;
        settings.minorVersion = 1;
        window = new sf::Window(
            sf::VideoMode({800, 600}),
            "MazeRunner3D - Tappa 07",
            sf::Style::Default,
            sf::State::Windowed,
            settings);
        window->setPosition(sf::Vector2i(100, 100));
        window->setVerticalSyncEnabled(true);
        if (!window->setActive(true)) { std::cerr << "SFML GL fail" << std::endl; exit(1); }
        if (!gladLoadGLLoader((GLADloadproc)sf::Context::getFunction)) { std::cerr << "glad fail" << std::endl; exit(1); }
    }
    ~Setup () { delete window; }
};

class Camera
{
public:
    glm::vec3 position = glm::vec3(1.5f, 1.0f, 1.5f);
    float phi_deg = 0.0f, theta_deg = 0.0f;
    glm::vec3 forward () const {
        float p = glm::radians(phi_deg), t = glm::radians(theta_deg);
        return glm::vec3(glm::sin(p)*glm::cos(t), glm::sin(t), -glm::cos(p)*glm::cos(t));
    }
    glm::vec3 flat_forward () const {
        glm::vec3 f = forward();
        float len = glm::length(glm::vec3(f.x, 0, f.z));
        if (len < 0.0001f) return glm::vec3(0,0,-1);
        return glm::vec3(f.x/len, 0, f.z/len);
    }
    glm::vec3 right () const {
        float p = glm::radians(phi_deg);
        return glm::vec3(glm::cos(p), 0, glm::sin(p));
    }
    void drag (float dx, float dy) {
        phi_deg += dx * MOUSE_SENSITIVITY;
        theta_deg -= dy * MOUSE_SENSITIVITY;
        if (theta_deg > 89.0f) theta_deg = 89.0f;
        if (theta_deg < -89.0f) theta_deg = -89.0f;
    }
    void rotate (sf::Vector2f d, float s = MOUSE_SENSITIVITY) {
        phi_deg += d.x * s;
        theta_deg -= d.y * s;
        if (theta_deg > 89.0f) theta_deg = 89.0f;
        if (theta_deg < -89.0f) theta_deg = -89.0f;
    }
    glm::mat4 view () const {
        return glm::lookAt(position, position + forward(), glm::vec3(0,1,0));
    }
};

class Maze
{
public:
    std::vector<std::vector<int>> cells;
    Maze () : cells(MAZE_H, std::vector<int>(MAZE_W, 1)) { generate(); }
    void generate () {
        cells.assign(MAZE_H, std::vector<int>(MAZE_W, 1));
        std::vector<std::pair<int,int>> dirs = {{0,-2},{0,2},{-2,0},{2,0}};
        std::vector<std::pair<int,int>> stack;
        stack.push_back({1,1}); cells[1][1] = 0;
        while (!stack.empty()) {
            int x = stack.back().first, y = stack.back().second;
            std::vector<std::pair<int,int>> nb;
            for (auto d : dirs) {
                int nx = x+d.first, ny = y+d.second;
                if (nx>0 && nx<MAZE_W-1 && ny>0 && ny<MAZE_H-1 && cells[ny][nx]==1) nb.push_back({nx,ny});
            }
            if (!nb.empty()) {
                int i = std::rand() % nb.size();
                int nx = nb[i].first, ny = nb[i].second;
                cells[(y+ny)/2][(x+nx)/2] = 0;
                cells[ny][nx] = 0;
                stack.push_back({nx,ny});
            } else stack.pop_back();
        }
    }
};

bool is_wall (const Maze& maze, float x, float z, float r)
{
    int i0 = (int)std::floor(x - r), i1 = (int)std::floor(x + r);
    int j0 = (int)std::floor(z - r), j1 = (int)std::floor(z + r);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) {
            if (i < 0 || i >= MAZE_W || j < 0 || j >= MAZE_H) return true;
            if (maze.cells[j][i] == 1) return true;
        }
    return false;
}

class Lights
{
public:
    glm::vec3 light_direct_dir = glm::vec3(-0.5f, -1.0f, -0.5f);
    glm::vec3 light_direct_val = glm::vec3(1.0f);
    glm::vec3 light_ambient_val = glm::vec3(0.6f);
    GLint dir_loc, val_loc, amb_loc, diff_loc, ambi_loc, spec_loc, shin_loc;
    Lights (fcg::Shaders& sh) { locations(sh); }
    void locations (fcg::Shaders& sh) {
        dir_loc  = glGetUniformLocation(sh.program, "light.direct_dir");
        val_loc  = glGetUniformLocation(sh.program, "light.direct_val");
        amb_loc  = glGetUniformLocation(sh.program, "light.ambient_val");
        diff_loc = glGetUniformLocation(sh.program, "material.diffuse");
        ambi_loc = glGetUniformLocation(sh.program, "material.ambient");
        spec_loc = glGetUniformLocation(sh.program, "material.specular");
        shin_loc = glGetUniformLocation(sh.program, "material.shininess");
    }
    void send_parameters () {
        glUniform3fv(dir_loc, 1, &light_direct_dir[0]);
        glUniform3fv(val_loc, 1, &light_direct_val[0]);
        glUniform3fv(amb_loc, 1, &light_ambient_val[0]);
    }
    void set_material (glm::vec3 d, glm::vec3 a, glm::vec3 s, float sh) {
        glUniform3fv(diff_loc, 1, &d[0]);
        glUniform3fv(ambi_loc, 1, &a[0]);
        glUniform3fv(spec_loc, 1, &s[0]);
        glUniform1fv(shin_loc, 1, &sh);
    }
};

class Scene
{
private:
    std::vector<float> points;
    std::vector<unsigned int> indices;
    GLuint vbo, ebo, vao;
    GLint model_loc, vp_loc, tr_inv_loc, cam_loc, texture_loc;
    GLuint wall_tex, floor_tex;

public:
    Scene (fcg::Shaders& sh) { load(sh); }
    ~Scene () { clean(); }

    void load (fcg::Shaders& sh)
    {
        points = {
            -0.5f,-0.5f, 0.5f,  0,0,1,  0.0f,0.0f,
             0.5f,-0.5f, 0.5f,  0,0,1,  1.0f,0.0f,
             0.5f, 0.5f, 0.5f,  0,0,1,  1.0f,1.0f,
            -0.5f, 0.5f, 0.5f,  0,0,1,  0.0f,1.0f,
             0.5f,-0.5f,-0.5f,  0,0,-1, 0.0f,0.0f,
            -0.5f,-0.5f,-0.5f,  0,0,-1, 1.0f,0.0f,
            -0.5f, 0.5f,-0.5f,  0,0,-1, 1.0f,1.0f,
             0.5f, 0.5f,-0.5f,  0,0,-1, 0.0f,1.0f,
             0.5f,-0.5f, 0.5f,  1,0,0,  0.0f,0.0f,
             0.5f,-0.5f,-0.5f,  1,0,0,  1.0f,0.0f,
             0.5f, 0.5f,-0.5f,  1,0,0,  1.0f,1.0f,
             0.5f, 0.5f, 0.5f,  1,0,0,  0.0f,1.0f,
            -0.5f,-0.5f,-0.5f, -1,0,0, 0.0f,0.0f,
            -0.5f,-0.5f, 0.5f, -1,0,0, 1.0f,0.0f,
            -0.5f, 0.5f, 0.5f, -1,0,0, 1.0f,1.0f,
            -0.5f, 0.5f,-0.5f, -1,0,0, 0.0f,1.0f,
            -0.5f, 0.5f, 0.5f,  0,1,0, 0.0f,0.0f,
             0.5f, 0.5f, 0.5f,  0,1,0, 1.0f,0.0f,
             0.5f, 0.5f,-0.5f,  0,1,0, 1.0f,1.0f,
            -0.5f, 0.5f,-0.5f,  0,1,0, 0.0f,1.0f,
            -0.5f,-0.5f,-0.5f,  0,-1,0,0.0f,0.0f,
             0.5f,-0.5f,-0.5f,  0,-1,0,1.0f,0.0f,
             0.5f,-0.5f, 0.5f,  0,-1,0,1.0f,1.0f,
            -0.5f,-0.5f, 0.5f,  0,-1,0,0.0f,1.0f
        };
        indices = {
             0,1,2, 2,3,0,  4,5,6, 6,7,4,  8,9,10, 10,11,8,
            12,13,14,14,15,12, 16,17,18,18,19,16, 20,21,22,22,23,20
        };

        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(float), points.data(), GL_STATIC_DRAW);

        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
        glEnableVertexAttribArray(2);

        glGenBuffers(1, &ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

        wall_tex  = load_texture("resources/textures/wall.png");
        floor_tex = load_texture("resources/textures/floor.png");

        model_loc = glGetUniformLocation(sh.program, "model");
        vp_loc = glGetUniformLocation(sh.program, "vp");
        tr_inv_loc = glGetUniformLocation(sh.program, "tr_inv_model");
        cam_loc = glGetUniformLocation(sh.program, "camera_pos");
        texture_loc = glGetUniformLocation(sh.program, "wall_texture");
    }

    GLuint load_texture (const std::string& path) {
        sf::Image image;
        if (!image.loadFromFile(path)) { std::cerr << "Failed texture: " << path << "\n"; exit(1); }
        GLuint tex;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.getSize().x, image.getSize().y, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, image.getPixelsPtr());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        return tex;
    }

    void clean () {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ebo);
        glDeleteTextures(1, &wall_tex);
        glDeleteTextures(1, &floor_tex);
    }

    void draw (const Camera& cam, const Maze& maze, float ar, Lights& lights) {
        glClearColor(0.55f, 0.70f, 0.85f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 view = cam.view();
        glm::mat4 vp = glm::perspective(glm::radians(60.0f), ar, 0.1f, 100.0f) * view;
        glUniformMatrix4fv(vp_loc, 1, GL_FALSE, &vp[0][0]);

        glm::vec4 cp = glm::inverse(view) * glm::vec4(0,0,0,1);
        glm::vec3 cam_pos = glm::vec3(cp.x, cp.y, cp.z);
        glUniform3fv(cam_loc, 1, &cam_pos[0]);

        glActiveTexture(GL_TEXTURE0);
        glUniform1i(texture_loc, 0);
        glBindVertexArray(vao);

        // Passata 1: muri (texture wall)
        lights.set_material(glm::vec3(1.0f), glm::vec3(0.6f), glm::vec3(0.1f), 8.0f);
        glBindTexture(GL_TEXTURE_2D, wall_tex);
        for (int y = 0; y < MAZE_H; ++y)
            for (int x = 0; x < MAZE_W; ++x)
                if (maze.cells[y][x] == 1) {
                    glm::mat4 m = fcg::translation(x+0.5f, WALL_HEIGHT*0.5f, y+0.5f)
                                * fcg::scaling(1.0f, WALL_HEIGHT, 1.0f);
                    glm::mat3 ti = glm::transpose(glm::inverse(glm::mat3(m)));
                    glUniformMatrix4fv(model_loc, 1, GL_FALSE, &m[0][0]);
                    glUniformMatrix3fv(tr_inv_loc, 1, GL_FALSE, &ti[0][0]);
                    glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
                }

        // Passata 2: pavimento (texture floor)
        lights.set_material(glm::vec3(1.0f), glm::vec3(0.5f,0.4f,0.3f), glm::vec3(0.05f), 8.0f);
        glBindTexture(GL_TEXTURE_2D, floor_tex);
        for (int y = 0; y < MAZE_H; ++y)
            for (int x = 0; x < MAZE_W; ++x)
                if (maze.cells[y][x] == 0) {
                    glm::mat4 m = fcg::translation(x+0.5f, -0.05f, y+0.5f)
                                * fcg::scaling(1.0f, 0.1f, 1.0f);
                    glm::mat3 ti = glm::transpose(glm::inverse(glm::mat3(m)));
                    glUniformMatrix4fv(model_loc, 1, GL_FALSE, &m[0][0]);
                    glUniformMatrix3fv(tr_inv_loc, 1, GL_FALSE, &ti[0][0]);
                    glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
                }
    }
};

int main ()
{
    std::srand(std::time(nullptr));
    Setup setup;
    sf::Window& window = *setup.window;
    fcg::Shaders shaders("resources/shaders/shader_texture.vert", "resources/shaders/shader_texture.frag");
    shaders.use();
    Camera camera;
    Maze maze;
    Lights lights(shaders);
    Scene scene(shaders);
    glEnable(GL_DEPTH_TEST);

    sf::Clock delta_clock;
    bool running = true;
    bool look_mode = false;
    sf::Vector2i prev_mouse = sf::Mouse::getPosition(window);

    while (running) {
        float dt = delta_clock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;

        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>()) running = false;
            else if (const auto* r = event->getIf<sf::Event::Resized>()) glViewport(0, 0, r->size.x, r->size.y);
            else if (const auto* k = event->getIf<sf::Event::KeyPressed>()) {
                if (k->scancode == sf::Keyboard::Scancode::Escape) running = false;
                else if (k->scancode == sf::Keyboard::Scancode::R) {
                    maze.generate();
                    camera.position = glm::vec3(1.5f, 1.0f, 1.5f);
                    camera.phi_deg = 0.0f;
                    camera.theta_deg = 0.0f;
                }
                else if (k->scancode == sf::Keyboard::Scancode::V) {
                    camera.phi_deg = 0.0f;
                    camera.theta_deg = 0.0f;
                }
            }
            else if (const auto* mb = event->getIf<sf::Event::MouseButtonPressed>()) {
                if (mb->button == sf::Mouse::Button::Left) {
                    look_mode = !look_mode;
                    window.setMouseCursorGrabbed(look_mode);
                    window.setMouseCursorVisible(!look_mode);
                    if (look_mode) {
                        sf::Vector2u s = window.getSize();
                        sf::Mouse::setPosition(sf::Vector2i(s.x / 2, s.y / 2), window);
                        prev_mouse = sf::Vector2i(s.x / 2, s.y / 2);
                    }
                }
            }
            else if (const auto* mm = event->getIf<sf::Event::MouseMoved>()) {
                if (look_mode) {
                    sf::Vector2i current(mm->position.x, mm->position.y);
                    sf::Vector2i delta = current - prev_mouse;
                    prev_mouse = current;
                    camera.drag((float)delta.x, (float)delta.y);
                }
            }
        }

        float as = 90.0f * dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))  camera.rotate(sf::Vector2f(-as / MOUSE_SENSITIVITY, 0.0f));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) camera.rotate(sf::Vector2f( as / MOUSE_SENSITIVITY, 0.0f));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))    camera.rotate(sf::Vector2f(0.0f, -as / MOUSE_SENSITIVITY));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))  camera.rotate(sf::Vector2f(0.0f,  as / MOUSE_SENSITIVITY));

        glm::vec3 mv(0.0f);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) mv += camera.flat_forward();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) mv -= camera.flat_forward();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) mv += camera.right();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) mv -= camera.right();

        float l = glm::length(mv);
        if (l > 0.0f) {
            glm::vec3 step = (mv / l) * 3.0f * dt;
            float nx = camera.position.x + step.x;
            if (!is_wall(maze, nx, camera.position.z, PLAYER_RADIUS)) camera.position.x = nx;
            float nz = camera.position.z + step.z;
            if (!is_wall(maze, camera.position.x, nz, PLAYER_RADIUS)) camera.position.z = nz;
        }

        sf::Vector2u s = window.getSize();
        lights.send_parameters();
        scene.draw(camera, maze, (float)s.x / (float)s.y, lights);
        window.display();
    }
    return 0;
}