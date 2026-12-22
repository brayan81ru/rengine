find_package(glfw3 CONFIG REQUIRED)

add_library(RealityRHI STATIC
    Private/Platform/Glfw/GlfwInputMapping.cpp
    Private/Platform/Glfw/GlfwInputSource.cpp
    Private/Platform/Glfw/MonitorSelection.cpp
    Private/Platform/Glfw/Window.cpp
    Private/Platform/Glfw/WindowImpl.cpp
    Private/Platform/Glfw/WindowSystem.cpp
    Private/Platform/Glfw/WindowSystemImpl.cpp
    Private/RhiLogCategories.cpp
)

target_include_directories(RealityRHI
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRHI PUBLIC cxx_std_20)
# GLFW is an implementation detail: no public header exposes it.
target_link_libraries(RealityRHI PRIVATE glfw)
# Vulkan is used through NVRHI and Vulkan-Headers: GLFW must not include any graphics API header.
target_compile_definitions(RealityRHI PRIVATE GLFW_INCLUDE_NONE)
reality_target_defaults(RealityRHI)

reality_link_layers(RealityRHI)
