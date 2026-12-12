cmake_minimum_required(VERSION 3.28)

# Path to the evogine engine checkout
set(EVOGINE_DIR "${CMAKE_CURRENT_LIST_DIR}/../evogine" CACHE PATH "evogine engine root")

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
# The engine's ImGui hook is disabled upstream (#if 0); the game builds its own ImGui below.
set(IMGUI_EXTENSION_ENABLED OFF CACHE BOOL "Enable feature" FORCE)
set(UTILS_ENABLED ON CACHE BOOL "Enable feature" FORCE)
set(INPUT_ENABLED ON CACHE BOOL "Enable feature" FORCE)
add_subdirectory(${EVOGINE_DIR}/src engine_build)

target_link_libraries(dynamon PRIVATE evogine)

# Dear ImGui for the HUD and menus, built here so the engine stays untouched.
# Only the OpenGL3 renderer backend is used; input is fed from evogine's input manager.
set(IMGUI_DIR ${EVOGINE_DIR}/thirdparty/imgui)
add_library(dynamon_imgui STATIC
    ${IMGUI_DIR}/imgui.cpp
    ${IMGUI_DIR}/imgui_draw.cpp
    ${IMGUI_DIR}/imgui_widgets.cpp
    ${IMGUI_DIR}/imgui_tables.cpp
    ${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(dynamon_imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_link_libraries(dynamon_imgui PUBLIC ${CMAKE_DL_LIBS})
target_link_libraries(dynamon PRIVATE dynamon_imgui)
target_compile_definitions(dynamon PRIVATE DYNAMON_RESOURCE_DIR="${CMAKE_CURRENT_LIST_DIR}/resources")
ADD_RESOURCE_PATH("game,${CMAKE_CURRENT_LIST_DIR}/resources")
GENERATE_SHADER_CACHE()
GENERATE_RESOURCE_HEADER()
generate_components()
GENERATE_ECS_HEADER()

add_custom_command(TARGET dynamon POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy -t
        $<TARGET_FILE_DIR:dynamon>
        $<TARGET_RUNTIME_DLLS:dynamon>
        COMMAND_EXPAND_LISTS
)
