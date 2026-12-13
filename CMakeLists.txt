cmake_minimum_required(VERSION 3.28)

# evogine is a git submodule (git submodule update --init --recursive)
set(EVOGINE_DIR "${CMAKE_CURRENT_LIST_DIR}/evogine" CACHE PATH "evogine engine root")
if (NOT EXISTS "${EVOGINE_DIR}/src/cmake/evogine.cmake")
    message(FATAL_ERROR "evogine not found at ${EVOGINE_DIR}: run git submodule update --init --recursive")
endif ()

include(${EVOGINE_DIR}/src/cmake/evogine.cmake)
include(${EVOGINE_DIR}/src/cmake/cmake.cmake)
set(APPLICATION_TARGET dynamon)
project(dynamon)

set(EVOGINE_GAME_APPLICATION_PROFILE ${CMAKE_CURRENT_LIST_DIR}/game_application_profile.json
    CACHE FILEPATH "Game application profile" FORCE)

set(PROJECT_ROOT_DIR ${CMAKE_CURRENT_LIST_DIR})
file(GLOB_RECURSE PROJECT_SOURCE_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/src/*.cpp")
file(GLOB_RECURSE PROJECT_HEADER_FILES CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/src/*.h")
add_executable(dynamon ${PROJECT_SOURCE_FILES} ${PROJECT_HEADER_FILES})
target_include_directories(dynamon PRIVATE "${CMAKE_CURRENT_LIST_DIR}/src/")

set(WINDOW_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(WINDOW_BACKEND sdl CACHE STRING "Set backend" FORCE)
set(ECS_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(GRAPHICS_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(GRAPHICS_BACKEND opengl CACHE STRING "Set backend" FORCE)
set(RESOURCE_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(NLOHMANNJSON_EXTENSION_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(SDL_EXTENSION_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(FASTGLTF_EXTENSION_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(STB_EXTENSION_ENABLED ON CACHE BOOL "Enable feature" FORCE)
# HUD and menus are Dear ImGui, drawn by the engine's ImGui overlay pass
set(IMGUI_EXTENSION_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(UTILS_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(INPUT_ENABLED ON CACHE BOOL "Enable feature" FORCE)
add_subdirectory(${EVOGINE_DIR}/src engine_build)

target_link_libraries(dynamon PRIVATE evogine)
target_compile_definitions(dynamon PRIVATE DYNAMON_RESOURCE_DIR="${CMAKE_CURRENT_LIST_DIR}/resources")
ADD_RESOURCE_PATH("game,${CMAKE_CURRENT_LIST_DIR}/resources")
GENERATE_SHADER_CACHE()
GENERATE_RESOURCE_HEADER()
generate_components()
GENERATE_ECS_HEADER()
if (EMSCRIPTEN)
    # All meshes are generated in code; the only textures are the engine's 1x1 defaults
    # and its LUT. Preload them as they are instead of converting them to KTX2.
    set(EVOGINE_STAGE_PROFILE "" CACHE FILEPATH "Stage profile" FORCE)
endif ()
# DISTRIBUTION builds a self-contained folder: dist/ on Linux, a web page on Emscripten
EVOGINE_ADD_STAGING(${APPLICATION_TARGET} DISTRIBUTION)

if (EMSCRIPTEN)
    # Dynamon's own loading page; given after the engine's shell so it takes precedence
    target_link_options(dynamon PRIVATE
        "SHELL:--shell-file \"${CMAKE_CURRENT_LIST_DIR}/web/shell.html\""
        "-sINITIAL_MEMORY=134217728"
    )
    set_property(TARGET dynamon APPEND PROPERTY LINK_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/web/shell.html")
else ()
    add_custom_command(TARGET dynamon POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy -t
        $<TARGET_FILE_DIR:dynamon>
        $<TARGET_RUNTIME_DLLS:dynamon>
        COMMAND_EXPAND_LISTS
    )
endif ()
