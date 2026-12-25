reality_add_test(AssetCooker
    AssetFile.cpp
    AssetLoadTest.cpp
    BlockDecoder.cpp
    CliTest.cpp
    ClusterFile.cpp
    ClusterFormatTest.cpp
    ClusterTest.cpp
    CookFixture.cpp
    CorruptInputTest.cpp
    DdsFile.cpp
    DeterminismTest.cpp
    EngineContentTest.cpp
    FontBuilder.cpp
    FontTest.cpp
    GlbBuilder.cpp
    GlbCookTest.cpp
    ImportTest.cpp
    LodTest.cpp
    MetadataCacheTest.cpp
    MetadataCookTest.cpp
    MaterialGraphCookTest.cpp
    MaterialSourceTest.cpp
    ObjCookTest.cpp
    PathRulesTest.cpp
    PipelineSetCookTest.cpp
    ProjectCookTest.cpp
    SceneCookTest.cpp
    ShaderCookerTest.cpp
    ExportTest.cpp
    TestImages.cpp
    TestModels.cpp
    TextureCorruptTest.cpp
    TextureFormatTest.cpp
    TextureMaterialTest.cpp
    TextureModels.cpp
    "${PROJECT_SOURCE_DIR}/Tests/RealityCore/ScopedTempDirectory.cpp"
)
target_include_directories(AssetCookerTests PRIVATE
    "${PROJECT_SOURCE_DIR}/Tools/AssetCooker/Private"
    "${PROJECT_SOURCE_DIR}/Tests/RealityCore"
)
target_compile_definitions(AssetCookerTests PRIVATE
    REALITY_COOKER_EXECUTABLE="$<TARGET_FILE:AssetCookerCli>"
    REALITY_ENGINE_VERSION="${PROJECT_VERSION}"
    REALITY_COOKER_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/Data"
    REALITY_ENGINE_CONTENT="${PROJECT_SOURCE_DIR}/Content"
    REALITY_EMPTY_SCENE="${PROJECT_SOURCE_DIR}/Templates/Empty/Assets/Scenes/Main.rscene"
    REALITY_SANDBOX_FONTS="${PROJECT_SOURCE_DIR}/Projects/Sandbox/Assets/Fonts"
)
add_dependencies(AssetCookerTests AssetCookerCli)
target_link_libraries(AssetCookerTests PRIVATE ShaderCookerLib)
target_compile_definitions(AssetCookerTests PRIVATE
    REALITY_DXC="${REALITY_DXC}"
    REALITY_SPIRV_VAL="${REALITY_SPIRV_VAL}"
    REALITY_SHADER_SOURCES="${REALITY_SHADER_SOURCE_DIR}"
)

# The tests write the image files that they cook.
find_package(Stb REQUIRED)
find_package(OpenEXR CONFIG REQUIRED)
find_package(libdeflate CONFIG REQUIRED)
target_include_directories(AssetCookerTests SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(AssetCookerTests PRIVATE
    OpenEXR::OpenEXR
    $<IF:$<TARGET_EXISTS:libdeflate::libdeflate_shared>,libdeflate::libdeflate_shared,libdeflate::libdeflate_static>)

# Meshes with clusters for the tests of the renderer, which cannot use the cooker: they only read the files.
add_executable(ClusterMeshWriter
    ClusterMeshWriter.cpp
    GlbBuilder.cpp
    TestModels.cpp
)
target_compile_features(ClusterMeshWriter PRIVATE cxx_std_20)
reality_target_defaults(ClusterMeshWriter)
target_link_libraries(ClusterMeshWriter PRIVATE RealityCore)
set(cluster_models "${CMAKE_CURRENT_BINARY_DIR}/ClusterModels")
set(cluster_meshes "${PROJECT_BINARY_DIR}/Tests/ClusterMeshes")
add_custom_command(
    OUTPUT "${cluster_meshes}/Assets.rmanifest"
    COMMAND ClusterMeshWriter "${cluster_models}"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${cluster_meshes}"
    COMMAND AssetCookerCli --source "${cluster_models}" --output "${cluster_meshes}"
    DEPENDS ClusterMeshWriter AssetCookerCli
    COMMENT "Cooking the meshes with clusters of the tests"
    VERBATIM
)
add_custom_target(ClusterTestMeshes DEPENDS "${cluster_meshes}/Assets.rmanifest")
add_dependencies(RealityRendererGpuTests ClusterTestMeshes)

# Material graphs for the tests of the renderer. One is written once for each blend mode.
set(graph_data "${PROJECT_SOURCE_DIR}/Tests/RealityRenderer/Data/MaterialGraphs")
set(graph_sources "${CMAKE_CURRENT_BINARY_DIR}/MaterialGraphs")
set(cooked_graphs "${PROJECT_BINARY_DIR}/Tests/MaterialGraphs")
foreach(mode IN ITEMS Opaque Masked Blend)
    string(TOLOWER ${mode} blend_mode)
    configure_file("${graph_data}/PbrCopy.rmatgraph.in" "${graph_sources}/Materials/PbrCopy${mode}.rmatgraph" @ONLY)
endforeach()
set(plain_graphs)
foreach(graph IN ITEMS Glow Expected CurveProbe LimitsProbe)
    configure_file("${graph_data}/${graph}.rmatgraph" "${graph_sources}/Materials/${graph}.rmatgraph" COPYONLY)
    list(APPEND plain_graphs "${graph_data}/${graph}.rmatgraph")
endforeach()
file(GLOB_RECURSE graph_includes CONFIGURE_DEPENDS "${REALITY_SHADER_SOURCE_DIR}/*.hlsli")
add_custom_command(
    OUTPUT "${cooked_graphs}/Assets.rmanifest"
    COMMAND "${CMAKE_COMMAND}" -E rm -rf "${cooked_graphs}"
    COMMAND AssetCookerCli --source "${graph_sources}" --output "${cooked_graphs}"
    DEPENDS AssetCookerCli ${graph_includes} "${graph_data}/PbrCopy.rmatgraph.in" ${plain_graphs}
    COMMENT "Cooking the material graphs of the tests"
    VERBATIM
)
add_custom_target(TestMaterialGraphs DEPENDS "${cooked_graphs}/Assets.rmanifest")
add_dependencies(RealityRendererGpuTests TestMaterialGraphs)
if(TARGET RealityEngineTests)
    add_dependencies(RealityEngineTests TestMaterialGraphs)
endif()
