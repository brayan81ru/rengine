# Exports the sample project with the Player package of this build and runs the game from another folder
# (docs/architecture/export.md). The package is made by the target PlayerPackage; without it, the test is skipped.
#
#   cmake -DCOOKER=<AssetCooker> -DPROJECT=<Projects/Sandbox> -DPACKAGE=<PlayerPackage> -DPLATFORM=<platform>
#         -DPROFILE=<name> -DDIRECTORY=<work folder> -P CheckExport.cmake

if(NOT EXISTS "${PACKAGE}/Player.ini")
    message("No Player package: skipped. Build the target PlayerPackage first.")
    return()
endif()
file(REMOVE_RECURSE "${DIRECTORY}")
file(MAKE_DIRECTORY "${DIRECTORY}/elsewhere")
execute_process(
    COMMAND "${COOKER}" --export --project "${PROJECT}" --profile "${PROFILE}" --library "${DIRECTORY}/Library"
        --player "${PACKAGE}" --output "${DIRECTORY}/${PLATFORM}"
    RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output)
message("${output}")
if(NOT result EQUAL 0 OR NOT output MATCHES "exported: ([^\r\n]+)")
    message(FATAL_ERROR "The export failed: ${result}")
endif()
file(TO_CMAKE_PATH "${CMAKE_MATCH_1}" executable)

file(GLOB_RECURSE files RELATIVE "${DIRECTORY}/${PLATFORM}" "${DIRECTORY}/${PLATFORM}/*")
foreach(file IN LISTS files)
    string(TOLOWER "${file}" name)
    if(name MATCHES "[.](rmeta|rimport|rcook|glb|obj|png|jpg|tga|tif|hdr|exr|ttf|otf|rmaterial|rmatinst|hlsl|hlsli|pdb|lib)$"
            OR name MATCHES "(tags|pipelines)[.]txt$|[.]cache$")
        message(FATAL_ERROR "The export has a file that must not be distributed: ${file}")
    endif()
endforeach()

execute_process(
    COMMAND "${executable}" --cvar sys.Player.ExitAfterFrames=60 --cvar sys.Player.RequireScene=true
    WORKING_DIRECTORY "${DIRECTORY}/elsewhere" RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE output
    TIMEOUT 300)
message("${output}")
if(result EQUAL 77)
    message("No window system or GPU: the exported game was not run")
elseif(NOT result EQUAL 0)
    message(FATAL_ERROR "The exported game failed: ${result}")
endif()
