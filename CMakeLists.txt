cmake_minimum_required(VERSION 3.16)
project(MazeRunner3D)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SFML 3 COMPONENTS Graphics Window System REQUIRED)
find_package(OpenGL REQUIRED)
find_package(glm REQUIRED)

add_library(glad STATIC src/glad.c)
target_include_directories(glad PUBLIC include)

file(COPY ${CMAKE_SOURCE_DIR}/resources DESTINATION ${CMAKE_BINARY_DIR})

function(add_tappa NAME)
    add_executable(${NAME} ${NAME}/main.cpp)
    target_include_directories(${NAME} PRIVATE include)
    target_link_libraries(${NAME} PRIVATE SFML::Graphics OpenGL::GL glm::glm glad)
endfunction()

add_tappa(Tappa01)
add_tappa(Tappa02)
add_tappa(Tappa03)
add_tappa(Tappa04)
add_tappa(Tappa05)
add_tappa(Tappa06)
add_tappa(Tappa07)
add_tappa(Tappa08)