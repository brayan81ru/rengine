cmake_minimum_required(VERSION 3.28)

option(REALITY_BUILD_COOKER "Build the offline AssetCooker tool" ON)
option(REALITY_SHIPPING "Shipping build: development-only features are disabled" OFF)
option(REALITY_BUILD_TESTS "Build the unit tests (ignored in Shipping)" ON)

# Must precede project(): the vcpkg toolchain installs the manifest features there.
if(REALITY_BUILD_COOKER)
    list(APPEND VCPKG_MANIFEST_FEATURES "cooker")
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

add_subdirectory(third_party)

# Ordered from the lowest layer to the highest. Allowed dependencies: cmake/RealityLayers.cmake.
add_subdirectory(Source/RealityCore)
add_subdirectory(Source/RealityRHI)
add_subdirectory(Source/RealityRenderCore)
add_subdirectory(Source/RealityRenderer)
add_subdirectory(Source/RealityPhysics)
add_subdirectory(Source/RealityAudio)
add_subdirectory(Source/RealityAI)
add_subdirectory(Source/RealityScripting)
add_subdirectory(Source/RealityEngine)

# Always: the shader cooker builds the shaders. The asset cooker only with REALITY_BUILD_COOKER.
add_subdirectory(Tools/AssetCooker)

add_subdirectory(Shaders)

# Applications are above every module and no module depends on them.
add_subdirectory(Apps/Sandbox)

enable_testing()
add_subdirectory(Tests)

# Deferred to the end of the configuration, once every target has its final links.
cmake_language(DEFER CALL reality_write_link_graph "${PROJECT_BINARY_DIR}/RealityLinkGraph.cmake")
