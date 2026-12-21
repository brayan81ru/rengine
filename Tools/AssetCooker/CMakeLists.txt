add_executable(AssetCooker
    Private/main.cpp
)

target_include_directories(AssetCooker PRIVATE Private)
target_compile_features(AssetCooker PRIVATE cxx_std_20)
target_link_libraries(AssetCooker PRIVATE RealityCore)
