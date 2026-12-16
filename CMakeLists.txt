cmake_minimum_required(VERSION 3.21)
project(OpenFramePS5 VERSION 0.1.0 LANGUAGES C)

add_library(openframe STATIC src/plan.c)
add_library(OpenFrame::openframe ALIAS openframe)
target_include_directories(openframe PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_features(openframe PRIVATE c_std_99)

if(PROJECT_IS_TOP_LEVEL)
    include(CTest)
    add_executable(openframe_minimal examples/minimal.c)
    target_link_libraries(openframe_minimal PRIVATE OpenFrame::openframe)
    target_compile_features(openframe_minimal PRIVATE c_std_99)

    if(BUILD_TESTING)
        add_executable(openframe_tests tests/test_plan.c)
        target_link_libraries(openframe_tests PRIVATE OpenFrame::openframe)
        target_compile_features(openframe_tests PRIVATE c_std_99)
        add_test(NAME planner COMMAND openframe_tests)
        add_test(NAME minimal COMMAND openframe_minimal)
    endif()

    install(TARGETS openframe EXPORT OpenFrameTargets ARCHIVE DESTINATION lib)
    install(DIRECTORY include/ DESTINATION include)
    install(EXPORT OpenFrameTargets NAMESPACE OpenFrame::
            FILE OpenFrameConfig.cmake DESTINATION lib/cmake/OpenFrame)
    install(FILES LICENSE DESTINATION share/OpenFrame)
endif()
