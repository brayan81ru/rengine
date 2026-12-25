find_package(glfw3 CONFIG REQUIRED)
# Imported targets are local to the directory that finds them.
find_package(VulkanHeaders CONFIG REQUIRED)

add_library(RealityRHI STATIC
    Private/Bindless/BindlessIndexAllocator.cpp
    Private/Bindless/BindlessTables.cpp
    Private/Device/AsciiText.cpp
    Private/Device/Device.cpp
    Private/Device/DeviceConfig.cpp
    Private/Device/DeviceFeature.cpp
    Private/Device/DeviceFeatureSet.cpp
    Private/Device/DeviceImpl.cpp
    Private/Device/DeviceMessageSink.cpp
    Private/Device/GpuProfile.cpp
    Private/Device/GpuSelector.cpp
    Private/Device/PipelineCacheCapture.cpp
    Private/Device/PipelineCacheFile.cpp
    Private/Device/PipelineCacheFileFormat.cpp
    Private/Device/PipelineCreationBan.cpp
    Private/Device/PipelineCreationHooks.cpp
    Private/Device/PipelineCreationMonitor.cpp
    Private/Device/QueueFamilySelection.cpp
    Private/Device/VulkanFeatures.cpp
    Private/Device/VulkanInstance.cpp
    Private/Platform/Glfw/GlfwClipboard.cpp
    Private/Platform/Glfw/GlfwCursor.cpp
    Private/Platform/Glfw/GlfwInputMapping.cpp
    Private/Platform/Glfw/GlfwInputSource.cpp
    Private/Platform/Glfw/GlfwVulkan.cpp
    Private/Platform/Glfw/MonitorSelection.cpp
    Private/Platform/Glfw/Window.cpp
    Private/Platform/Glfw/WindowImpl.cpp
    Private/Platform/Glfw/WindowSystem.cpp
    Private/Platform/Glfw/WindowSystemImpl.cpp
    Private/RayTracing/AccelStructBarriers.cpp
    Private/RayTracing/BlasPool.cpp
    Private/RayTracing/CompactedAccelStruct.cpp
    Private/RayTracing/CompactedSizeQuery.cpp
    Private/RayTracing/RayTracingSupport.cpp
    Private/RayTracing/Tlas.cpp
    Private/Resources/BufferReadback.cpp
    Private/Resources/FullBarrier.cpp
    Private/Resources/HeapSupport.cpp
    Private/Resources/HostReadBarrier.cpp
    Private/Resources/ReadbackTracker.cpp
    Private/Resources/ResourceUploader.cpp
    Private/Resources/SamplerCache.cpp
    Private/Resources/TextureReadback.cpp
    Private/Resources/TextureSubresourceLayout.cpp
    Private/RhiLogCategories.cpp
    Private/Swapchain/AcquireSemaphorePool.cpp
    Private/Swapchain/FramesInFlight.cpp
    Private/Swapchain/SurfaceFormat.cpp
    Private/Swapchain/SurfaceSupport.cpp
    Private/Swapchain/Swapchain.cpp
    Private/Swapchain/SwapchainImpl.cpp
    Private/Swapchain/SwapchainPlan.cpp
    Private/Swapchain/SwapchainRebuildTracker.cpp
    Private/Swapchain/VulkanSwapchain.cpp
)

# Only the headers that the editor extended and those of ray tracing, so that CMake can check that each one compiles on
# its own. Not part of the default build:
#   cmake --build --preset <preset> --target RealityRHI_verify_interface_header_sets
target_sources(RealityRHI
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
        Public/RealityRHI/Platform/Window.h
        Public/RealityRHI/Platform/WindowSystem.h
        Public/RealityRHI/RayTracing/BlasDesc.h
        Public/RealityRHI/RayTracing/BlasId.h
        Public/RealityRHI/RayTracing/BlasPool.h
        Public/RealityRHI/RayTracing/BlasPoolStats.h
        Public/RealityRHI/RayTracing/RayTracingSupport.h
        Public/RealityRHI/RayTracing/Tlas.h
)
set_target_properties(RealityRHI PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

target_include_directories(RealityRHI
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityRHI PUBLIC cxx_std_20)
# GLFW is an implementation detail: no public header exposes it.
target_link_libraries(RealityRHI PRIVATE glfw)
# Vulkan is used through NVRHI and Vulkan-Headers: GLFW must not include any graphics API header.
target_compile_definitions(RealityRHI PRIVATE GLFW_INCLUDE_NONE)
# NVRHI backend first: it needs the common code of nvrhi, and single pass linkers care. Nothing links
# the Vulkan loader, which is opened at run time.
target_link_libraries(RealityRHI
    PRIVATE nvrhi_vk
    PUBLIC nvrhi
    PRIVATE Vulkan::Headers ${CMAKE_DL_LIBS}
)
# The table of Vulkan functions shared with NVRHI.
target_compile_definitions(RealityRHI PRIVATE VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1)
if(WIN32)
    target_compile_definitions(RealityRHI PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
reality_target_defaults(RealityRHI)

reality_link_layers(RealityRHI)
