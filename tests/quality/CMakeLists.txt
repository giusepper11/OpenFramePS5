add_library(quality_support STATIC fixtures.c methods.c metrics.c local.c robust.c hybrid.c)
target_link_libraries(quality_support PUBLIC OpenFrame::openframe)
target_compile_features(quality_support PUBLIC c_std_99)

add_executable(quality_tests test_quality.c)
target_link_libraries(quality_tests PRIVATE quality_support)
add_test(NAME quality_controls COMMAND quality_tests)

add_executable(quality_storage_tests test_storage.c)
target_link_libraries(quality_storage_tests PRIVATE quality_support)
add_test(NAME quality_storage COMMAND quality_storage_tests)

add_executable(quality_local_tests test_local.c)
target_link_libraries(quality_local_tests PRIVATE quality_support)
add_test(NAME quality_local COMMAND quality_local_tests)

add_executable(quality_adaptive_tests test_adaptive.c)
target_link_libraries(quality_adaptive_tests PRIVATE quality_support)
add_test(NAME quality_adaptive COMMAND quality_adaptive_tests)

foreach(test IN ITEMS stress robust hybrid)
    add_executable(quality_${test}_tests test_${test}.c)
    target_link_libraries(quality_${test}_tests PRIVATE quality_support)
    add_test(NAME quality_${test} COMMAND quality_${test}_tests)
endforeach()

add_executable(openframe_quality_lab main.c)
target_link_libraries(openframe_quality_lab PRIVATE quality_support)
set_target_properties(openframe_quality_lab PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_test(NAME quality_cli COMMAND "${CMAKE_COMMAND}"
    "-DLAB=$<TARGET_FILE:openframe_quality_lab>" -P "${CMAKE_CURRENT_SOURCE_DIR}/check_cli.cmake")

add_library(workload_model STATIC workload.c)
target_compile_features(workload_model PUBLIC c_std_99)

add_executable(openframe_workload workload_report.c)
target_link_libraries(openframe_workload PRIVATE workload_model)
set_target_properties(openframe_workload PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_test(NAME quality_workload_cli COMMAND "${CMAKE_COMMAND}"
    "-DREPORT=$<TARGET_FILE:openframe_workload>" -P "${CMAKE_CURRENT_SOURCE_DIR}/check_workload.cmake")

add_executable(quality_workload_tests test_workload.c)
target_link_libraries(quality_workload_tests PRIVATE workload_model)
add_test(NAME quality_workload COMMAND quality_workload_tests)

add_library(motion_quality STATIC motion_quality.c)
target_link_libraries(motion_quality PUBLIC quality_support)

add_executable(openframe_motion_quality motion_quality_cli.c)
target_link_libraries(openframe_motion_quality PRIVATE motion_quality)
set_target_properties(openframe_motion_quality PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")

add_executable(motion_quality_tests test_motion_quality.c)
target_link_libraries(motion_quality_tests PRIVATE motion_quality)
add_test(NAME motion_quality_controls COMMAND motion_quality_tests)

add_executable(motion_confidence_tests test_motion_confidence.c)
target_link_libraries(motion_confidence_tests PRIVATE motion_quality)
add_test(NAME motion_confidence_controls COMMAND motion_confidence_tests)

add_executable(verify_motion_panels verify_motion_panels.c)
target_link_libraries(verify_motion_panels PRIVATE motion_quality)
add_test(NAME motion_quality_cli COMMAND "${CMAKE_COMMAND}"
    "-DRUNNER=$<TARGET_FILE:openframe_motion_quality>"
    "-DVERIFY=$<TARGET_FILE:verify_motion_panels>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_motion_quality.cmake")

add_executable(progressive_tests scaled.c sparse.c progressive.c test_progressive.c)
target_link_libraries(progressive_tests PRIVATE motion_quality workload_model)
add_test(NAME scaled_progressive_controls COMMAND progressive_tests)

add_executable(sparse_tests scaled.c sparse.c test_sparse.c)
target_link_libraries(sparse_tests PRIVATE motion_quality)
add_test(NAME scaled_sparse_controls COMMAND sparse_tests)

add_executable(scaled_shared_tests scaled.c shared.c test_shared.c)
target_link_libraries(scaled_shared_tests PRIVATE motion_quality)
add_test(NAME scaled_motion_shared COMMAND scaled_shared_tests)

add_executable(openframe_scaled_motion scaled.c shared.c scaled_lab.c half_global.c sparse.c progressive.c)
target_link_libraries(openframe_scaled_motion PRIVATE motion_quality workload_model)
set_target_properties(openframe_scaled_motion PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}")
add_test(NAME scaled_motion_controls COMMAND openframe_scaled_motion)
add_test(NAME scaled_motion_cli COMMAND "${CMAKE_COMMAND}"
    "-DRUNNER=$<TARGET_FILE:openframe_scaled_motion>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_scaled.cmake")

add_test(NAME scaled_sparse_cli COMMAND "${CMAKE_COMMAND}"
    "-DRUNNER=$<TARGET_FILE:openframe_scaled_motion>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_sparse.cmake")

add_test(NAME scaled_progressive_cli COMMAND "${CMAKE_COMMAND}"
    "-DRUNNER=$<TARGET_FILE:openframe_scaled_motion>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_progressive.cmake")

add_test(NAME scaled_confidence_cli COMMAND "${CMAKE_COMMAND}"
    "-DRUNNER=$<TARGET_FILE:openframe_scaled_motion>"
    -P "${CMAKE_CURRENT_SOURCE_DIR}/check_confidence.cmake")
