reality_add_test(RealityEngine
    CameraOpticsTest.cpp
    ComponentMetadataTest.cpp
    ConsoleTest.cpp
    FrameClockTest.cpp
    FreeCameraTest.cpp
    GeneratedShaderLoaderTest.cpp
    GameLoopTest.cpp
    ImGuiSessionLookTest.cpp
    ImGuiSessionTest.cpp
    LayerFileTest.cpp
    LayerTagTest.cpp
    LightPhotometryTest.cpp
    MobilityTest.cpp
    PipelineStartupTest.cpp
    PrefabTest.cpp
    RecordingSystem.cpp
    RenderAssetsTest.cpp
    SceneFileTest.cpp
    SceneExtractorTest.cpp
    SceneFragmentTest.cpp
    SceneStressTest.cpp
    SerializationTest.cpp
    SystemScheduleTest.cpp
    TransformHierarchyTest.cpp
    WorldTest.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/AllocationCounter.cpp
    ../RealityCore/AssetImage.cpp
    ../RealityCore/FakeAssetSource.cpp
    ../RealityCore/FakeInputSource.cpp
    ../RealityCore/MemoryLogSink.cpp
    ../RealityCore/ScopedLogSink.cpp
    ../RealityCore/TestAssets.cpp
    ../RealityCore/ScopedAssertRecorder.cpp
)

target_include_directories(RealityEngineTests PRIVATE "${PROJECT_SOURCE_DIR}/Tests/RealityCore")
# Some tests draw windows of their own.
find_package(imgui CONFIG REQUIRED)
target_link_libraries(RealityEngineTests PRIVATE imgui::imgui)
# The cooked graphs of TestMaterialGraphs, of Tests/AssetCooker. Without the cooker there are none, and the test says so.
target_compile_definitions(RealityEngineTests PRIVATE
    REALITY_MATERIAL_GRAPH_DIR="${PROJECT_BINARY_DIR}/Tests/MaterialGraphs")
