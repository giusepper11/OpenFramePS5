cmake_minimum_required(VERSION 3.21)
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(work "${root}/build/check")
set(prefix "${work}/install")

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
run("${CMAKE_COMMAND}" --install "${work}/sdk" --config Release --prefix "${prefix}")

# Compile a separate C++ project against the installed C library.
run("${CMAKE_COMMAND}" -S "${root}/tests/consumer" -B "${work}/consumer"
    -DCMAKE_BUILD_TYPE=Release "-DOpenFrame_DIR=${prefix}/lib/cmake/OpenFrame")
build_and_test("${work}/consumer")
