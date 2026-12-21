# Runs one layer check case on a throwaway tree inside the build directory.
#   cmake -DCASE=<name> -DCHECK_SCRIPT=<path> -DWORK_DIR=<dir> -P RunCase.cmake
cmake_minimum_required(VERSION 3.28)

set(root "${WORK_DIR}/${CASE}")
file(REMOVE_RECURSE "${root}")

function(source path content)
    file(WRITE "${root}/${path}" "${content}\n")
endfunction()

function(links module)
    file(APPEND "${root}/links.cmake" "set(REALITY_LINKS_${module} [==[${ARGN}]==])\n")
    set(has_links TRUE PARENT_SCOPE)
endfunction()

# A valid header in every case, so that a passing tree is never empty.
source(Source/RealityCore/Public/RealityCore/Core.h "#pragma once")

set(expected "") # Empty: the check must pass.
set(has_links FALSE)
set(extra_args "")
include("${CMAKE_CURRENT_LIST_DIR}/Cases.cmake")
if(NOT case_found)
    message(FATAL_ERROR "Unknown case: ${CASE}")
endif()

if(has_links)
    list(APPEND extra_args "-DREALITY_LINK_GRAPH=${root}/links.cmake")
endif()
execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DREALITY_ROOT=${root}" ${extra_args} -P "${CHECK_SCRIPT}"
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE output
)
# CMake wraps long error messages, so compare with collapsed whitespace.
string(REGEX REPLACE "[ \n]+" " " flat "${output}")

if(expected STREQUAL "")
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "The check should have passed:\n${output}")
    endif()
else()
    if(result EQUAL 0)
        message(FATAL_ERROR "The check should have failed:\n${output}")
    endif()
    foreach(message_part IN LISTS expected)
        string(FIND "${flat}" "${message_part}" position)
        if(position EQUAL -1)
            message(FATAL_ERROR "Missing \"${message_part}\" in:\n${output}")
        endif()
    endforeach()
endif()
file(REMOVE_RECURSE "${root}")
