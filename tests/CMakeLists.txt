find_package(GTest CONFIG QUIET)
if(NOT GTest_FOUND)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(GTest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
        URL_HASH SHA256=1f357c27ca988c3f7c6b4bf68a9395005ac6761f034046e9dde0896e3aba00e4
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    set(gtest_force_shared_crt OFF CACHE BOOL "" FORCE) # the program's runtime is static, and so is the tests'
    FetchContent_MakeAvailable(GTest)
endif()

add_executable(viewer-tests test_mcp_server.cpp test_picture.cpp test_scene_tools.cpp)
target_include_directories(viewer-tests SYSTEM PRIVATE "${glbsketch_SOURCE_DIR}/tests") # its glb_builder.hpp makes scenes
target_link_libraries(viewer-tests PRIVATE viewer miniz viewer_warnings GTest::gtest_main)

if(GLBSKETCH_VIEWER_WINDOW)
    target_sources(viewer-tests PRIVATE test_library.cpp test_window.cpp test_workbench.cpp)
    add_glbsketch_plugin(test-plugin)
    add_dependencies(viewer-tests test-plugin)
    target_compile_definitions(viewer-tests PRIVATE "TEST_PLUGIN=\"$<TARGET_FILE:test-plugin>\"")
    target_link_libraries(viewer-tests PRIVATE window_parts)
endif()

include(GoogleTest)
gtest_discover_tests(viewer-tests DISCOVERY_MODE PRE_TEST)

add_test(NAME stdio
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:glbsketch-viewer>" "-DWORK=${CMAKE_CURRENT_BINARY_DIR}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/stdio.cmake")
set_tests_properties(stdio PROPERTIES TIMEOUT 10) # one that does not end when its input does
