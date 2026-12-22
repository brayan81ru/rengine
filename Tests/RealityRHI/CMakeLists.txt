# Some tests count the allocations of GLFW, so they use it directly.
find_package(glfw3 CONFIG REQUIRED)

# The private headers of the device use Vulkan types.
find_package(VulkanHeaders CONFIG REQUIRED)

reality_add_test(RealityRHI
    Bindless/BindlessIndexAllocatorTest.cpp
    Device/DeviceConfigTest.cpp
    Device/DeviceFeatureSetTest.cpp
    Device/DeviceMessageSinkTest.cpp
    Device/GpuSelectorTest.cpp
    Device/PipelineCacheFileFormatTest.cpp
    Device/QueueFamilySelectionTest.cpp
    Device/VulkanFeaturesTest.cpp
    Platform/ClipboardTest.cpp
    Platform/GlfwCursorTest.cpp
    Platform/GlfwInputMappingTest.cpp
    Platform/GlfwInputSourceTest.cpp
    Platform/CountingGlfwAllocator.cpp
    Platform/NativeWindowTest.cpp
    Platform/WindowLeakTest.cpp
    Platform/WindowTest.cpp
    Resources/SamplerCacheTest.cpp
    Resources/TextureSubresourceLayoutTest.cpp
    Swapchain/SurfaceFormatTest.cpp
    Swapchain/SwapchainPlanTest.cpp
    Swapchain/SwapchainRebuildTrackerTest.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/MemoryLogSink.cpp
    ../RealityCore/ScopedAssertRecorder.cpp
    ../RealityCore/ScopedLogSink.cpp
)
target_link_libraries(RealityRHITests PRIVATE glfw)
# The GLFW input source is only reachable through private headers.
target_include_directories(RealityRHITests PRIVATE "${PROJECT_SOURCE_DIR}/Source/RealityRHI/Private")
target_compile_definitions(RealityRHITests PRIVATE GLFW_INCLUDE_NONE)

if(WIN32)
    target_sources(RealityRHITests PRIVATE Platform/Windows/NativeWindowResourceTest.cpp)
    target_link_libraries(RealityRHITests PRIVATE user32)
endif()

# Tests that need a GPU, apart: they are skipped on machines without a usable one, such as CI.
add_executable(RealityRHIGpuTests
    Gpu/GpuTestMain.cpp
    Gpu/BindlessTablesGpuTest.cpp
    Gpu/DeviceGpuTest.cpp
    Gpu/FramesInFlightGpuTest.cpp
    Gpu/ResourceUploadGpuTest.cpp
    Gpu/SamplerCacheGpuTest.cpp
    Gpu/SwapchainGpuTest.cpp
)
target_compile_features(RealityRHIGpuTests PRIVATE cxx_std_20)
reality_target_defaults(RealityRHIGpuTests)
target_link_libraries(RealityRHIGpuTests PRIVATE RealityRHI RealityShaderLayouts doctest::doctest glfw)
# The swapchain test reaches the native window to minimize and hide it.
target_include_directories(RealityRHIGpuTests PRIVATE "${PROJECT_SOURCE_DIR}/Source/RealityRHI/Private")
target_compile_definitions(RealityRHIGpuTests PRIVATE GLFW_INCLUDE_NONE)
# The shaders that the tests load.
add_dependencies(RealityRHIGpuTests RealityShaders)
target_compile_definitions(RealityRHIGpuTests PRIVATE REALITY_SHADER_OUTPUT_DIR="${REALITY_SHADER_OUTPUT_DIR}")
add_test(NAME RealityRHI.Gpu COMMAND RealityRHIGpuTests)
set_tests_properties(RealityRHI.Gpu PROPERTIES SKIP_RETURN_CODE 77)

foreach(target IN ITEMS RealityRHITests RealityRHIGpuTests)
    target_link_libraries(${target} PRIVATE Vulkan::Headers)
    target_compile_definitions(${target} PRIVATE VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1)
    if(WIN32)
        target_compile_definitions(${target} PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
endforeach()
