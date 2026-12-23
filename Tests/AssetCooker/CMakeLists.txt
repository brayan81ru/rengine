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
    FontBuilder.cpp
    FontTest.cpp
    GlbBuilder.cpp
    GlbCookTest.cpp
    LodTest.cpp
    ObjCookTest.cpp
    PathRulesTest.cpp
    SceneCookTest.cpp
    ShaderCookerTest.cpp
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
    REALITY_COOKER_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/Data"
    REALITY_SANDBOX_FONTS="${PROJECT_SOURCE_DIR}/Apps/Sandbox/Assets/Fonts"
)
add_dependencies(AssetCookerTests AssetCookerCli)
target_link_libraries(AssetCookerTests PRIVATE ShaderCookerLib)
target_compile_definitions(AssetCookerTests PRIVATE
    REALITY_DXC="${REALITY_DXC}"
    REALITY_SPIRV_VAL="${REALITY_SPIRV_VAL}"
)

# The tests write the image files that they cook.
find_package(Stb REQUIRED)
find_package(OpenEXR CONFIG REQUIRED)
find_package(libdeflate CONFIG REQUIRED)
target_include_directories(AssetCookerTests SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(AssetCookerTests PRIVATE
    OpenEXR::OpenEXR
    $<IF:$<TARGET_EXISTS:libdeflate::libdeflate_shared>,libdeflate::libdeflate_shared,libdeflate::libdeflate_static>)
