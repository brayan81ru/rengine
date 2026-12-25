# The render graph on the CPU: no device needed.
reality_add_test(RealityRenderCore
    GeneratedShaderSourceTest.cpp
    HlslCompilerTest.cpp
    HlslFileScannerTest.cpp
    PipelineCompileQueueTest.cpp
    PipelineKeyTest.cpp
    RdgAccelStructTest.cpp
    RdgAccessRulesTest.cpp
    RdgAllocationTest.cpp
    RdgCullingTest.cpp
    RdgDeclarationTest.cpp
    RdgDependencyTest.cpp
    RdgMergeTest.cpp
    RdgTransitionTest.cpp
    RenderThreadTest.cpp
    ShaderKeyTest.cpp
    ShaderLayoutCheckTest.cpp
    SpirvReflectorTest.cpp
    TransientAllocatorTest.cpp
    TransientPlacerTest.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/AllocationCounter.cpp
    ../RealityCore/ScopedAssertRecorder.cpp
    ../RealityCore/ScopedTempDirectory.cpp
)

# The transient allocator and the reflection are only reachable through private headers.
target_include_directories(RealityRenderCoreTests PRIVATE "${PROJECT_SOURCE_DIR}/Source/RealityRenderCore/Private")

# The shaders that the tests of the shader library read.
add_dependencies(RealityRenderCoreTests RealityShaders)
target_compile_definitions(RealityRenderCoreTests PRIVATE REALITY_SHADER_OUTPUT_DIR="${REALITY_SHADER_OUTPUT_DIR}")

# The GPU test of the pipeline cache reads what the driver says, through the table of functions of the device.
find_package(VulkanHeaders CONFIG REQUIRED)

# Tests that need a GPU, apart: they are skipped on machines without a usable one, such as CI.
add_executable(RealityRenderCoreGpuTests
    ../RealityRHI/Gpu/GpuTestMain.cpp
    Gpu/BindingSetCacheGpuTest.cpp
    Gpu/MeshletPipelineGpuTest.cpp
    Gpu/PipelineBackgroundGpuTest.cpp
    Gpu/PipelineLibraryGpuTest.cpp
    Gpu/RdgAccelStructGpuTest.cpp
    Gpu/RdgExecutorGpuTest.cpp
    Gpu/RdgMergeGpuTest.cpp
    Gpu/RdgReadOnlyDepthGpuTest.cpp
    Gpu/TransientAliasingGpuTest.cpp
    ../RealityCore/ScopedTempDirectory.cpp
)
target_compile_features(RealityRenderCoreGpuTests PRIVATE cxx_std_20)
reality_target_defaults(RealityRenderCoreGpuTests)
target_link_libraries(RealityRenderCoreGpuTests PRIVATE RealityRenderCore RealityShaderLayouts doctest::doctest
    Vulkan::Headers)
target_compile_definitions(RealityRenderCoreGpuTests PRIVATE VULKAN_HPP_DISPATCH_LOADER_DYNAMIC=1)
if(WIN32)
    target_compile_definitions(RealityRenderCoreGpuTests PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_dependencies(RealityRenderCoreGpuTests RealityShaders)
target_compile_definitions(RealityRenderCoreGpuTests PRIVATE REALITY_SHADER_OUTPUT_DIR="${REALITY_SHADER_OUTPUT_DIR}")
add_test(NAME RealityRenderCore.Gpu COMMAND RealityRenderCoreGpuTests)
set_tests_properties(RealityRenderCore.Gpu PROPERTIES SKIP_RETURN_CODE 77)
