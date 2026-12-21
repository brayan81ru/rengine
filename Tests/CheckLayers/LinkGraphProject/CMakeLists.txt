# Configured by RunLinkGraph.cmake: checks that a forbidden link reached through a
# third-party target is exported and rejected. Nothing is compiled.
cmake_minimum_required(VERSION 3.28)
project(LinkGraphProject LANGUAGES NONE)

include("${REALITY_CMAKE_DIR}/RealityLayers.cmake")
include("${REALITY_CMAKE_DIR}/RealityLinkGraph.cmake")

add_library(assimp INTERFACE)
add_library(Wrapper INTERFACE)
target_link_libraries(Wrapper INTERFACE assimp)

add_library(RealityCore INTERFACE)
add_library(RealityPhysics INTERFACE)
target_link_libraries(RealityPhysics INTERFACE RealityCore Wrapper)

reality_write_link_graph("${CMAKE_BINARY_DIR}/links.cmake")
