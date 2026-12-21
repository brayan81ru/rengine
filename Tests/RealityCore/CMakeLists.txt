reality_add_test(RealityCore
    AllocationCounter.cpp
    AssertTest.cpp
    BuildConfigTest.cpp
    FileSystemTest.cpp
    FrameAllocatorTest.cpp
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
)

if(WIN32)
    target_sources(RealityCoreTests PRIVATE FileSystemWindowsTest.cpp)
endif()
