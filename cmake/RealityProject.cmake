# The projects of Projects/ that the build cooks. The cooker only runs at build time, also in Shipping: no
# application links it. Nothing is written in the source tree: the Library/ of each project is in the build directory.

# As AssetCooker names the platforms.
if(WIN32)
    set(REALITY_HOST_PLATFORM windows)
elseif(APPLE)
    set(REALITY_HOST_PLATFORM macos)
else()
    set(REALITY_HOST_PLATFORM linux)
endif()

# reality_cook_project(<name> <folder>): the target <name>Cook cooks the project of the folder for this platform, once
# for every application that uses it. It runs again when a source, Project.rproject, Assets.rcook, Pipelines.txt, the list of them or
# the cooker changes. Its global properties REALITY_PROJECT_<name>_COOKED and _INDEX say where. Without the cooker
# (REALITY_BUILD_COOKER=OFF) there is no target.
function(reality_cook_project name folder)
    if(NOT TARGET AssetCookerCli)
        return()
    endif()
    set(library "${PROJECT_BINARY_DIR}/Projects/${name}/Library")
    set(cooked "${library}/Cooked/Platform-${REALITY_HOST_PLATFORM}")
    set(index "${library}/Index/Platform-${REALITY_HOST_PLATFORM}.json")
    set(manifest "${cooked}/Assets.rmanifest")
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${folder}/Assets/*")
    file(GLOB policy CONFIGURE_DEPENDS "${folder}/ProjectSettings/Assets.rcook"
        "${folder}/ProjectSettings/Pipelines.txt")
    file(GLOB_RECURSE content CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/Content/*")
    list(APPEND sources "${folder}/Project.rproject" ${policy} ${content})
    # Only rewritten when the list changes, so that removing a source cooks again too.
    set(source_list "${PROJECT_BINARY_DIR}/Projects/${name}/Sources.txt")
    file(CONFIGURE OUTPUT "${source_list}" CONTENT "${sources}\n")
    add_custom_command(
        OUTPUT "${manifest}" "${index}"
        # The cooker leaves the files of previous runs.
        COMMAND "${CMAKE_COMMAND}" -E rm -rf "${cooked}"
        COMMAND AssetCookerCli --project "${folder}" --library "${library}" --platform ${REALITY_HOST_PLATFORM}
        DEPENDS ${sources} "${source_list}" AssetCookerCli EngineContent
        COMMENT "Cooking the project ${name}"
        VERBATIM
    )
    add_custom_target(${name}Cook DEPENDS "${manifest}" "${index}")
    set_property(GLOBAL PROPERTY REALITY_PROJECT_${name}_COOKED "${cooked}")
    set_property(GLOBAL PROPERTY REALITY_PROJECT_${name}_INDEX "${index}")
endfunction()
