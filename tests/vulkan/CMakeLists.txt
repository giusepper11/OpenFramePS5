find_package(Vulkan REQUIRED)
if(NOT Vulkan_GLSLANG_VALIDATOR_EXECUTABLE)
    message(FATAL_ERROR "Vulkan parity tests require glslangValidator")
endif()

function(build_parity_shader shader source definition)
    set(source "${CMAKE_CURRENT_SOURCE_DIR}/${source}")
    add_custom_command(OUTPUT "${shader}"
        COMMAND "${Vulkan_GLSLANG_VALIDATOR_EXECUTABLE}" -V --target-env vulkan1.0
            "-D${definition}" "${source}" -o "${shader}"
        DEPENDS "${source}"
        VERBATIM)
endfunction()

set(shaders)
set(kernel_index 0)
foreach(kernel IN ITEMS copy blend subpixel)
    set(shader "${CMAKE_CURRENT_BINARY_DIR}/${kernel}.spv")
    build_parity_shader("${shader}" kernels.comp "KERNEL=${kernel_index}")
    list(APPEND shaders "${shader}")
    math(EXPR kernel_index "${kernel_index} + 1")
endforeach()
set(motion_shaders)
set(pass_index 0)
foreach(pass IN ITEMS block_search global_score global_reduce)
    set(shader "${CMAKE_CURRENT_BINARY_DIR}/${pass}.spv")
    build_parity_shader("${shader}" motion.comp "PASS=${pass_index}")
    list(APPEND motion_shaders "${shader}")
    math(EXPR pass_index "${pass_index} + 1")
endforeach()
add_custom_target(vulkan_test_shaders DEPENDS ${shaders} ${motion_shaders})

add_executable(openframe_vulkan_parity parity.c compute.c motion.c)
target_link_libraries(openframe_vulkan_parity PRIVATE quality_support Vulkan::Vulkan)
target_include_directories(openframe_vulkan_parity PRIVATE ../quality)
add_dependencies(openframe_vulkan_parity vulkan_test_shaders)

add_test(NAME vulkan_parity COMMAND openframe_vulkan_parity --validate ${shaders})
add_test(NAME vulkan_mismatch COMMAND "${CMAKE_COMMAND}"
    "-DPARITY=$<TARGET_FILE:openframe_vulkan_parity>" "-DSHADERS=${shaders}"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_mismatch.cmake")
add_test(NAME vulkan_motion_parity COMMAND openframe_vulkan_parity --motion --validate ${motion_shaders})
add_test(NAME vulkan_motion_mismatch COMMAND "${CMAKE_COMMAND}"
    "-DPARITY=$<TARGET_FILE:openframe_vulkan_parity>" "-DSHADERS=${motion_shaders}" -DMOTION=ON
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_mismatch.cmake")
set_tests_properties(vulkan_parity vulkan_mismatch vulkan_motion_parity vulkan_motion_mismatch
    PROPERTIES TIMEOUT 120)
