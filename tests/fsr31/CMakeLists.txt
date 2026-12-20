enable_language(CXX)
find_package(Vulkan REQUIRED)
add_executable(openframe_reference dispatch.cpp)
target_compile_features(openframe_reference PRIVATE cxx_std_17)
target_link_libraries(openframe_reference PRIVATE Vulkan::Vulkan)

set(OPENFRAME_FSR31_MODULES "" CACHE PATH "Generated classic SPIR-V directory")
if(BUILD_TESTING AND OPENFRAME_FSR31_MODULES)
    find_program(OPENFRAME_NODE node REQUIRED)
    set(probe_dir "${CMAKE_CURRENT_SOURCE_DIR}/../ps5")
    file(GLOB modules CONFIGURE_DEPENDS "${OPENFRAME_FSR31_MODULES}/*.spv")
    add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/inventory.h"
        COMMAND "${OPENFRAME_NODE}" "${probe_dir}/inventory.mjs" "${OPENFRAME_FSR31_MODULES}"
                "${CMAKE_CURRENT_BINARY_DIR}/inventory.h"
        DEPENDS "${probe_dir}/inventory.mjs" backend.mjs sequence.mjs "${PROJECT_SOURCE_DIR}/cmake/fsr31.sha256"
                "${OPENFRAME_FSR31_MODULES}/modules.json" ${modules}
        VERBATIM)
    add_executable(openframe_probe_host "${probe_dir}/probe.c" "${probe_dir}/native.c" "${probe_dir}/host.c"
                   "${probe_dir}/readback.c" "${probe_dir}/reconstruction.c"
                   "${PROJECT_SOURCE_DIR}/src/radv/flow.c"
                   "${PROJECT_SOURCE_DIR}/src/radv/generation.c"
                   "${PROJECT_SOURCE_DIR}/src/radv/temporal.c" "${PROJECT_SOURCE_DIR}/src/radv/pass.c"
                   "${CMAKE_CURRENT_BINARY_DIR}/inventory.h")
    target_include_directories(openframe_probe_host PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_compile_features(openframe_probe_host PRIVATE c_std_99)
    target_link_libraries(openframe_probe_host PRIVATE Vulkan::Vulkan)
    set(radv "${PROJECT_SOURCE_DIR}/src/radv")
    add_executable(openframe_playback_host playback_test.c "${radv}/session.c" "${radv}/playback.c"
        "${radv}/pass.c" "${radv}/temporal.c" "${radv}/flow.c" "${radv}/generation.c"
        "${CMAKE_CURRENT_BINARY_DIR}/inventory.h")
    target_compile_features(openframe_playback_host PRIVATE c_std_99)
    target_include_directories(openframe_playback_host PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(openframe_playback_host PRIVATE OpenFrame::openframe Vulkan::Vulkan)
    add_dependencies(openframe_probe_host openframe_playback_host)
    add_test(NAME fsr31_playback COMMAND openframe_playback_host)
    set_tests_properties(fsr31_playback PROPERTIES TIMEOUT 90 FAIL_REGULAR_EXPRESSION "Validation Error|VUID-")
    add_test(NAME fsr31_pipeline_host COMMAND openframe_probe_host)
    set_tests_properties(fsr31_pipeline_host PROPERTIES FAIL_REGULAR_EXPRESSION "Validation Error|VUID-")
    add_test(NAME fsr31_temporal COMMAND "${OPENFRAME_NODE}" "${probe_dir}/compare.mjs"
        "${OPENFRAME_FSR31_MODULES}" "$<TARGET_FILE:openframe_reference>"
        "$<TARGET_FILE:openframe_probe_host>" "${CMAKE_CURRENT_BINARY_DIR}/temporal.bin")
    foreach(test probe reference scd)
        add_test(NAME fsr31_${test}
            COMMAND "${OPENFRAME_NODE}" "${CMAKE_CURRENT_SOURCE_DIR}/${test}.mjs"
                    "${OPENFRAME_FSR31_MODULES}" "$<TARGET_FILE:openframe_reference>"
                    "${CMAKE_CURRENT_BINARY_DIR}/trace")
    endforeach()
endif()
