cmake_minimum_required(VERSION 3.21)
get_filename_component(root "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
string(RANDOM LENGTH 12 ALPHABET 0123456789abcdef run_id)
set(work "${root}/build/distribution/${run_id}")

function(run)
    execute_process(COMMAND ${ARGV} COMMAND_ECHO STDOUT COMMAND_ERROR_IS_FATAL ANY)
endfunction()

function(same_file source copy)
    run("${CMAKE_COMMAND}" -E compare_files "${source}" "${copy}")
endfunction()

# Keep the inventory independent of the install rules so added and missing
# files both fail. The native diagnostic has its own local packaging checks.
function(verify prefix)
    file(GLOB_RECURSE paths LIST_DIRECTORIES FALSE RELATIVE "${prefix}" "${prefix}/*")
    set(expected
        "include/openframe/display.h"
        "include/openframe/fsr31.h"
        "include/openframe/openframe.h"
        "include/openframe/generation.h"
        "include/openframe/generation_vulkan.h"
        "include/openframe/interpolation.h"
        "include/openframe/pacing.h"
        "lib/cmake/OpenFrame/OpenFrameConfig-release.cmake"
        "lib/cmake/OpenFrame/OpenFrameConfig.cmake"
        "lib/${archive}"
        "share/OpenFrame/LICENSE"
        "share/OpenFrame/adapter.md"
        "share/OpenFrame/examples/adapter.c")
    list(SORT paths)
    list(SORT expected)
    if(NOT paths STREQUAL expected)
        message(FATAL_ERROR "Package file list mismatch. Expected [${expected}], found [${paths}]")
    endif()
    same_file("${root}/LICENSE" "${prefix}/share/OpenFrame/LICENSE")
    same_file("${root}/docs/adapter.md" "${prefix}/share/OpenFrame/adapter.md")
    same_file("${root}/examples/adapter.c" "${prefix}/share/OpenFrame/examples/adapter.c")
    foreach(header IN ITEMS display.h fsr31.h openframe.h generation.h generation_vulkan.h interpolation.h pacing.h)
        same_file("${root}/include/openframe/${header}" "${prefix}/include/openframe/${header}")
    endforeach()
endfunction()

function(package build prefix output)
    run("${CMAKE_COMMAND}" --install "${build}" --config Release --prefix "${prefix}")
    verify("${prefix}")
    file(GLOB_RECURSE files LIST_DIRECTORIES FALSE RELATIVE "${prefix}" "${prefix}/*")
    list(SORT files)
    execute_process(
        COMMAND "${CMAKE_COMMAND}" -E tar cf "${output}" --format=gnutar
                "--mtime=2026-01-01 00:00:00 UTC" ${files}
        WORKING_DIRECTORY "${prefix}" COMMAND_ERROR_IS_FATAL ANY)
endfunction()

if(NOT DEFINED sdk_build)
    set(sdk_build "${work}/sdk")
    run("${CMAKE_COMMAND}" -S "${root}" -B "${sdk_build}"
        -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF)
    run("${CMAKE_COMMAND}" --build "${sdk_build}" --config Release)
endif()

# Account for the MSVC archive filename and multi-config output directory.
if(CMAKE_HOST_WIN32 AND EXISTS "${sdk_build}/Release/openframe.lib")
    set(archive openframe.lib)
elseif(CMAKE_HOST_WIN32 AND EXISTS "${sdk_build}/openframe.lib")
    set(archive openframe.lib)
else()
    set(archive libopenframe.a)
endif()

set(output "${work}/OpenFrame-SDK.tar")
package("${sdk_build}" "${work}/stage" "${output}")
package("${sdk_build}" "${work}/stage-repeat" "${work}/repeat.tar")
same_file("${output}" "${work}/repeat.tar")

file(MAKE_DIRECTORY "${work}/relocated")
execute_process(COMMAND "${CMAKE_COMMAND}" -E tar xf "${output}"
    WORKING_DIRECTORY "${work}/relocated" COMMAND_ERROR_IS_FATAL ANY)
verify("${work}/relocated")

run("${CMAKE_COMMAND}" -S "${root}/tests/consumer" -B "${work}/consumer"
    -DCMAKE_BUILD_TYPE=Release "-DOpenFrame_DIR=${work}/relocated/lib/cmake/OpenFrame")
run("${CMAKE_COMMAND}" --build "${work}/consumer" --config Release)
run("${CMAKE_CTEST_COMMAND}" --test-dir "${work}/consumer" -C Release
    --no-tests=error --output-on-failure)
file(SHA256 "${output}" digest)
message(STATUS "Verified portable package ${output} (SHA-256 ${digest})")
