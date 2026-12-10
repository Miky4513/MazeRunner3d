#include "glad/glad.h"
#include <SFML/Window.hpp>
#include <SFML/Window/Mouse.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <iostream>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include "hotshaders.hh"
#include "matrices.hh"

const int MAZE_W = 21;
const int MAZE_H = 21;
const float WALL_HEIGHT = 2.0f;
const float PLAYER_RADIUS = 0.2f;
const float MOUSE_SENSITIVITY = 0.15f;

// ---------- Setup ----------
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
            "MazeRunner3D - Tappa 05",
            sf::Style::Default,
            sf::State::Windowed,
            settings);

        window->setPosition(sf::Vector2i(100, 100));
        window->setVerticalSyncEnabled(true);
        if (!window->setActive(true)) {
            std::cerr << "Failure: SFML OpenGL Activation." << std::endl;
            exit(1);
        }
        if (!gladLoadGLLoader((GLADloadproc)sf::Context::getFunction)) {
            std::cerr << "Failure: glad loading." << std::endl;
            exit(1);
        }
    }
    ~Setup () { delete window; }
};

// ---------- Camera ----------
class Camera
{
public:
    glm::vec3 position = glm::vec3(1.5f, 1.0f, 1.5f);
    float phi_deg = 0.0f;
    float theta_deg = 0.0f;

    glm::vec3 forward () const
    {
        float p = glm::radians(phi_deg);
        float t = glm::radians(theta_deg);
        return glm::vec3(
            glm::sin(p) * glm::cos(t),
            glm::sin(t),
            -glm::cos(p) * glm::cos(t));
    }

    glm::vec3 flat_forward () const
    {
        glm::vec3 f = forward();
        float len = glm::length(glm::vec3(f.x, 0.0f, f.z));
        if (len < 0.0001f) return glm::vec3(0.0f, 0.0f, -1.0f);
        return glm::vec3(f.x / len, 0.0f, f.z / len);
    }

    glm::vec3 right () const
    {
        float p = glm::radians(phi_deg);
        return glm::vec3(glm::cos(p), 0.0f, glm::sin(p));
    }

    void drag (float dx, float dy)
    {
        phi_deg += dx * MOUSE_SENSITIVITY;
        theta_deg -= dy * MOUSE_SENSITIVITY;
        if (theta_deg > 89.0f) theta_deg = 89.0f;
        if (theta_deg < -89.0f) theta_deg = -89.0f;
    }

    void rotate (sf::Vector2f d, float s = MOUSE_SENSITIVITY)
    {
        phi_deg += d.x * s;
        theta_deg -= d.y * s;
        if (theta_deg > 89.0f) theta_deg = 89.0f;
        if (theta_deg < -89.0f) theta_deg = -89.0f;
    }

    glm::mat4 view () const
    {
        return glm::lookAt(position, position + forward(), glm::vec3(0.0f, 1.0f, 0.0f));
    }
};

// ---------- Labirinto ----------
class Maze
{
public:
    std::vector<std::vector<int>> cells;

    Maze () : cells(MAZE_H, std::vector<int>(MAZE_W, 1)) { generate(); }

    void generate ()
    {
        cells.assign(MAZE_H, std::vector<int>(MAZE_W, 1));

        std::vector<std::pair<int,int>> dirs = {{0,-2},{0,2},{-2,0},{2,0}};
        std::vector<std::pair<int,int>> stack;
        stack.push_back({1,1});
        cells[1][1] = 0;

        while (!stack.empty()) {
            int x = stack.back().first;
            int y = stack.back().second;

            std::vector<std::pair<int,int>> nb;
            for (int i = 0; i < 4; ++i) {
                int nx = x + dirs[i].first;
                int ny = y + dirs[i].second;
                if (nx > 0 && nx < MAZE_W-1 && ny > 0 && ny < MAZE_H-1 && cells[ny][nx] == 1)
                    nb.push_back({nx, ny});
            }

            if (!nb.empty()) {
                int idx = std::rand() % nb.size();
                int nx = nb[idx].first;
                int ny = nb[idx].second;
                cells[(y+ny)/2][(x+nx)/2] = 0;
                cells[ny][nx] = 0;
                stack.push_back({nx, ny});
            } else {
                stack.pop_back();
            }
        }
    }
};

bool is_wall (const Maze& maze, float x, float z, float r)
{
    int i0 = (int)std::floor(x - r);
    int i1 = (int)std::floor(x + r);
    int j0 = (int)std::floor(z - r);
    int j1 = (int)std::floor(z + r);
    for (int j = j0; j <= j1; ++j)
        for (int i = i0; i <= i1; ++i) {
            if (i < 0 || i >= MAZE_W || j < 0 || j >= MAZE_H) return true;
            if (maze.cells[j][i] == 1) return true;
        }
    return false;
}

// ---------- Scene ----------
class Scene
{
private:
    std::vector<float> points;
    std::vector<unsigned int> indices;
    GLuint vbo, ebo, vao;
    GLint model_loc, vp_loc, color_loc;

public:
    Scene (fcg::Shaders& shaders) { load(shaders); }
    ~Scene () { clean(); }

