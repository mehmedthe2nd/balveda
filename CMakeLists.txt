cmake_minimum_required(VERSION 3.20)
project(balveda LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)
pkg_check_modules(HYPRLAND REQUIRED IMPORTED_TARGET hyprland)

add_library(balveda SHARED
    src/main.cpp
    src/config.cpp
    src/events.cpp
    src/workspace_manager.cpp
)

target_include_directories(balveda PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

target_link_libraries(balveda PRIVATE
    PkgConfig::HYPRLAND
)

target_compile_options(balveda PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

set_target_properties(balveda PROPERTIES
    PREFIX ""
    OUTPUT_NAME "balveda"
)
