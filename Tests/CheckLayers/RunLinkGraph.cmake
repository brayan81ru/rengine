# End-to-end case: real CMake targets -> exported link graph -> check.
cmake_minimum_required(VERSION 3.28)

set(root "${WORK_DIR}/link_graph")
file(REMOVE_RECURSE "${root}")
file(WRITE "${root}/tree/Source/RealityCore/Core.h" "#pragma once\n")

set(configure "${CMAKE_COMMAND}" -S "${CMAKE_CURRENT_LIST_DIR}/LinkGraphProject"
    -B "${root}/build" -G "${GENERATOR}" "-DREALITY_CMAKE_DIR=${REALITY_CMAKE_DIR}")
if(GENERATOR_PLATFORM)
    list(APPEND configure -A "${GENERATOR_PLATFORM}")
endif()
if(MAKE_PROGRAM)
    list(APPEND configure "-DCMAKE_MAKE_PROGRAM=${MAKE_PROGRAM}")
endif()
execute_process(COMMAND ${configure} RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Could not configure the fixture project:\n${output}")
endif()

execute_process(
    COMMAND "${CMAKE_COMMAND}" "-DREALITY_ROOT=${root}/tree"
        "-DREALITY_LINK_GRAPH=${root}/build/links.cmake" -P "${REALITY_CMAKE_DIR}/CheckLayers.cmake"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output
)
string(REGEX REPLACE "[ \n]+" " " flat "${output}")
if(result EQUAL 0 OR NOT flat MATCHES "RealityPhysics must not link assimp")
    message(FATAL_ERROR "The transitive assimp link was not rejected:\n${output}")
endif()
file(REMOVE_RECURSE "${root}")
