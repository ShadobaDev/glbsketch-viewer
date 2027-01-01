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
target_link_libraries(imgui PUBLIC SDL3::SDL3-static)

add_executable(glbsketch-window WIN32 src/window.cpp)
target_link_libraries(glbsketch-window PRIVATE viewer imgui viewer_warnings)
