reality_add_test(RealityCore
    AabbTest.cpp
    AllocationCounter.cpp
    AssertTest.cpp
    BuildConfigTest.cpp
    FileSystemTest.cpp
    FrameAllocatorTest.cpp
    FrustumTest.cpp
    LinearAllocatorTest.cpp
    LogTest.cpp
    MemoryLogSink.cpp
    PathsTest.cpp
    PlatformPathsTest.cpp
    PoolAllocatorTest.cpp
    ScopedAssertRecorder.cpp
    ScopedLogSink.cpp
    ScopedTempDirectory.cpp
    StackAllocatorTest.cpp
    WorldOriginTest.cpp
    WorldTransformTest.cpp
)

if(WIN32)
    target_sources(RealityCoreTests PRIVATE FileSystemWindowsTest.cpp)
endif()
