# What is released of the window: cmake --install BUILD --component window. What every package has is in CMakeLists.txt.

install(TARGETS glbsketch-window glbsketch-compare RUNTIME DESTINATION . COMPONENT window)
install(FILES docs/WINDOW.md DESTINATION . RENAME README.md COMPONENT window)
install(DIRECTORY plugin DESTINATION . COMPONENT window) # plug-ins are built from it, and have to fit this window

install(FILES "${imgui_SOURCE_DIR}/LICENSE.txt" DESTINATION licenses RENAME imgui.txt  COMPONENT window)
install(FILES licenses/Apache-2.0.txt           DESTINATION licenses RENAME roboto.txt COMPONENT window)

# Some files of SDL are by others, whose notices stand in the files only.
file(READ "${SDL3_SOURCE_DIR}/LICENSE.txt" licence)
file(READ "${SDL3_SOURCE_DIR}/src/video/yuv2rgb/LICENSE" part)
string(APPEND licence "\n\n==== src/video/yuv2rgb ====\n\n${part}")
foreach(file libm/e_atan2.c events/imKStoUCS.c filesystem/unix/SDL_sysfilesystem.c video/x11/edid-parse.c video/x11/xsettings-client.c)
    file(READ "${SDL3_SOURCE_DIR}/src/${file}" part)
    string(REGEX MATCH "Permission (is hereby granted|to use, copy)" notice "${part}") # the comment round these words
    string(FIND "${part}" "${notice}" at)
    if(notice STREQUAL "" OR at EQUAL -1)
        message(FATAL_ERROR "No notice in SDL's ${file}: see what its licence is now.")
    endif()
    string(SUBSTRING "${part}" 0 ${at} before)
    string(FIND "${before}" "/*" begin REVERSE)
    string(SUBSTRING "${part}" ${begin} -1 part)
    string(FIND "${part}" "*/" end)
    string(SUBSTRING "${part}" 0 ${end} part)
    string(APPEND licence "\n\n==== src/${file} ====\n\n${part}*/\n")
endforeach()
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/licenses/sdl.txt" "${licence}")
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/licenses/sdl.txt" DESTINATION licenses COMPONENT window)
