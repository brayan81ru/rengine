reality_add_test(RealityRenderer
    CascadeCacheTest.cpp
    CascadeLayoutTest.cpp
    CpuCullingTest.cpp
    DrawBatchesTest.cpp
    EnvironmentPrefilterTest.cpp
    FakeBindlessTables.cpp
    FakeGpuFactory.cpp
    FakeResourceUploader.cpp
    FakeTextureResources.cpp
    GizmoDrawListTest.cpp
    GpuSceneFixture.cpp
    GpuSceneTest.cpp
    HzbPassTest.cpp
    LightGridLayoutTest.cpp
    LightingConstantsTest.cpp
    LocalShadowCacheTest.cpp
    LocalShadowLayoutTest.cpp
    LocalShadowPlannerTest.cpp
    LodMetricTest.cpp
    MaterialBuilder.cpp
    MaterialLibraryTest.cpp
    MaterialProgramsTest.cpp
    MeshTablesTest.cpp
    MeshletSettingsTest.cpp
    OutlineSettingsTest.cpp
    PersistentBufferTest.cpp
    PunctualLightListTest.cpp
    PunctualVisibilityReference.cpp
    PunctualVisibilityReferenceTest.cpp
    RangeAllocatorTest.cpp
    ScalabilityProfilesTest.cpp
    ShadowAtlasAllocatorTest.cpp
    RelativeSceneTest.cpp
    ResourceValuesTest.cpp
    ShadowSampleDiskTest.cpp
    SunVisibilityReference.cpp
    SunVisibilityReferenceTest.cpp
    TestMaterialShaders.cpp
    TextLayoutTest.cpp
    TranslucentDrawListTest.cpp
    UiDrawListTest.cpp
    UiFont.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/AllocationCounter.cpp
    ../RealityCore/AssetImage.cpp
    ../RealityCore/FakeAssetSource.cpp
    ../RealityCore/MemoryLogSink.cpp
    ../RealityCore/ScopedAssertRecorder.cpp
    ../RealityCore/ScopedLogSink.cpp
    ../RealityCore/TestAssets.cpp
)

# The generated code of the test shaders is compared with its description.
target_compile_definitions(RealityRendererTests PRIVATE
    REALITY_SHADER_SOURCE_DIR="${PROJECT_SOURCE_DIR}/Shaders"
    REALITY_CONFIG_DIR="${PROJECT_SOURCE_DIR}/Config"
)

# Tests that need a GPU, apart: they are skipped on machines without a usable one, such as CI.
add_executable(RealityRendererGpuTests
    ../RealityRHI/Gpu/GpuTestMain.cpp
    FilamentReference.cpp
    Gpu/BackgroundPipelinesGpuTest.cpp
    Gpu/CorePbrGpuTest.cpp
    Gpu/DfgLutGpuTest.cpp
    Gpu/EnvironmentGpuTest.cpp
    Gpu/EnvironmentMapsGpuTest.cpp
    Gpu/EquirectImage.cpp
    Gpu/GBufferGpuTest.cpp
    Gpu/GeometryPassesGpuTest.cpp
    Gpu/GizmoGpuTest.cpp
    Gpu/GpuSceneGpuTest.cpp
    Gpu/ImGuiGpuTest.cpp
    Gpu/InstanceCullingGpuTest.cpp
    Gpu/LightGridGpuTest.cpp
    Gpu/LightingFixture.cpp
    Gpu/LightingGpuTest.cpp
    Gpu/MaterialGraphGpuTest.cpp
    Gpu/MaterialSamplersGpuTest.cpp
    Gpu/MaterialShadersGpuTest.cpp
    Gpu/MeshSource.cpp
    Gpu/MeshletsGpuTest.cpp
    Gpu/OcclusionGpuTest.cpp
    Gpu/OutlineGpuTest.cpp
    Gpu/PipelineLimitsGpuTest.cpp
    Gpu/PunctualLightsGpuTest.cpp
    Gpu/RayTracedShadowsGpuTest.cpp
    Gpu/RayTracingSceneGpuTest.cpp
    Gpu/RayTracingViewsGpuTest.cpp
    Gpu/SceneFixture.cpp
    Gpu/SceneResourcesGpuTest.cpp
    Gpu/LocalShadowFixture.cpp
    Gpu/LocalShadowStabilityGpuTest.cpp
    Gpu/LocalShadowTimeGpuTest.cpp
    Gpu/LocalShadowsGpuTest.cpp
    Gpu/ShadowFixture.cpp
    Gpu/ShadowMaskGpuTest.cpp
    Gpu/ShadowPenumbraGpuTest.cpp
    Gpu/ShadowsGpuTest.cpp
    Gpu/ShadowStabilityGpuTest.cpp
    Gpu/StartupScreenGpuTest.cpp
    Gpu/TexturePreviewGpuTest.cpp
    Gpu/TranslucentGpuTest.cpp
    Gpu/UiGpuTest.cpp
    Gpu/VelocityGpuTest.cpp
    Gpu/ViewSettingsGpuTest.cpp
    MaterialBuilder.cpp
    PunctualVisibilityReference.cpp
    SunVisibilityReference.cpp
    TestMaterialShaders.cpp
    UiFont.cpp
    # Shared with the RealityCore tests.
    ../RealityCore/AssetImage.cpp
    ../RealityCore/FakeAssetSource.cpp
    ../RealityCore/MemoryLogSink.cpp
    ../RealityCore/ScopedLogSink.cpp
    ../RealityCore/TestAssets.cpp
)
target_compile_features(RealityRendererGpuTests PRIVATE cxx_std_20)
reality_target_defaults(RealityRendererGpuTests)
target_link_libraries(RealityRendererGpuTests PRIVATE RealityRenderer doctest::doctest)
# The layouts of the structs of the test shaders.
target_link_libraries(RealityRendererGpuTests PRIVATE RealityShaderLayouts)
add_dependencies(RealityRendererGpuTests RealityShaders)
# The meshes with clusters and the material graphs come from ClusterTestMeshes and TestMaterialGraphs, of
# Tests/AssetCooker. Without the cooker there are none, and
# their tests say so.
target_compile_definitions(RealityRendererGpuTests PRIVATE
    REALITY_SHADER_OUTPUT_DIR="${REALITY_SHADER_OUTPUT_DIR}"
    REALITY_CLUSTER_MESH_DIR="${PROJECT_BINARY_DIR}/Tests/ClusterMeshes"
    REALITY_MATERIAL_GRAPH_DIR="${PROJECT_BINARY_DIR}/Tests/MaterialGraphs"
)
add_test(NAME RealityRenderer.Gpu COMMAND RealityRendererGpuTests)
set_tests_properties(RealityRenderer.Gpu PROPERTIES SKIP_RETURN_CODE 77)

# The passes and the resources are only reachable through private headers.
foreach(target IN ITEMS RealityRendererTests RealityRendererGpuTests)
    target_include_directories(${target} PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}/Source/RealityRenderer/Private")
endforeach()
