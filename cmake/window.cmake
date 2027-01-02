# glbsketch-window: SDL opens the window, Dear ImGui draws what is in the panel. Neither is downloaded without it.

if(UNIX AND CMAKE_EXE_LINKER_FLAGS MATCHES "-static( |$)")
    message(FATAL_ERROR "The window cannot be wholly static: SDL loads the system's libraries while it runs. Use the preset linux-window.")
endif()

set(SDL_SHARED OFF)
set(SDL_STATIC ON)
set(SDL_TEST_LIBRARY OFF)
foreach(part AUDIO CAMERA GPU HAPTIC HIDAPI JOYSTICK POWER SENSOR) # only a window, the mouse and the keys are used
    set(SDL_${part} OFF)
endforeach()
FetchContent_Declare(SDL3
    URL      https://github.com/libsdl-org/SDL/releases/download/release-3.4.22/SDL3-3.4.22.tar.gz
    URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    SYSTEM)
FetchContent_Declare(imgui
    URL      https://github.com/ocornut/imgui/archive/refs/tags/v1.93.1.zip
    URL_HASH SHA256=46995be2b3185c6132491673635945b0b18b22a4d28f31ef0e6f331ac165a267
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(SDL3 imgui)

add_library(imgui STATIC # it has no build of its own
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdl3.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_sdlrenderer3.cpp")
target_include_directories(imgui SYSTEM PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_DEFAULT_FONT) # the letters are those below
target_link_libraries(imgui PUBLIC SDL3::SDL3-static)

# What of the window the tests can reach.
add_library(window_parts STATIC
    src/camera_mover.cpp src/camera_mover.hpp
    src/compare_row.cpp src/compare_row.hpp
    src/drawing_difference.cpp src/drawing_difference.hpp
    src/drawing_inside.hpp
    src/drawing_part.cpp src/drawing_part.hpp
    src/drawing_thread.cpp src/drawing_thread.hpp
    src/file_watch.cpp src/file_watch.hpp
    src/library.cpp src/library.hpp
    src/picture_zoom.cpp src/picture_zoom.hpp
    src/scene_reader.cpp src/scene_reader.hpp
    src/shot_list.cpp src/shot_list.hpp
    src/things.cpp src/things.hpp
    src/times.hpp
    src/version_list.cpp src/version_list.hpp
    src/workbench.cpp src/workbench.hpp)
if(FETCHCONTENT_SOURCE_DIR_GLBSKETCH)
    set(glbsketch_is_folder TRUE)
endif()
include(plugin/plugin.cmake)
glbsketch_plugin_in(window_parts) # the version built in is reached as the loaded ones are
find_package(Threads REQUIRED)
target_link_libraries(window_parts PUBLIC viewer imgui Threads::Threads PRIVATE viewer_warnings)

add_executable(glbsketch-window WIN32
    src/compare_strip.cpp src/compare_strip.hpp
    src/gui.cpp src/gui.hpp
    src/panel.cpp src/panel.hpp
    src/picture_view.cpp src/picture_view.hpp
    src/window.cpp)
# Windows takes the icon from the program's file; elsewhere the window is given it.
if(WIN32)
    target_sources(glbsketch-window PRIVATE icons/icon.rc)
    set_source_files_properties(icons/icon.rc PROPERTIES OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/icons/icon.ico" INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/icons")
else()
    embed(glbsketch-window icon.hpp k_icon "${CMAKE_CURRENT_SOURCE_DIR}/icons/icon.png" "icons/icon.png")
endif()

# The letters are built into the program. ImGui's own font has none past Latin-1, and things may have any names.
embed(glbsketch-window font.hpp k_font "${imgui_SOURCE_DIR}/misc/fonts/Roboto-Medium.ttf" "Roboto-Medium.ttf (Apache License 2.0)")
target_compile_definitions(glbsketch-window PRIVATE GLBSKETCH_VIEWER_VERSION="${PROJECT_VERSION}")
target_link_libraries(glbsketch-window PRIVATE window_parts viewer_warnings)

add_executable(glbsketch-compare src/compare.cpp)
target_compile_definitions(glbsketch-compare PRIVATE GLBSKETCH_VIEWER_VERSION="${PROJECT_VERSION}")
target_link_libraries(glbsketch-compare PRIVATE window_parts viewer_warnings)
