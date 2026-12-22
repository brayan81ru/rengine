# Offline tool. Its libraries are restricted to this module (cmake/RealityLayers.cmake) and come from the
# vcpkg manifest feature "cooker". The library exists so that the tests can call it.
find_package(assimp CONFIG REQUIRED)
find_package(meshoptimizer CONFIG REQUIRED)
find_package(mikktspace CONFIG REQUIRED)
find_package(RapidJSON CONFIG REQUIRED)
find_package(Stb REQUIRED)
find_package(OpenEXR CONFIG REQUIRED)
find_package(libdeflate CONFIG REQUIRED)

# Cooking the same content gives the same bytes on every platform (docs/formats/README.md): no
# fused multiply-add. The dependencies get the same from third_party/vcpkg-triplets.
function(reality_cooker_fp_model target)
    if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
        target_compile_options(${target} PRIVATE /fp:precise)
    elseif(MSVC)
        target_compile_options(${target} PRIVATE /clang:-ffp-contract=off)
    else()
        target_compile_options(${target} PRIVATE -ffp-contract=off)
    endif()
endfunction()

add_library(AssetCooker STATIC
    Private/Cook/CookCommandLine.cpp
    Private/Cook/CookReport.cpp
    Private/Cook/CookSettingsCVars.cpp
    Private/Cook/Cooker.cpp
    Private/Cook/MaterialTextureResolver.cpp
    Private/Cook/ModelCooker.cpp
    Private/Cook/SourceScanner.cpp
    Private/Import/GlbValidator.cpp
    Private/Import/MaterialImporter.cpp
    Private/Import/MemoryIOStream.cpp
    Private/Import/SandboxIOSystem.cpp
    Private/Import/SceneImporter.cpp
    Private/Material/MaterialWriter.cpp
    Private/Mesh/AffineTransform.cpp
    Private/Mesh/LodGenerator.cpp
    Private/Mesh/MeshBuilder.cpp
    Private/Mesh/MeshWriter.cpp
    Private/Mesh/TangentGenerator.cpp
    Private/Mesh/VertexEncoder.cpp
    Private/Output/AssetContainerWriter.cpp
    Private/Output/AssetPathRegistry.cpp
    Private/Output/LogicalPath.cpp
    Private/Output/ManifestWriter.cpp
    Private/Output/StringTable.cpp
    Private/Texture/Bc1Encoder.cpp
    Private/Texture/Bc4Encoder.cpp
    Private/Texture/Bc6hEncoder.cpp
    Private/Texture/Bc7Encoder.cpp
    Private/Texture/BlockBits.cpp
    Private/Texture/ExrMemoryStream.cpp
    Private/Texture/ExrReader.cpp
    Private/Texture/HalfFloat.cpp
    Private/Texture/HdrReader.cpp
    Private/Texture/ImageDecoder.cpp
    Private/Texture/ImageSizeLimit.cpp
    Private/Texture/ImageValidator.cpp
    Private/Texture/MipFilter.cpp
    Private/Texture/SrgbTransfer.cpp
    Private/Texture/StbImageReader.cpp
    Private/Texture/TextureCompressor.cpp
    Private/Texture/TextureEncoder.cpp
    Private/Texture/TextureLibrary.cpp
    Private/Texture/TextureReference.cpp
    Private/Texture/TgaReader.cpp
    Private/Texture/TiffLzwDecoder.cpp
    Private/Texture/TiffReader.cpp
)
set_target_properties(AssetCooker PROPERTIES OUTPUT_NAME AssetCookerLib)
target_include_directories(AssetCooker PRIVATE Private)
target_compile_features(AssetCooker PUBLIC cxx_std_20)
reality_target_defaults(AssetCooker)
reality_cooker_fp_model(AssetCooker)
reality_link_layers(AssetCooker)
# stb is header only; SYSTEM keeps its warnings out.
target_include_directories(AssetCooker SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(AssetCooker PRIVATE
    OpenEXR::OpenEXR
    $<IF:$<TARGET_EXISTS:libdeflate::libdeflate_shared>,libdeflate::libdeflate_shared,libdeflate::libdeflate_static>
    assimp::assimp
    meshoptimizer::meshoptimizer
    mikktspace::mikktspace
    rapidjson
)

add_executable(AssetCookerCli Private/main.cpp)
set_target_properties(AssetCookerCli PROPERTIES OUTPUT_NAME AssetCooker)
target_include_directories(AssetCookerCli PRIVATE Private)
reality_target_defaults(AssetCookerCli)
reality_cooker_fp_model(AssetCookerCli)
target_link_libraries(AssetCookerCli PRIVATE AssetCooker)
