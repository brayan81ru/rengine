# The render graph on the CPU: no device needed.
reality_add_test(RealityRenderCore
    RdgAccessRulesTest.cpp
    RdgAllocationTest.cpp
    RdgCullingTest.cpp
    RdgDeclarationTest.cpp
    RdgDependencyTest.cpp
    RdgMergeTest.cpp
    RdgTransitionTest.cpp
    TransientAllocatorTest.cpp
    TransientPlacerTest.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/AllocationCounter.cpp
    ../RealityCore/ScopedAssertRecorder.cpp
)

# The transient allocator is only reachable through private headers.
target_include_directories(RealityRenderCoreTests PRIVATE "${PROJECT_SOURCE_DIR}/Source/RealityRenderCore/Private")

# Tests that need a GPU, apart: they are skipped on machines without a usable one, such as CI.
add_executable(RealityRenderCoreGpuTests
    ../RealityRHI/Gpu/GpuTestMain.cpp
    Gpu/RdgExecutorGpuTest.cpp
    Gpu/RdgMergeGpuTest.cpp
    Gpu/TransientAliasingGpuTest.cpp
)
target_compile_features(RealityRenderCoreGpuTests PRIVATE cxx_std_20)
reality_target_defaults(RealityRenderCoreGpuTests)
target_link_libraries(RealityRenderCoreGpuTests PRIVATE RealityRenderCore doctest::doctest)
add_dependencies(RealityRenderCoreGpuTests RealityShaders)
target_compile_definitions(RealityRenderCoreGpuTests PRIVATE REALITY_SHADER_OUTPUT_DIR="${REALITY_SHADER_OUTPUT_DIR}")
add_test(NAME RealityRenderCore.Gpu COMMAND RealityRenderCoreGpuTests)
set_tests_properties(RealityRenderCore.Gpu PROPERTIES SKIP_RETURN_CODE 77)
