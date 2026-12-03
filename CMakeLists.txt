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
# Os fantasmas sao recoloridos a partir do blinky (ver loadSprites): os PNGs das outras cores nao sao embutidos.
list(FILTER SPRITE_PNGS EXCLUDE REGEX "/ghost_images/(pinky|inky|clyde)/")
add_custom_command(
    OUTPUT ${GEN_DIR}/sprites_data.cpp
    COMMAND sprite_packer ${CMAKE_SOURCE_DIR}/assets ${GEN_DIR}/sprites_data.cpp ghost_images/pinky ghost_images/inky ghost_images/clyde
    DEPENDS sprite_packer ${SPRITE_PNGS}
    COMMENT "Convertendo sprites PNG em dados embutidos")

# --- ferramenta de build: converte maps/*.txt em arrays embutidos ---
add_executable(map_packer tools/map_packer.cpp)

set(MAPS_CPP ${GEN_DIR}/maps_data.cpp)
file(GLOB MAP_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/maps/*.txt)
add_custom_command(
    OUTPUT ${MAPS_CPP}
    COMMAND map_packer ${CMAKE_SOURCE_DIR}/maps ${MAPS_CPP}
    DEPENDS map_packer ${MAP_FILES}
    COMMENT "Convertendo mapas TXT em dados embutidos")

add_executable(chomper
    src/main.cpp
    src/adapters/FileMapAdapter.cpp
    src/game/Game.cpp
    src/game/EntityManager.cpp
    src/game/Level.cpp
    src/game/Screen.cpp
    src/game/Maze.cpp
    src/graphics/SpriteSheet.cpp
    src/graphics/GraphicsManager.cpp
    src/adapters/SDL2GraphicsAdapter.cpp
    src/adapters/SDL2InputAdapter.cpp
    src/adapters/SimThreadAdapter.cpp
    src/adapters/SimInterruptAdapter.cpp
    src/input/InputManager.cpp
    src/threading/GameThread.cpp
    src/threading/characters/EntityThread.cpp
    src/threading/characters/PlayerThread.cpp
    src/threading/characters/GhostThread.cpp
    src/threading/characters/ChaserThread.cpp
    src/threading/characters/AmbushThread.cpp
    src/threading/characters/FlankThread.cpp
    src/threading/characters/ShyThread.cpp
    src/threading/GraphicsThread.cpp
    src/threading/InputThread.cpp
    src/assets/SpriteData.cpp
    ${GEN_DIR}/sprites_data.cpp
    ${MAPS_CPP})

find_package(Threads REQUIRED)
target_include_directories(chomper PRIVATE src)
target_link_libraries(chomper PRIVATE Threads::Threads)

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
