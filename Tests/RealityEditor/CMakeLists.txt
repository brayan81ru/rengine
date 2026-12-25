reality_add_test(RealityEditor
    AssetCatalogTest.cpp
    AssetImportTest.cpp
    AssetSettingsTest.cpp
    ConsolePanelTest.cpp
    EditorImGuiCustomizationTest.cpp
    EditorViewportTest.cpp
    GizmoTest.cpp
    ProjectTest.cpp
    PropertyModelTest.cpp
    SceneDocumentTest.cpp
    SceneEditingTest.cpp
    SettingsTest.cpp
    UndoTest.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/AllocationCounter.cpp
    ../RealityCore/AssetImage.cpp
    ../RealityCore/ScopedTempDirectory.cpp
    ../RealityCore/TestAssets.cpp
    ../RealityCore/FakeAssetSource.cpp
    ../RealityCore/FakeInputSource.cpp
    ../RealityCore/MemoryLogSink.cpp
    ../RealityCore/ScopedLogSink.cpp
)
# The fixtures of the Dear ImGui session are those of the RealityEngine tests.
target_include_directories(RealityEditorTests PRIVATE
    "${PROJECT_SOURCE_DIR}/Tests/RealityCore"
    "${PROJECT_SOURCE_DIR}/Tests/RealityEngine"
    "${PROJECT_SOURCE_DIR}/Tests/RealityEditorUI"
)
find_package(imgui CONFIG REQUIRED)
target_link_libraries(RealityEditorTests PRIVATE imgui::imgui)

# The editor itself, with a GPU and a display: opens the sample scene and saves a screenshot. 77: neither of them.
add_test(NAME Editor.Smoke
    COMMAND Editor --project "${PROJECT_SOURCE_DIR}/Projects/Sandbox"
        --library "${PROJECT_BINARY_DIR}/Projects/Sandbox/Library" --screenshot "${CMAKE_CURRENT_BINARY_DIR}/Smoke.png" --screenshot-frames 10
)
set_tests_properties(Editor.Smoke PROPERTIES SKIP_RETURN_CODE 77 RUN_SERIAL TRUE TIMEOUT 300)
