reality_add_test(RealityCore
    AabbTest.cpp
    AllocationCounter.cpp
    ArchiveCorruptionTest.cpp
    FormatsTest.cpp
    ArchiveImage.cpp
    ArchiveSerializerTest.cpp
    ArchiveVersioningTest.cpp
    ArrayAccessTest.cpp
    AssetContainerTest.cpp
    AssetContainerWriterTest.cpp
    ColorTemperatureTest.cpp
    ColorTextTest.cpp
    DebugDrawQueueTest.cpp
    DebugShapesTest.cpp
    AssetImage.cpp
    AssetLoaderTest.cpp
    FakeAssetSource.cpp
    FontViewTest.cpp
    LooseAssetSourceTest.cpp
    ManifestViewTest.cpp
    PipelineSetTest.cpp
    MetadataValidatorTest.cpp
    PropertyConditionTest.cpp
    MaterialLayoutTest.cpp
    MaterialParameterCodeTest.cpp
    MaterialShaderRegistryTest.cpp
    MaterialViewTest.cpp
    MeshViewTest.cpp
    TestAssets.cpp
    TextureViewTest.cpp
    AssertTest.cpp
    BinaryStreamTest.cpp
    BuildConfigTest.cpp
    CVarCommandLineTest.cpp
    CVarIniFileTest.cpp
    CVarCallbackTest.cpp
    CVarTest.cpp
    CVarTextTest.cpp
    CVarThreadingTest.cpp
    ConfigSessionTest.cpp
    EnumBuilderTest.cpp
    ExposureTest.cpp
    FakeInputSource.cpp
    FileSystemTest.cpp
    Fnv1a64Test.cpp
    FrameAllocatorTest.cpp
    FrustumTest.cpp
    GamepadDeadZoneTest.cpp
    IniDocumentTest.cpp
    InputSystemGamepadTest.cpp
    InputSystemTest.cpp
    LinearAllocatorTest.cpp
    LogCategoryCVarsTest.cpp
    LogTest.cpp
    MemoryLogSink.cpp
    BraceTestLanguage.cpp
    CodeNumberTest.cpp
    GraphCodeSessionTest.cpp
    GraphLargeChainTest.cpp
    GraphProgramTest.cpp
    ListTestLanguage.cpp
    NodeGraphSchemaTest.cpp
    NodeGraphSerializerTest.cpp
    NodeGraphTest.cpp
    TestGraphSchema.cpp
    PathsTest.cpp
    PlatformCommandLineTest.cpp
    PlatformPathsTest.cpp
    PlatformProcessTest.cpp
    ProjectTest.cpp
    PoolAllocatorTest.cpp
    PropertyPathTest.cpp
    PropertyAccessTest.cpp
    ScalabilityControllerTest.cpp
    SceneFileViewTest.cpp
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
    ArcLengthSplineTest.cpp
    CubicBezierTest.cpp
    CurveDeterminismTest.cpp
    CurveLutTest.cpp
    EasingFunctionsTest.cpp
    ParameterCurveTest.cpp
    SplineSamplerTest.cpp
    SplineTest.cpp
    TweenInterpolatorTest.cpp
    TweenPlayerTest.cpp
)

# Pure functions behind the public interface are tested directly.
target_include_directories(RealityCoreTests PRIVATE "${PROJECT_SOURCE_DIR}/Source/RealityCore/Private")

# The .ini files shipped with the engine are tested too.
target_compile_definitions(RealityCoreTests PRIVATE REALITY_CONFIG_DIR="${PROJECT_SOURCE_DIR}/Config"
    REALITY_SAMPLE_SETTINGS_DIR="${PROJECT_SOURCE_DIR}/Projects/Sandbox/ProjectSettings")

# The generated code that is committed with the shaders is compared with its description.
target_compile_definitions(RealityCoreTests PRIVATE REALITY_SHADER_SOURCE_DIR="${PROJECT_SOURCE_DIR}/Shaders")

# The program that the tests of PlatformProcess run.
add_executable(RealityCoreProcessProbe ProcessProbe.cpp)
target_compile_features(RealityCoreProcessProbe PRIVATE cxx_std_20)
reality_target_defaults(RealityCoreProcessProbe)
target_link_libraries(RealityCoreProcessProbe PRIVATE RealityCore)
add_dependencies(RealityCoreTests RealityCoreProcessProbe)
target_compile_definitions(RealityCoreTests PRIVATE REALITY_PROCESS_PROBE="$<TARGET_FILE:RealityCoreProcessProbe>")

if(WIN32)
    target_sources(RealityCoreTests PRIVATE FileSystemWindowsTest.cpp PlatformCommandLineWindowsTest.cpp)
endif()

# PlatformCommandLine can only be checked against arguments given from outside.
add_test(NAME RealityCore.CommandLine
    COMMAND RealityCoreTests
        "--test-case=*arguments of the process arrive unchanged" --no-skip
        "ñandú 日本 🎮" "" "a b=c d" --cvar "t.Name=ñ"
)
# A filter that matches no test case would also succeed.
set_tests_properties(RealityCore.CommandLine PROPERTIES
    PASS_REGULAR_EXPRESSION "test cases: +1 \\| +1 passed \\| +0 failed")
