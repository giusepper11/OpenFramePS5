cmake_minimum_required(VERSION 3.21)
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(work "${root}/build/check")

function(run)
    execute_process(COMMAND ${ARGV} COMMAND_ECHO STDOUT COMMAND_ERROR_IS_FATAL ANY)
endfunction()

function(build_and_test dir)
    run("${CMAKE_COMMAND}" --build "${dir}" --config Release)
    run("${CMAKE_CTEST_COMMAND}" --test-dir "${dir}" -C Release
        --no-tests=error --output-on-failure)
endfunction()

run("${CMAKE_COMMAND}" -S "${root}" -B "${work}/sdk"
    -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON)
build_and_test("${work}/sdk")
run("${CMAKE_COMMAND}" "-Dsdk_build=${work}/sdk" -P "${root}/cmake/distribution.cmake")
