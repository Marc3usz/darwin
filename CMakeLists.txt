cmake_minimum_required(VERSION 3.24)

project(opcode_evolution_simulator VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

find_package(raylib 5.0 QUIET)

if(NOT raylib_FOUND)
    FetchContent_Declare(
        raylib
        GIT_REPOSITORY https://github.com/raysan5/raylib.git
        GIT_TAG 5.0
    )
    FetchContent_MakeAvailable(raylib)
endif()

add_executable(opcode_evolution
    src/main.cpp
    src/random.cpp
    src/renderer.cpp
    src/simulation.cpp
)

target_include_directories(opcode_evolution PRIVATE src)
target_link_libraries(opcode_evolution PRIVATE raylib)

if(MSVC)
    target_compile_options(opcode_evolution PRIVATE /W4 /permissive-)
else()
    target_compile_options(opcode_evolution PRIVATE -Wall -Wextra -Wpedantic)
endif()
