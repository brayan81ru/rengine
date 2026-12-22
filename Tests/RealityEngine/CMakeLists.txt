reality_add_test(RealityEngine
    FrameClockTest.cpp
    GameLoopTest.cpp
    LayerTagTest.cpp
    MobilityTest.cpp
    RecordingSystem.cpp
    SerializationTest.cpp
    SystemScheduleTest.cpp
    TransformHierarchyTest.cpp
    WorldTest.cpp
    ../RealityCore/AllocationCounter.cpp
    ../RealityCore/ScopedAssertRecorder.cpp
)

target_include_directories(RealityEngineTests PRIVATE "${PROJECT_SOURCE_DIR}/Tests/RealityCore")
