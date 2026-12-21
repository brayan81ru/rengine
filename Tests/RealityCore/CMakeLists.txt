reality_add_test(RealityCore
    AllocationCounter.cpp
    AssertTest.cpp
    BuildConfigTest.cpp
    FileSystemTest.cpp
    LogTest.cpp
    MemoryLogSink.cpp
    PathsTest.cpp
    PlatformPathsTest.cpp
    ScopedLogSink.cpp
    ScopedTempDirectory.cpp
)

if(WIN32)
    target_sources(RealityCoreTests PRIVATE FileSystemWindowsTest.cpp)
endif()
