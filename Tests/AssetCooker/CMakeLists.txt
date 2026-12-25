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
