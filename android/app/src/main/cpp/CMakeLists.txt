cmake_minimum_required(VERSION 3.22.1)
project(broguece_android LANGUAGES C)

get_filename_component(BROGUE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../.." ABSOLUTE)
set(SDL_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../../vendor/SDL")

if(NOT EXISTS "${SDL_ROOT}/CMakeLists.txt")
    message(FATAL_ERROR "Missing vendored SDL2 at ${SDL_ROOT}")
endif()

set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
set(SDL_INSTALL OFF CACHE BOOL "" FORCE)
add_subdirectory("${SDL_ROOT}" "${CMAKE_BINARY_DIR}/vendor/SDL")

file(GLOB BROGUE_CORE_SOURCES CONFIGURE_DEPENDS
    "${BROGUE_ROOT}/src/brogue/*.c"
    "${BROGUE_ROOT}/src/variants/*.c"
)
set(BROGUE_PLATFORM_SOURCES
    "${BROGUE_ROOT}/src/platform/main.c"
    "${BROGUE_ROOT}/src/platform/platformdependent.c"
    "${BROGUE_ROOT}/src/platform/null-platform.c"
    "${BROGUE_ROOT}/src/platform/sdl2-platform.c"
    "${BROGUE_ROOT}/src/platform/sdl2-audio.c"
    "${BROGUE_ROOT}/src/platform/tiles.c"
    "${BROGUE_ROOT}/src/platform/mobile-ui.c"
    "${CMAKE_CURRENT_LIST_DIR}/android-bridge.c"
)

add_library(main SHARED ${BROGUE_CORE_SOURCES} ${BROGUE_PLATFORM_SOURCES})
target_include_directories(main PRIVATE
    "${BROGUE_ROOT}/src/brogue"
    "${BROGUE_ROOT}/src/platform"
    "${BROGUE_ROOT}/src/variants"
)
target_compile_definitions(main PRIVATE
    ANDROID
    BROGUE_SDL
    BROGUE_ANDROID
    main=SDL_main
    DATADIR=.
    BROGUE_EXTRA_VERSION="-android.1"
)
target_compile_options(main PRIVATE
    -std=c99
    -Wall
    -Wpedantic
    -Wno-parentheses
    -Wno-unused-result
    -Wno-format-overflow
    -Wno-missing-prototypes
)
target_link_libraries(main PRIVATE SDL2::SDL2 SDL2::SDL2main log android m)
