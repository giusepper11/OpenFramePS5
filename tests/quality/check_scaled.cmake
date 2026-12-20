cmake_minimum_required(VERSION 3.21)
set(dir "${CMAKE_CURRENT_BINARY_DIR}/scaled_crops")
file(MAKE_DIRECTORY "${dir}")

execute_process(COMMAND "${RUNNER}" OUTPUT_VARIABLE plain COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${RUNNER}" --crops "${dir}"
    OUTPUT_VARIABLE exported COMMAND_ERROR_IS_FATAL ANY)
if(NOT plain STREQUAL exported)
    message(FATAL_ERROR "Scaled scores changed during export")
endif()
file(GLOB crops "${dir}/*.ppm")
list(LENGTH crops count)
if(NOT count EQUAL 36)
    message(FATAL_ERROR "Expected nine aligned crops per orientation and extent")
endif()

execute_process(COMMAND "${RUNNER}" --diagnose-inheritance
    OUTPUT_VARIABLE report COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${RUNNER}" --diagnose-inheritance --crops "${dir}"
    OUTPUT_VARIABLE repeated COMMAND_ERROR_IS_FATAL ANY)
string(REGEX REPLACE "diag [^\n]*\n" "" baseline "${report}")
if(NOT report STREQUAL repeated OR NOT baseline STREQUAL plain OR plain MATCHES "diag ")
    message(FATAL_ERROR "Inheritance diagnostics changed scores or depended on export")
endif()
foreach(expected IN ITEMS
    "64x48 native target=5 inherited=4 vs_original=+8306 vs_veto=+8306"
    "127x73 native worst target=7 block=72,56 delta=+2886 crop=64,48"
    "127x73 mirror worst target=10 block=0,48 delta=+9616 crop=0,40"
    "320x180 native worst target=7 block=312,120 delta=+10468 crop=296,112"
    "320x180 mirror worst target=7 block=0,120 delta=+10468 crop=0,112"
    "class=mixed inherited=1 layer=background pixels=24 corrected="
    "action=inherit layer=background fallback->local pixels=24 delta=+2886"
    "action=inherit layer=background global->local pixels=64 delta=+10468")
    string(FIND "${report}" "${expected}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "Missing diagnostic evidence: ${expected}")
    endif()
endforeach()

execute_process(COMMAND "${RUNNER}" --diagnose-shared-motion
    OUTPUT_VARIABLE shared COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${RUNNER}" --diagnose-shared-motion --crops "${dir}"
    OUTPUT_VARIABLE second COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${RUNNER}" --diagnose-shared-motion --diagnose-inheritance
    OUTPUT_VARIABLE both COMMAND_ERROR_IS_FATAL ANY)
string(REGEX REPLACE "shared [^\n]*\n" "" stripped "${shared}")
string(REGEX REPLACE "shared [^\n]*\n" "" inherited "${both}")
if(NOT shared STREQUAL second OR NOT stripped STREQUAL plain OR NOT inherited STREQUAL report)
    message(FATAL_ERROR "Shared replay changed scores, crops or inheritance diagnostics")
endif()
foreach(expected IN ITEMS
    "shared 64x48 native target=5 total=full pixels=3072 shared=152688 replay=184218"
    "shared 127x73 native target=7 group=64,48 block=72,56"
    "shared 127x73 mirror target=10 group=0,48 block=0,48"
    "shared 320x180 native target=7 group=304,112 block=312,120"
    "shared 320x180 mirror target=7 group=0,112 block=0,120"
    "shared_routes=0/64/0/0 replay_routes=0/0/64/0")
    string(FIND "${shared}" "${expected}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR "Missing replay evidence ${expected}")
    endif()
endforeach()

execute_process(COMMAND "${RUNNER}" --compare-policies
    OUTPUT_VARIABLE policies COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${RUNNER}" --compare-policies --crops "${dir}"
    OUTPUT_VARIABLE again COMMAND_ERROR_IS_FATAL ANY)
string(REGEX REPLACE "policy [^\n]*\n" "" base "${policies}")
if(NOT policies STREQUAL again OR NOT base STREQUAL plain OR
   NOT policies MATCHES "policy 64x48 native target=5 scope=frame method=A layer=full sae=144382" OR
   NOT policies MATCHES "scope=block method=C layer=background sae=3892 routes=0/0/64/0 scale=full [^\n]*block=0,120" OR
   NOT policies MATCHES "scope=frame method=C layer=background [^\n]*scale=reduced [^\n]*support=1624 [^\n]*vs_full=")
    message(FATAL_ERROR "Policy comparison changed controls or crop evidence")
endif()

function(expect_failure diagnostic)
    execute_process(COMMAND "${RUNNER}" ${ARGN} OUTPUT_VARIABLE output
        RESULT_VARIABLE status ERROR_VARIABLE error)
    if(diagnostic STREQUAL "usage" AND NOT output STREQUAL "")
        message(FATAL_ERROR "Invalid options emitted scores")
    endif()
    if(status STREQUAL "0" OR NOT error MATCHES "${diagnostic}")
        message(FATAL_ERROR "Unexpected result for ${ARGN} (${status}) ${error}")
    endif()
endfunction()
expect_failure("usage" --bad)
expect_failure("usage" --compare-policies --bad)
expect_failure("usage" --compare-policies --compare-policies)
expect_failure("usage" --diagnose-shared-motion --bad)
expect_failure("usage" --diagnose-shared-motion --diagnose-shared-motion)
expect_failure("usage" --diagnose-inheritance --bad)
expect_failure("usage" --diagnose-inheritance --diagnose-inheritance)
expect_failure("usage" --crops)
expect_failure("usage" --720p --720p)
file(WRITE "${dir}/file" "not a directory")
expect_failure("file/127x73-native-reference.ppm" --crops "${dir}/file")

expect_failure("usage" --stress-half-global --bad)
expect_failure("usage" --stress-half-global --stress-half-global)
expect_failure("usage" --stress-half-global --crops "${dir}")
execute_process(COMMAND "${RUNNER}" --stress-half-global
    OUTPUT_VARIABLE stress COMMAND_ERROR_IS_FATAL ANY)
execute_process(COMMAND "${RUNNER}" --stress-half-global
    OUTPUT_VARIABLE repeat_stress COMMAND_ERROR_IS_FATAL ANY)
string(REGEX MATCHALL "stress [0-9]+x[0-9]+ case=[0-9]+ " pairs "${stress}")
list(LENGTH pairs count)
if(NOT stress STREQUAL repeat_stress OR NOT count EQUAL 32 OR plain MATCHES "stress ")
    message(FATAL_ERROR "Expected 32 reproducible, opt-in global stress pairs")
endif()
foreach(extent IN ITEMS 127x73 320x180)
    foreach(id RANGE 1 16)
        if(NOT "stress ${extent} case=${id} " IN_LIST pairs)
            message(FATAL_ERROR "Missing stress case ${extent} #${id}")
        endif()
    endforeach()
    if(NOT stress MATCHES "stress ${extent} worst case=[0-9]+ delta=")
        message(FATAL_ERROR "Missing worst stress case for ${extent}")
    endif()
endforeach()

expect_failure("usage" --compare-sparse-global --bad)
expect_failure("usage" --compare-sparse-global --compare-sparse-global)
expect_failure("usage" --compare-sparse-global --stress-half-global)
expect_failure("usage" --compare-policies --compare-sparse-global)
expect_failure("usage" --compare-sparse-global --crops "${dir}")
