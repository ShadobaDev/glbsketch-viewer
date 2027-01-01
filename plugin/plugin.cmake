# The plug-in's source in a target, told which glbsketch it is built with. glbsketch is there already.
set(plugin_folder "${CMAKE_CURRENT_LIST_DIR}")

function(glbsketch_plugin_in target)
    get_directory_property(version DIRECTORY "${glbsketch_SOURCE_DIR}" DEFINITION PROJECT_VERSION)
    if(glbsketch_is_folder)
        string(APPEND version " of a folder") # it may have changes that no version has
    endif()
    target_sources(${target} PRIVATE "${plugin_folder}/glbsketch_plugin.cpp" "${plugin_folder}/glbsketch_plugin.h")
    target_include_directories(${target} PUBLIC "${plugin_folder}")
    target_link_libraries(${target} PRIVATE glbsketch::glbsketch)
    target_compile_definitions(${target} PRIVATE
        "GLBSKETCH_PLUGIN_NAME=\"${version}, ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}, $<CONFIG>\""
        GLBSKETCH_PLUGIN_RELEASE=$<CONFIG:Release>)
    # What glbsketch tells of its inside is not among its public headers, and not in every version.
    if(EXISTS "${glbsketch_SOURCE_DIR}/src/inside.hpp")
        target_compile_definitions(${target} PRIVATE "GLBSKETCH_PLUGIN_INSIDE=\"${glbsketch_SOURCE_DIR}/src/inside.hpp\"")
    endif()
endfunction()

# A shared library to be loaded by the window. Several are loaded at once, each with a glbsketch in it, so none shows the others its names.
function(add_glbsketch_plugin target)
    add_library(${target} MODULE)
    glbsketch_plugin_in(${target})
    set_target_properties(${target} PROPERTIES PREFIX "" CXX_EXTENSIONS OFF CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
    target_compile_features(${target} PRIVATE cxx_std_20)
    if(WIN32)
        target_compile_definitions(${target} PRIVATE "GLBSKETCH_PLUGIN_EXPORT=__declspec(dllexport)")
    else()
        target_compile_definitions(${target} PRIVATE "GLBSKETCH_PLUGIN_EXPORT=__attribute__((visibility(\"default\")))")
        target_link_options(${target} PRIVATE -Wl,--exclude-libs,ALL -Wl,-Bsymbolic -Wl,--no-undefined)
    endif()
endfunction()