    void load (fcg::Shaders& shaders)
    {
        points = {
            -0.5f, -0.5f,  0.5f,   0.5f, -0.5f,  0.5f,   0.5f,  0.5f,  0.5f,  -0.5f,  0.5f,  0.5f,
            -0.5f, -0.5f, -0.5f,   0.5f, -0.5f, -0.5f,   0.5f,  0.5f, -0.5f,  -0.5f,  0.5f, -0.5f
        };
        indices = {
            0,1,2, 2,3,0,  1,5,6, 6,2,1,
            5,4,7, 7,6,5,  4,0,3, 3,7,4,
            3,2,6, 6,7,3,  4,5,1, 1,0,4
        };

        glGenBuffers(1, &vbo);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, points.size() * sizeof(float), points.data(), GL_STATIC_DRAW);

        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
        glEnableVertexAttribArray(0);

        glGenBuffers(1, &ebo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

        model_loc = glGetUniformLocation(shaders.program, "model");
        vp_loc = glGetUniformLocation(shaders.program, "vp");
        color_loc = glGetUniformLocation(shaders.program, "u_color");
    }

    void clean ()
    {
        glDeleteVertexArrays(1, &vao);
        glDeleteBuffers(1, &vbo);
        glDeleteBuffers(1, &ebo);
    }

    void draw (const Camera& cam, const Maze& maze, float ar)
    {
        glClearColor(0.55f, 0.70f, 0.85f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glm::mat4 view = cam.view();
        glm::mat4 proj = glm::perspective(glm::radians(60.0f), ar, 0.1f, 100.0f);
        glm::mat4 vp = proj * view;
        glUniformMatrix4fv(vp_loc, 1, GL_FALSE, &vp[0][0]);

        glBindVertexArray(vao);

        // Passata 1: muri
        glUniform3f(color_loc, 0.55f, 0.55f, 0.55f);
        for (int y = 0; y < MAZE_H; ++y)
            for (int x = 0; x < MAZE_W; ++x)
                if (maze.cells[y][x] == 1) {
                    glm::mat4 m = fcg::translation(x + 0.5f, WALL_HEIGHT * 0.5f, y + 0.5f)
                                * fcg::scaling(1.0f, WALL_HEIGHT, 1.0f);
                    glUniformMatrix4fv(model_loc, 1, GL_FALSE, &m[0][0]);
                    glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
                }

        // Passata 2: pavimento
        glUniform3f(color_loc, 0.35f, 0.22f, 0.12f);
        for (int y = 0; y < MAZE_H; ++y)
            for (int x = 0; x < MAZE_W; ++x)
                if (maze.cells[y][x] == 0) {
                    glm::mat4 m = fcg::translation(x + 0.5f, -0.05f, y + 0.5f)
                                * fcg::scaling(1.0f, 0.1f, 1.0f);
                    glUniformMatrix4fv(model_loc, 1, GL_FALSE, &m[0][0]);
                    glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
                }
    }
};

// ---------- Main ----------
int main ()
{
    std::srand(std::time(nullptr));

    Setup setup;
    sf::Window& window = *setup.window;

    fcg::Shaders shaders("resources/shaders/simple_model_vp.vert",
                         "resources/shaders/simple_color.frag");
    shaders.use();

    Scene scene(shaders);
    Camera camera;
    Maze maze;

    glEnable(GL_DEPTH_TEST);

    sf::Clock delta_clock;
    bool running = true;

    // Stato del mouse: "look mode" attivata/disattivata con il click
    bool look_mode = false;
    sf::Vector2i prev_mouse = sf::Mouse::getPosition(window);

    while (running) {
        float dt = delta_clock.restart().asSeconds();
        if (dt > 0.1f) dt = 0.1f;

        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>())
                running = false;
            else if (const auto* r = event->getIf<sf::Event::Resized>())
                glViewport(0, 0, r->size.x, r->size.y);
            else if (const auto* k = event->getIf<sf::Event::KeyPressed>()) {
                if (k->scancode == sf::Keyboard::Scancode::Escape)
                    running = false;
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
                        // Ricentra il cursore per evitare scatti iniziali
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

        // Frecce per ruotare (fallback, sempre attivo)
        float arrow_speed = 90.0f * dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))
            camera.rotate(sf::Vector2f(-arrow_speed / MOUSE_SENSITIVITY, 0.0f));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))
            camera.rotate(sf::Vector2f(arrow_speed / MOUSE_SENSITIVITY, 0.0f));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))
            camera.rotate(sf::Vector2f(0.0f, -arrow_speed / MOUSE_SENSITIVITY));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))
            camera.rotate(sf::Vector2f(0.0f, arrow_speed / MOUSE_SENSITIVITY));

        // Movimento WASD
        glm::vec3 move(0.0f);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) move += camera.flat_forward();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) move -= camera.flat_forward();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) move += camera.right();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) move -= camera.right();

        float mlen = glm::length(move);
        if (mlen > 0.0f) {
            glm::vec3 step = (move / mlen) * 3.0f * dt;
            float nx = camera.position.x + step.x;
            if (!is_wall(maze, nx, camera.position.z, PLAYER_RADIUS)) camera.position.x = nx;
            float nz = camera.position.z + step.z;
            if (!is_wall(maze, camera.position.x, nz, PLAYER_RADIUS)) camera.position.z = nz;
        }

        sf::Vector2u s = window.getSize();
        scene.draw(camera, maze, (float)s.x / (float)s.y);
        window.display();
    }

    return 0;
}