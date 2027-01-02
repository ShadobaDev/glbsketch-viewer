cmake_minimum_required(VERSION 3.25)

project(glbsketch-viewer
    VERSION 0.1.1
    DESCRIPTION "Shows an AI assistant what a 3D scene (GLB) looks like, over MCP"
    LANGUAGES C CXX)

option(GLBSKETCH_VIEWER_TESTS "Build the tests" ON)
option(GLBSKETCH_VIEWER_WINDOW "Build the window, for those who develop glbsketch" OFF)
option(GLBSKETCH_VIEWER_WERROR "Warnings are errors" ON)

# One file to be copied anywhere: a client starts it without the compiler's folder on PATH.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
elseif(MINGW)
    add_link_options(-static)
endif()

# To try a change of glbsketch that is not released: -DFETCHCONTENT_SOURCE_DIR_GLBSKETCH=<its folder>
include(FetchContent)
FetchContent_Declare(glbsketch
    URL      https://github.com/ShadobaDev/glbsketch/archive/refs/tags/0.2.2.zip
    URL_HASH SHA256=187e4f0b8eec4fbc9bbb67a0c876530bc51c5bd327bc710566ac4b17a2124df2
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM)
FetchContent_Declare(nlohmann_json
    URL      https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
    URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM)
FetchContent_Declare(miniz
    URL      https://github.com/richgel999/miniz/releases/download/3.1.2/miniz-3.1.2.zip
    URL_HASH SHA256=f0446d863f9c19926ad9483c523fdc42e42b8d4a6a431d27e09d49c79a140d9a
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(glbsketch nlohmann_json miniz)
add_library(miniz STATIC "${miniz_SOURCE_DIR}/miniz.c") # what is released has no build of its own
target_include_directories(miniz SYSTEM PUBLIC "${miniz_SOURCE_DIR}")

# For our own code; what is downloaded is compiled as it comes.
add_library(viewer_warnings INTERFACE)
if(MSVC)
    target_compile_options(viewer_warnings INTERFACE /W4 /utf-8 /permissive- $<$<BOOL:${GLBSKETCH_VIEWER_WERROR}>:/WX>)
else()
    target_compile_options(viewer_warnings INTERFACE
        -Wall -Wextra -Wpedantic -Wshadow -Wconversion $<$<BOOL:${GLBSKETCH_VIEWER_WERROR}>:-Werror>)
endif()

# All of the program but main(), so that the tests can reach it.
add_library(viewer STATIC
    src/arguments.cpp src/arguments.hpp
    src/mcp_server.cpp src/mcp_server.hpp
    src/picture.cpp src/picture.hpp
    src/scene_file.cpp src/scene_file.hpp
    src/scene_tools.cpp src/scene_tools.hpp
    src/tool.hpp)
include(cmake/embed.cmake)
embed(viewer tools_json.hpp k_toolsJson "${CMAKE_CURRENT_SOURCE_DIR}/mcp/tools.json" "mcp/tools.json")
target_include_directories(viewer PUBLIC src)
target_compile_features(viewer PUBLIC cxx_std_20)
target_link_libraries(viewer PUBLIC glbsketch::glbsketch nlohmann_json::nlohmann_json PRIVATE miniz viewer_warnings)
set_target_properties(viewer PROPERTIES CXX_EXTENSIONS OFF)

add_executable(glbsketch-viewer src/main.cpp)
target_compile_definitions(glbsketch-viewer PRIVATE GLBSKETCH_VIEWER_VERSION="${PROJECT_VERSION}")
target_link_libraries(glbsketch-viewer PRIVATE viewer viewer_warnings)

set(packages program)
if(GLBSKETCH_VIEWER_WINDOW)
    include(cmake/window.cmake)
    include(cmake/window_package.cmake)
    list(APPEND packages window)
endif()

# What is released: cmake --install BUILD --component program, and --component window. The licences are of what is built into each.
install(TARGETS glbsketch-viewer RUNTIME DESTINATION . COMPONENT program)
install(FILES README.md DESTINATION . COMPONENT program)
FetchContent_GetProperties(cgltf SOURCE_DIR cgltf_folder) # glbsketch downloads it
foreach(package ${packages})
    install(FILES LICENSE DESTINATION . COMPONENT ${package})
    install(FILES "${glbsketch_SOURCE_DIR}/LICENSE.MIT"     DESTINATION licenses RENAME glbsketch.txt     COMPONENT ${package})
    install(FILES "${cgltf_folder}/LICENSE"                 DESTINATION licenses RENAME cgltf.txt         COMPONENT ${package})
    install(FILES "${nlohmann_json_SOURCE_DIR}/LICENSE.MIT" DESTINATION licenses RENAME nlohmann-json.txt COMPONENT ${package})
    install(FILES "${miniz_SOURCE_DIR}/LICENSE"             DESTINATION licenses RENAME miniz.txt         COMPONENT ${package})
endforeach()
if(CMAKE_EXE_LINKER_FLAGS MATCHES "-static( |$)" AND EXISTS /usr/share/doc/libc6-dev/copyright)
    install(FILES /usr/share/doc/libc6-dev/copyright DESTINATION licenses RENAME glibc.txt COMPONENT program)
endif()

if(GLBSKETCH_VIEWER_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
