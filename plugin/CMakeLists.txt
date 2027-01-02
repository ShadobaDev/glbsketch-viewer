# A plug-in for glbsketch-window with one version of glbsketch in it, built apart from the window, by any compiler:
#   cmake -S plugin -B build/plugin-0.2.0 -DGLBSKETCH=0.2.0     a tag, a branch or a commit
#   cmake -S plugin -B build/plugin-mine  -DGLBSKETCH=../glbsketch   a folder, its changes compiled with each build
#   cmake --build build/plugin-mine --config Release
cmake_minimum_required(VERSION 3.25)

get_property(several GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT several AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Its times are to be compared" FORCE)
endif()
project(glbsketch-plugin LANGUAGES C CXX)

# One file to be loaded anywhere.
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
elseif(MINGW)
    add_link_options(-static)
else()
    add_link_options(-static-libgcc -static-libstdc++)
endif()

set(GLBSKETCH "" CACHE STRING "Which glbsketch: a tag, a branch or a commit of its repository, or a folder")
if(GLBSKETCH STREQUAL "")
    message(FATAL_ERROR "Say which glbsketch: -DGLBSKETCH=0.2.0, or a folder.")
endif()
get_filename_component(folder "${GLBSKETCH}" ABSOLUTE BASE_DIR "${CMAKE_BINARY_DIR}/../..") # as seen from the repository
if(EXISTS "${folder}/CMakeLists.txt")
    set(glbsketch_is_folder TRUE)
    set(glbsketch_SOURCE_DIR "${folder}")
    add_subdirectory("${folder}" glbsketch)
else()
    include(FetchContent)
    FetchContent_Declare(glbsketch URL "https://github.com/ShadobaDev/glbsketch/archive/${GLBSKETCH}.zip" DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    FetchContent_MakeAvailable(glbsketch)
endif()

include(plugin.cmake)
add_glbsketch_plugin(glbsketch-plugin)
if(MSVC)
    target_compile_options(glbsketch-plugin PRIVATE /W4 /utf-8 /permissive-)
endif()
