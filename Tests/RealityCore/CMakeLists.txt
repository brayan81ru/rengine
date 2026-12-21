reality_add_test(RealityCore
    AabbTest.cpp
    AllocationCounter.cpp
    AssertTest.cpp
    BuildConfigTest.cpp
    CVarIniFileTest.cpp
    CVarCallbackTest.cpp
    CVarTest.cpp
    CVarTextTest.cpp
    CVarThreadingTest.cpp
    FileSystemTest.cpp
    FrameAllocatorTest.cpp
    FrustumTest.cpp
    IniDocumentTest.cpp
    LinearAllocatorTest.cpp
    LogCategoryCVarsTest.cpp
    LogTest.cpp
    MemoryLogSink.cpp
    PathsTest.cpp
    PlatformPathsTest.cpp
    PoolAllocatorTest.cpp
    ScalabilityControllerTest.cpp
    ScopedAssertRecorder.cpp
    ScopedLogSink.cpp
    ScopedTempDirectory.cpp
    StackAllocatorTest.cpp
    TaskFunctionTest.cpp
    ThreadPoolStressTest.cpp
    ThreadPoolTest.cpp
    WorldOriginTest.cpp
    WorldTransformTest.cpp
)

# The .ini files shipped with the engine are tested too.
target_compile_definitions(RealityCoreTests PRIVATE REALITY_CONFIG_DIR="${PROJECT_SOURCE_DIR}/Config")

if(WIN32)
    target_sources(RealityCoreTests PRIVATE FileSystemWindowsTest.cpp)
endif()
