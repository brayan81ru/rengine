# Tools only (CLAUDE.md): the cooker and the editor link it, a game never does (cmake/RealityLayers.cmake).
find_package(RapidJSON CONFIG REQUIRED)

add_library(RealityAssetMeta STATIC
    Private/AssetIdentity.cpp
    Private/AssetIdentityIndex.cpp
    Private/AssetImporterKinds.cpp
    Private/AssetIndexFile.cpp
    Private/AssetMetaFile.cpp
    Private/AssetMetaTypes.cpp
    Private/CookLayersJson.cpp
    Private/CookPlatforms.cpp
    Private/CookPolicy.cpp
    Private/CookPolicyFile.cpp
    Private/CookSettingsPatch.cpp
    Private/CookSettingsResolver.cpp
    Private/JsonText.cpp
    Private/Material/MaterialResolver.cpp
    Private/Material/MaterialSourceFile.cpp
    Private/Material/MaterialWriter.cpp
    Private/ReflectedValue.cpp
    Private/SettingsJson.cpp
    Private/SettingsValidator.cpp
    Private/StringTable.cpp
)
target_include_directories(RealityAssetMeta PUBLIC Public PRIVATE Private)
target_compile_features(RealityAssetMeta PUBLIC cxx_std_20)
reality_target_defaults(RealityAssetMeta)
reality_link_layers(RealityAssetMeta)
target_link_libraries(RealityAssetMeta PRIVATE rapidjson)
