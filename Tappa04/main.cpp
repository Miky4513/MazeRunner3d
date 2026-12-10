#include "glad/glad.h"
#include <SFML/Window.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
#include <iostream>
#include <cstdlib>
#include <ctime>
#include "hotshaders.hh"
#include "matrices.hh"
#include "rawmouse.hh"

const int MAZE_W = 21, MAZE_H = 21;
const float WALL_HEIGHT = 2.0f;
const float MOUSE_SENSITIVITY = 0.01f;
const float MAX_MOUSE_DELTA = 10.0f;

class Setup {
public:
    sf::Window* window;
    Setup () {
        sf::ContextSettings settings;
        settings.depthBits = 32; settings.stencilBits = 8;
        settings.antiAliasingLevel = 4;
        settings.attributeFlags = sf::ContextSettings::Attribute::Core;
        settings.majorVersion = 4; settings.minorVersion = 1;
        window = new sf::Window(sf::VideoMode({800, 600}),
            "MazeRunner3D - Tappa 04", sf::Style::Default, sf::State::Windowed, settings);
        window->setPosition(sf::Vector2i(100, 100));
        window->setVerticalSyncEnabled(true);
        if (!window->setActive(true)) { std::cerr << "GL fail\n"; exit(1); }
        if (!gladLoadGLLoader((GLADloadproc)sf::Context::getFunction)) { std::cerr << "glad fail\n"; exit(1); }
    }
    ~Setup () { delete window; }
};

class Camera {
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
    void rotate (sf::Vector2f d, float s = MOUSE_SENSITIVITY) {
        if (d.x > MAX_MOUSE_DELTA) d.x = MAX_MOUSE_DELTA;
        if (d.x < -MAX_MOUSE_DELTA) d.x = -MAX_MOUSE_DELTA;
        if (d.y > MAX_MOUSE_DELTA) d.y = MAX_MOUSE_DELTA;
        if (d.y < -MAX_MOUSE_DELTA) d.y = -MAX_MOUSE_DELTA;
        phi_deg += d.x * s; theta_deg -= d.y * s;
        if (theta_deg > 89) theta_deg = 89;
        if (theta_deg < -89) theta_deg = -89;
    }
    glm::mat4 view () const { return glm::lookAt(position, position + forward(), glm::vec3(0,1,0)); }
};

class Maze {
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

class Scene {
    std::vector<float> points; std::vector<unsigned int> indices;
    GLuint vbo, ebo, vao;
    GLint model_loc, vp_loc, color_loc;
public:
    Scene (fcg::Shaders& sh) { load(sh); }
    ~Scene () { glDeleteVertexArrays(1,&vao); glDeleteBuffers(1,&vbo); glDeleteBuffers(1,&ebo); }
    void load (fcg::Shaders& sh) {
        points = {
            -0.5f,-0.5f,0.5f, 0.5f,-0.5f,0.5f, 0.5f,0.5f,0.5f, -0.5f,0.5f,0.5f,
            -0.5f,-0.5f,-0.5f, 0.5f,-0.5f,-0.5f, 0.5f,0.5f,-0.5f, -0.5f,0.5f,-0.5f
        };
        indices = {0,1,2,2,3,0, 1,5,6,6,2,1, 5,4,7,7,6,5, 4,0,3,3,7,4, 3,2,6,6,7,3, 4,5,1,1,0,4};
        glGenBuffers(1,&vbo); glBindBuffer(GL_ARRAY_BUFFER,vbo);
        glBufferData(GL_ARRAY_BUFFER, points.size()*sizeof(float), points.data(), GL_STATIC_DRAW);
        glGenVertexArrays(1,&vao); glBindVertexArray(vao);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),(void*)0);
        glEnableVertexAttribArray(0);
        glGenBuffers(1,&ebo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,ebo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size()*sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);
        model_loc = glGetUniformLocation(sh.program, "model");
        vp_loc = glGetUniformLocation(sh.program, "vp");
        color_loc = glGetUniformLocation(sh.program, "u_color");
    }
    void draw (const Camera& cam, const Maze& maze, float ar) {
        glClearColor(0.55f, 0.70f, 0.85f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glm::mat4 vp = glm::perspective(glm::radians(60.0f), ar, 0.1f, 100.0f) * cam.view();
        glUniformMatrix4fv(vp_loc, 1, GL_FALSE, &vp[0][0]);
        glBindVertexArray(vao);
        for (int y=0; y<MAZE_H; ++y) for (int x=0; x<MAZE_W; ++x) {
            glm::mat4 m;
            if (maze.cells[y][x]==1) {
                m = fcg::translation(x+0.5f, WALL_HEIGHT*0.5f, y+0.5f) * fcg::scaling(1, WALL_HEIGHT, 1);
                glUniform3f(color_loc, 0.7f, 0.7f, 0.7f);
            } else {
                m = fcg::translation(x+0.5f, -0.05f, y+0.5f) * fcg::scaling(1, 0.1f, 1);
                glUniform3f(color_loc, 0.5f, 0.4f, 0.3f);
            }
            glUniformMatrix4fv(model_loc, 1, GL_FALSE, &m[0][0]);
            glDrawElements(GL_TRIANGLES, indices.size(), GL_UNSIGNED_INT, 0);
        }
    }
};

