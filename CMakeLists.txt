cmake_minimum_required(VERSION 3.28)

project(RealityEngine VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Ordered from the lowest layer to the highest. Allowed dependencies: see CLAUDE.md.
add_subdirectory(Source/RealityCore)
add_subdirectory(Source/RealityRHI)
add_subdirectory(Source/RealityRenderCore)
add_subdirectory(Source/RealityRenderer)
add_subdirectory(Source/RealityPhysics)
add_subdirectory(Source/RealityAudio)
add_subdirectory(Source/RealityAI)
add_subdirectory(Source/RealityScripting)
add_subdirectory(Source/RealityEngine)
add_subdirectory(Tools/AssetCooker)
