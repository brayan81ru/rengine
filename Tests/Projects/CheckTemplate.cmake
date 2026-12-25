# cmake -DCOOKER=<AssetCooker> -DTEMPLATE=<folder> -DLIBRARY=<folder> -DPLATFORM=<name> -P CheckTemplate.cmake
# A template cooks without errors nor warnings and has its startup scene. Nothing is written in the template.
cmake_minimum_required(VERSION 3.28)

file(REMOVE_RECURSE "${LIBRARY}")
execute_process(
    COMMAND "${COOKER}" --project "${TEMPLATE}" --library "${LIBRARY}" --platform ${PLATFORM}
    RESULT_VARIABLE result
    OUTPUT_VARIABLE output
    ERROR_VARIABLE errors
)
if(NOT result EQUAL 0 OR "${output}${errors}" MATCHES "warning: ")
    message(FATAL_ERROR "The template does not cook cleanly (${result}):\n${output}${errors}")
endif()

file(STRINGS "${TEMPLATE}/ProjectSettings/Engine.ini" line REGEX "^sys\\.Project\\.StartupScene *=")
string(REGEX REPLACE "^[^=]*= *" "" scene "${line}")
file(READ "${LIBRARY}/Index/Platform-${PLATFORM}.json" index)
string(FIND "${index}" "\"${scene}\"" found)
if(scene STREQUAL "" OR found EQUAL -1)
    message(FATAL_ERROR "The startup scene \"${scene}\" of the template is not cooked")
endif()