int main () {
    std::srand(std::time(nullptr));
    Setup setup; sf::Window& window = *setup.window;
    fcg::Shaders sh("resources/shaders/simple_model_vp.vert", "resources/shaders/simple_color.frag");
    sh.use();
    Scene scene(sh); Camera camera; Maze maze;
    fcg::RawMouse raw_mouse; sf::Clock clk;
    bool grabbed = false, running = true;
    glEnable(GL_DEPTH_TEST);
    while (running) {
        float dt = clk.restart().asSeconds(); if (dt > 0.1f) dt = 0.1f;
        while (const std::optional e = window.pollEvent()) {
            if (e->is<sf::Event::Closed>()) running = false;
            else if (const auto* r = e->getIf<sf::Event::Resized>()) glViewport(0,0,r->size.x,r->size.y);
            else if (const auto* k = e->getIf<sf::Event::KeyPressed>()) {
                if (k->scancode == sf::Keyboard::Scancode::Escape) running = false;
                else if (k->scancode == sf::Keyboard::Scancode::R) { maze.generate(); camera.position = glm::vec3(1.5f,1.0f,1.5f); camera.phi_deg = 0; camera.theta_deg = 0; }
                else if (k->scancode == sf::Keyboard::Scancode::V) { camera.phi_deg = 0; camera.theta_deg = 0; }
            }
            else if (const auto* mb = e->getIf<sf::Event::MouseButtonPressed>()) {
                if (mb->button == sf::Mouse::Button::Left) {
                    grabbed = !grabbed;
                    if (grabbed) raw_mouse.delta();
                    window.setMouseCursorGrabbed(grabbed);
                    window.setMouseCursorVisible(!grabbed);
                }
            }
            else if (const auto* raw = e->getIf<sf::Event::MouseMovedRaw>()) raw_mouse.event(*raw);
        }
        if (grabbed) camera.rotate(raw_mouse.delta()); else raw_mouse.delta();
        float as = 90*dt;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))  camera.rotate(sf::Vector2f(-as/MOUSE_SENSITIVITY,0));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) camera.rotate(sf::Vector2f( as/MOUSE_SENSITIVITY,0));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))    camera.rotate(sf::Vector2f(0,-as/MOUSE_SENSITIVITY));
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))  camera.rotate(sf::Vector2f(0, as/MOUSE_SENSITIVITY));
        glm::vec3 mv(0);
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W)) mv += camera.flat_forward();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S)) mv -= camera.flat_forward();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D)) mv += camera.right();
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A)) mv -= camera.right();
        float l = glm::length(mv);
        if (l > 0) camera.position += (mv/l) * 3.0f * dt;
        sf::Vector2u s = window.getSize();
        scene.draw(camera, maze, (float)s.x/s.y);
        window.display();
    }
    return 0;
}