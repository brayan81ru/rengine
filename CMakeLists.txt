cmake_minimum_required(VERSION 3.28)

option(REALITY_BUILD_COOKER "Build the offline AssetCooker tool" ON)
option(REALITY_SHIPPING "Shipping build: development-only features are disabled" OFF)
option(REALITY_BUILD_TESTS "Build the unit tests (ignored in Shipping)" ON)
# The editor never ships: forced OFF with REALITY_SHIPPING, whatever the cache says.
include(CMakeDependentOption)
cmake_dependent_option(REALITY_BUILD_EDITOR "Build the editor modules and application" ON "NOT REALITY_SHIPPING" OFF)

# Must precede project(): the vcpkg toolchain installs the manifest features there.
if(REALITY_BUILD_COOKER)
    list(APPEND VCPKG_MANIFEST_FEATURES "cooker")
endif()
# RealityAssetMeta, which the cooker and the editor link.
if(REALITY_BUILD_COOKER OR REALITY_BUILD_EDITOR)
    list(APPEND VCPKG_MANIFEST_FEATURES "asset-metadata")
endif()
if(REALITY_BUILD_TESTS AND NOT REALITY_SHIPPING)
    list(APPEND VCPKG_MANIFEST_FEATURES "tests")
endif()

project(RealityEngine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(cmake/RealityLayers.cmake)
include(cmake/RealityLinkGraph.cmake)
include(cmake/RealityTargetDefaults.cmake)
include(cmake/CompileShaders.cmake)
include(cmake/RealityProject.cmake)
include(cmake/PlayerPackage.cmake)

add_subdirectory(third_party)

# Ordered from the lowest layer to the highest. Allowed dependencies: cmake/RealityLayers.cmake.
add_subdirectory(Source/RealityCore)
if(REALITY_BUILD_COOKER OR REALITY_BUILD_EDITOR)
    add_subdirectory(Source/RealityAssetMeta)
endif()
add_subdirectory(Source/RealityRHI)
add_subdirectory(Source/RealityRenderCore)
add_subdirectory(Source/RealityRenderer)
add_subdirectory(Source/RealityPhysics)
add_subdirectory(Source/RealityAudio)
add_subdirectory(Source/RealityAI)
add_subdirectory(Source/RealityScripting)
add_subdirectory(Source/RealityEngine)
if(REALITY_BUILD_EDITOR)
    add_subdirectory(Source/RealityEditorUI)
    add_subdirectory(Source/RealityEditor)
endif()

# Always: the shader cooker builds the shaders. The asset cooker only with REALITY_BUILD_COOKER.
add_subdirectory(Tools/AssetCooker)

add_subdirectory(Shaders)

# The sample project, cooked once for the applications that use it.
reality_cook_project(Sandbox "${PROJECT_SOURCE_DIR}/Projects/Sandbox")

# Applications are above every module and no module depends on them.
add_subdirectory(Apps/Sandbox)
add_subdirectory(Apps/Player)
if(REALITY_BUILD_EDITOR)
    add_subdirectory(Apps/Editor)
endif()

enable_testing()
add_subdirectory(Tests)

# Deferred to the end of the configuration, once every target has its final links.
cmake_language(DEFER CALL reality_write_link_graph "${PROJECT_BINARY_DIR}/RealityLinkGraph.cmake")
