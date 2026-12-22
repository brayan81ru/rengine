reality_add_test(AssetCooker
    AssetFile.cpp
    CliTest.cpp
    CookFixture.cpp
    CorruptInputTest.cpp
    DeterminismTest.cpp
    GlbBuilder.cpp
    GlbCookTest.cpp
    LodTest.cpp
    ObjCookTest.cpp
    PathRulesTest.cpp
    TestModels.cpp
    "${PROJECT_SOURCE_DIR}/Tests/RealityCore/ScopedTempDirectory.cpp"
)
target_include_directories(AssetCookerTests PRIVATE
    "${PROJECT_SOURCE_DIR}/Tools/AssetCooker/Private"
    "${PROJECT_SOURCE_DIR}/Tests/RealityCore"
)
target_compile_definitions(AssetCookerTests PRIVATE
    REALITY_COOKER_EXECUTABLE="$<TARGET_FILE:AssetCookerCli>"
    REALITY_COOKER_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/Data"
)
add_dependencies(AssetCookerTests AssetCookerCli)
