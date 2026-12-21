# Assimp is a cooker-only dependency (vcpkg manifest feature "cooker").
find_package(assimp CONFIG REQUIRED)

add_executable(AssetCooker
    Private/main.cpp
)

target_include_directories(AssetCooker PRIVATE Private)
target_compile_features(AssetCooker PRIVATE cxx_std_20)
reality_target_defaults(AssetCooker)
target_link_libraries(AssetCooker
    PRIVATE
        RealityCore
        assimp::assimp
)
