cmake_minimum_required(VERSION 3.16)
project(MazeChomper CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}) # executavel e maps/ na raiz do build

# SDL2: usa a instalada no sistema; senao baixa e compila (estatica).
find_package(SDL2 CONFIG QUIET)
if(NOT SDL2_FOUND)
    include(FetchContent)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    set(SDL_TEST OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(SDL2
        URL https://github.com/libsdl-org/SDL/releases/download/release-2.30.9/SDL2-2.30.9.tar.gz)
    FetchContent_MakeAvailable(SDL2)
endif()

# --- ferramenta de build: converte assets/*.png em arrays RGBA embutidos ---
add_executable(sprite_packer tools/sprite_packer.cpp)
target_include_directories(sprite_packer PRIVATE third_party)

set(GEN_DIR ${CMAKE_BINARY_DIR}/generated)
file(MAKE_DIRECTORY ${GEN_DIR})
file(GLOB_RECURSE SPRITE_PNGS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/assets/*.png)
add_custom_command(
    OUTPUT ${GEN_DIR}/sprites_data.cpp
    COMMAND sprite_packer ${CMAKE_SOURCE_DIR}/assets ${GEN_DIR}/sprites_data.cpp
    DEPENDS sprite_packer ${SPRITE_PNGS}
    COMMENT "Convertendo sprites PNG em dados embutidos")

add_executable(chomper
    src/main.cpp
    src/game/Game.cpp
    src/game/Maze.cpp
    src/game/Entity.cpp
    src/game/Player.cpp
    src/game/Ghost.cpp
    src/graphics/SpriteSheet.cpp
    src/graphics/GraphicsManager.cpp
    src/adapters/SDL2GraphicsAdapter.cpp
    src/adapters/SDL2InputAdapter.cpp
    src/adapters/SimThreadAdapter.cpp
    src/adapters/SimInterruptAdapter.cpp
    src/input/InputManager.cpp
    src/assets/SpriteData.cpp
    ${GEN_DIR}/sprites_data.cpp)

find_package(Threads REQUIRED)
target_include_directories(chomper PRIVATE src)
target_link_libraries(chomper PRIVATE Threads::Threads)

# copia os mapas para ao lado do executavel (a cada build, para pegar mapas novos)
add_custom_target(copy_maps ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/maps ${CMAKE_BINARY_DIR}/maps)
add_dependencies(chomper copy_maps)

if(TARGET SDL2::SDL2-static)
    target_link_libraries(chomper PRIVATE SDL2::SDL2-static)
elseif(TARGET SDL2-static)
    target_link_libraries(chomper PRIVATE SDL2-static)
else()
    target_link_libraries(chomper PRIVATE SDL2::SDL2)
endif()

if(MINGW)
    target_link_options(chomper PRIVATE -static-libgcc -static-libstdc++)
endif()
