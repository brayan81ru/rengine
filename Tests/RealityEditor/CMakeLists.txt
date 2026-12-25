reality_add_test(RealityEditor
    AssetCatalogTest.cpp
    AssetDocumentTest.cpp
    AssetFileOperationsTest.cpp
    AssetImportTest.cpp
    AssetSettingsTest.cpp
    ConsolePanelTest.cpp
    MaterialEditorTest.cpp
    MaterialGraphEditorTest.cpp
    MeshEditorTest.cpp
    NodeGraphTest.cpp
    EditorImGuiCustomizationTest.cpp
    EditorViewportTest.cpp
    GizmoTest.cpp
    GraphFieldsTest.cpp
    ProfilerTest.cpp
    ProjectTest.cpp
    PropertyModelTest.cpp
    SceneDocumentTest.cpp
    SceneEditingTest.cpp
    SettingsTest.cpp
    TextureEditorTest.cpp
    ThumbnailTest.cpp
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
    ../RealityCore/TestGraphSchema.cpp
)
# MaterialProject cooks its sources with the cooker.
target_compile_definitions(RealityEditorTests PRIVATE
    REALITY_COOKER_EXECUTABLE="$<TARGET_FILE:AssetCookerCli>"
    REALITY_PROJECT_DIR="${PROJECT_SOURCE_DIR}/Projects/Sandbox"
)
add_dependencies(RealityEditorTests AssetCookerCli)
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

# The viewport of the editor and the game draw the same image (WYSIWYG): both scenes through engine::FrameRenderer. Needs a
# GPU: skipped without one.
if(TARGET SandboxCook)
    get_property(sandbox_cooked GLOBAL PROPERTY REALITY_PROJECT_Sandbox_COOKED)
    add_executable(RealityEditorGpuTests
        ../RealityRHI/Gpu/GpuTestMain.cpp
        Gpu/MaterialDraftGpuTest.cpp
        Gpu/OffscreenViewGpuTest.cpp
        Gpu/ViewportParityGpuTest.cpp
        ../RealityCore/ScopedTempDirectory.cpp
        ../RealityCore/FakeInputSource.cpp
    )
    target_compile_features(RealityEditorGpuTests PRIVATE cxx_std_20)
    reality_target_defaults(RealityEditorGpuTests)
    target_link_libraries(RealityEditorGpuTests PRIVATE RealityEditor doctest::doctest)
    target_include_directories(RealityEditorGpuTests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/Tests/RealityCore" "${PROJECT_SOURCE_DIR}/Tests/RealityRHI/Gpu")
    target_compile_definitions(RealityEditorGpuTests PRIVATE
        REALITY_SHADER_OUTPUT_DIR="${REALITY_SHADER_OUTPUT_DIR}"
        REALITY_PROJECT_DIR="${PROJECT_SOURCE_DIR}/Projects/Sandbox"
        REALITY_COOKED_DIR="${sandbox_cooked}"
        REALITY_CONFIG_DIR="${PROJECT_SOURCE_DIR}/Config"
        REALITY_COOKER_EXECUTABLE="$<TARGET_FILE:AssetCookerCli>"
    )
    add_dependencies(RealityEditorGpuTests RealityShaders SandboxCook AssetCookerCli)
    add_test(NAME RealityEditor.Parity COMMAND RealityEditorGpuTests)
    set_tests_properties(RealityEditor.Parity PROPERTIES SKIP_RETURN_CODE 77 RUN_SERIAL TRUE TIMEOUT 300)
endif()
