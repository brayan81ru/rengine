reality_add_test(RealityEditor
    EditorImGuiCustomizationTest.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/AllocationCounter.cpp
    ../RealityCore/FakeInputSource.cpp
    ../RealityCore/MemoryLogSink.cpp
    ../RealityCore/ScopedLogSink.cpp
)
# The fixtures of the Dear ImGui session are those of the RealityEngine tests.
target_include_directories(RealityEditorTests PRIVATE
    "${PROJECT_SOURCE_DIR}/Tests/RealityCore"
    "${PROJECT_SOURCE_DIR}/Tests/RealityEngine"
)
find_package(imgui CONFIG REQUIRED)
target_link_libraries(RealityEditorTests PRIVATE imgui::imgui)
