reality_add_test(RealityCore
    AabbTest.cpp
    AllocationCounter.cpp
    ArchiveCorruptionTest.cpp
    ArchiveImage.cpp
    ArchiveSerializerTest.cpp
    ArchiveVersioningTest.cpp
    ArrayAccessTest.cpp
    AssertTest.cpp
    BinaryStreamTest.cpp
    BuildConfigTest.cpp
    CVarIniFileTest.cpp
    CVarCallbackTest.cpp
    CVarTest.cpp
    CVarTextTest.cpp
    CVarThreadingTest.cpp
    EnumBuilderTest.cpp
    FileSystemTest.cpp
    Fnv1a64Test.cpp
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
    PropertyAccessTest.cpp
    ScalabilityControllerTest.cpp
    ScopedAssertRecorder.cpp
    ScopedLogSink.cpp
    ScopedTempDirectory.cpp
    StackAllocatorTest.cpp
    TaskFunctionTest.cpp
    ThreadPoolStressTest.cpp
    ThreadPoolTest.cpp
    TypeBuilderTest.cpp
    TypeRegistryTest.cpp
    WorldOriginTest.cpp
    WorldTransformTest.cpp
)

# The .ini files shipped with the engine are tested too.
target_compile_definitions(RealityCoreTests PRIVATE REALITY_CONFIG_DIR="${PROJECT_SOURCE_DIR}/Config")

if(WIN32)
    target_sources(RealityCoreTests PRIVATE FileSystemWindowsTest.cpp)
endif()
