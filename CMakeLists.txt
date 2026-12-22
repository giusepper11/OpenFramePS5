cmake_minimum_required(VERSION 3.21)
project(OpenFramePS5 VERSION 0.1.1 LANGUAGES C)

add_library(openframe STATIC src/plan.c src/fsr31.c src/validate.c src/frame_source.c)
add_library(OpenFrame::openframe ALIAS openframe)
target_include_directories(openframe PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)
target_compile_features(openframe PRIVATE c_std_99)

if(PROJECT_IS_TOP_LEVEL)
    set(OPENFRAME_FSR31_SOURCE "" CACHE PATH "Local FidelityFX SDK v2.4.0 checkout")
    add_custom_target(openframe_stage_fsr31
        COMMAND "${CMAKE_COMMAND}" "-Dsource=${OPENFRAME_FSR31_SOURCE}"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/stage-fsr31.cmake"
        VERBATIM)
    include(CTest)
    option(OPENFRAME_FSR31_REFERENCE "Build the offscreen FSR Vulkan reference" OFF)
    if(OPENFRAME_FSR31_REFERENCE)
        add_subdirectory(tests/fsr31)
    endif()
    option(OPENFRAME_ENABLE_VULKAN_TESTS "Build offscreen Vulkan parity tests" OFF)
    add_executable(openframe_minimal examples/minimal.c)
    target_link_libraries(openframe_minimal PRIVATE OpenFrame::openframe)
    target_compile_features(openframe_minimal PRIVATE c_std_99)

    if(BUILD_TESTING)
        add_executable(openframe_tests tests/test_plan.c)
        target_link_libraries(openframe_tests PRIVATE OpenFrame::openframe)
        target_compile_features(openframe_tests PRIVATE c_std_99)
        add_test(NAME planner COMMAND openframe_tests)
        add_executable(openframe_source_tests tests/test_frame_source.c)
        target_link_libraries(openframe_source_tests PRIVATE OpenFrame::openframe)
        target_compile_features(openframe_source_tests PRIVATE c_std_99)
        add_test(NAME completed_frame_source COMMAND openframe_source_tests)
        add_executable(openframe_fsr31_tests tests/test_fsr31.c)
        target_include_directories(openframe_fsr31_tests PRIVATE src)
        target_link_libraries(openframe_fsr31_tests PRIVATE OpenFrame::openframe)
        target_compile_features(openframe_fsr31_tests PRIVATE c_std_99)
        add_test(NAME fsr31_contract COMMAND openframe_fsr31_tests)
        add_executable(drift_game_tests games/drift-gate/game.c games/drift-gate/test_game.c)
        target_compile_features(drift_game_tests PRIVATE c_std_99)
        add_test(NAME drift_game COMMAND drift_game_tests)
        add_test(NAME minimal COMMAND openframe_minimal)
        add_subdirectory(tests/quality)
        if(OPENFRAME_ENABLE_VULKAN_TESTS)
            add_subdirectory(tests/vulkan)
        endif()
    endif()

    install(TARGETS openframe EXPORT OpenFrameTargets ARCHIVE DESTINATION lib)
    install(FILES include/openframe/openframe.h include/openframe/fsr31.h
            DESTINATION include/openframe)
    install(EXPORT OpenFrameTargets NAMESPACE OpenFrame::
            FILE OpenFrameConfig.cmake DESTINATION lib/cmake/OpenFrame)
    install(FILES LICENSE DESTINATION share/OpenFrame)
    install(FILES examples/adapter.c DESTINATION share/OpenFrame/examples)
    install(FILES docs/adapter.md DESTINATION share/OpenFrame)
endif()
