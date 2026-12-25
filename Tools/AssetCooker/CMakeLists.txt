# The shader cooker: it compiles the shaders while the engine is built, in every configuration, Shipping
# included. So it needs only RealityCore and SPIRV-Reflect, which the base dependencies have, and runs the dxc
# and spirv-val of the Vulkan SDK as processes. Nothing of it is part of the runtime.
add_library(ShaderCookerLib STATIC
    Private/Shader/DependencyFile.cpp
    Private/Shader/ShaderCommandLine.cpp
    Private/Shader/ShaderCompiler.cpp
    Private/Shader/ShaderLayoutGenerator.cpp
    Private/Shader/ShaderLayoutHeader.cpp
    Private/Shader/ShaderLayoutReflector.cpp
    Private/Shader/ShaderToolRunner.cpp
)
target_include_directories(ShaderCookerLib PRIVATE Private)
target_compile_features(ShaderCookerLib PUBLIC cxx_std_20)
reality_target_defaults(ShaderCookerLib)
target_link_libraries(ShaderCookerLib PRIVATE ${REALITY_DEPS_AssetCooker})
find_package(unofficial-spirv-reflect CONFIG REQUIRED)
target_link_libraries(ShaderCookerLib PRIVATE unofficial::spirv-reflect)
# The port installs a broken copy of the header at the root of include/ (see RealityRenderCore).
get_target_property(spirv_reflect_include unofficial::spirv-reflect INTERFACE_INCLUDE_DIRECTORIES)
cmake_path(GET spirv_reflect_include PARENT_PATH spirv_reflect_parent)
target_include_directories(ShaderCookerLib SYSTEM PRIVATE "${spirv_reflect_parent}")

add_executable(ShaderCooker Private/Shader/ShaderCookerMain.cpp)
target_include_directories(ShaderCooker PRIVATE Private)
reality_target_defaults(ShaderCooker)
target_link_libraries(ShaderCooker PRIVATE ShaderCookerLib ${REALITY_DEPS_AssetCooker})

if(NOT REALITY_BUILD_COOKER)
    return()
endif()

# Offline tool. Its libraries are restricted to this module (cmake/RealityLayers.cmake) and come from the
# vcpkg manifest feature "cooker". The library exists so that the tests can call it.
find_package(assimp CONFIG REQUIRED)
find_package(meshoptimizer CONFIG REQUIRED)
find_package(mikktspace CONFIG REQUIRED)
find_package(RapidJSON CONFIG REQUIRED)
find_package(Stb REQUIRED)
find_package(OpenEXR CONFIG REQUIRED)
find_package(libdeflate CONFIG REQUIRED)
find_package(msdfgen CONFIG REQUIRED)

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
    Private/Cache/CookCache.cpp
    Private/Cook/CookSettingsBridge.cpp
    Private/Cook/MetadataCreator.cpp
    Private/Cook/SourceCatalog.cpp
    Private/Cook/CookCommandLine.cpp
    Private/Cook/CookReport.cpp
    Private/Cook/CookSettingsCVars.cpp
    Private/Cook/Cooker.cpp
    Private/Cook/EngineContentCooker.cpp
    Private/Material/MaterialAssetBuilder.cpp
    Private/Cook/FontCooker.cpp
    Private/Cook/GraphPreviewCommand.cpp
    Private/Cook/MaterialGraphCooker.cpp
    Private/Cook/MaterialSourceTextures.cpp
    Private/Material/DxcMessageMapper.cpp
    Private/Material/GeneratedShaderCompiler.cpp
    Private/Material/ShaderCache.cpp
    Private/Material/ShaderIncludes.cpp
    Private/Material/ShaderToolDefaults.cpp
    Private/Font/AtlasPacker.cpp
    Private/Font/FontCharset.cpp
    Private/Font/FontReader.cpp
    Private/Font/FontWriter.cpp
    Private/Font/MsdfGenerator.cpp
    Private/Cook/MaterialTextureResolver.cpp
    Private/Cook/ModelCooker.cpp
    Private/Cook/PipelineProgramCollector.cpp
    Private/Cook/SceneFileCooker.cpp
    Private/Cook/SourceScanner.cpp
    Private/Cook/StandaloneMaterialCooker.cpp
    Private/Import/GlbValidator.cpp
    Private/Import/ImportFile.cpp
    Private/Import/ImportedAssetMeta.cpp
    Private/Import/ImportedTextureBinder.cpp
    Private/Import/MaterialImporter.cpp
    Private/Import/MemoryIOStream.cpp
    Private/Import/ModelAssetImporter.cpp
    Private/Import/SandboxIOSystem.cpp
    Private/Import/SceneImporter.cpp
    Private/Import/TextureExtractor.cpp
    Private/Material/CorePbrSlot.cpp
    Private/Material/ImportedMaterialDescriber.cpp
    Private/Mesh/AffineTransform.cpp
    Private/Mesh/LodGenerator.cpp
    Private/Mesh/MeshBuilder.cpp
    Private/Mesh/MeshWriter.cpp
    Private/Mesh/TangentGenerator.cpp
    Private/Mesh/VertexEncoder.cpp
    Private/Meshlet/ClusterBuilder.cpp
    Private/Meshlet/ClusterHierarchy.cpp
    Private/Meshlet/ClusterSplitter.cpp
    Private/Meshlet/LocalMesh.cpp
    Private/Meshlet/SphereBounds.cpp
    Private/Output/AssetPathRegistry.cpp
    Private/Output/LogicalPath.cpp
    Private/Output/ManifestWriter.cpp
    Private/Output/PipelineSetWriter.cpp
    Private/Project/DeployedConfig.cpp
    Private/Project/ExportAudit.cpp
    Private/Project/ExportCommandLine.cpp
    Private/Project/ExportOutput.cpp
    Private/Project/ExportRecordFile.cpp
    Private/Project/GameFolderWriter.cpp
    Private/Project/PlayerPackageCopier.cpp
    Private/Project/PlayerPackageFile.cpp
    Private/Project/PlayerPackageLocator.cpp
    Private/Project/ProjectCookRequest.cpp
    Private/Project/ProjectExporter.cpp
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
# The export only takes a Player package of this version and knows what permissions this system can write.
target_compile_definitions(AssetCooker PRIVATE REALITY_ENGINE_VERSION="${PROJECT_VERSION}"
    REALITY_COOKER_PLATFORM="${REALITY_HOST_PLATFORM}")
# What compiles the material graphs, unless the command line says otherwise.
target_compile_definitions(AssetCooker PRIVATE REALITY_DXC="${REALITY_DXC}" REALITY_SPIRV_VAL="${REALITY_SPIRV_VAL}"
    REALITY_SHADER_SOURCE_DIR="${REALITY_SHADER_SOURCE_DIR}" REALITY_SHADER_TARGET_ENV="${REALITY_SHADER_TARGET_ENV}")
target_compile_features(AssetCooker PUBLIC cxx_std_20)
reality_target_defaults(AssetCooker)
reality_cooker_fp_model(AssetCooker)
reality_link_layers(AssetCooker)
# stb is header only; SYSTEM keeps its warnings out.
target_include_directories(AssetCooker SYSTEM PRIVATE ${Stb_INCLUDE_DIR})
target_link_libraries(AssetCooker PRIVATE
    ShaderCookerLib
    OpenEXR::OpenEXR
    $<IF:$<TARGET_EXISTS:libdeflate::libdeflate_shared>,libdeflate::libdeflate_shared,libdeflate::libdeflate_static>
    assimp::assimp
    meshoptimizer::meshoptimizer
    mikktspace::mikktspace
    msdfgen::msdfgen-core
    rapidjson
)

add_executable(AssetCookerCli Private/main.cpp)
set_target_properties(AssetCookerCli PROPERTIES OUTPUT_NAME AssetCooker)
target_include_directories(AssetCookerCli PRIVATE Private)
reality_target_defaults(AssetCookerCli)
reality_cooker_fp_model(AssetCookerCli)
target_link_libraries(AssetCookerCli PRIVATE AssetCooker)

# The content of the engine (Content/README.md), next to the cooker.
add_custom_target(EngineContent ALL
    COMMAND "${CMAKE_COMMAND}" -E copy_directory_if_different
        "${PROJECT_SOURCE_DIR}/Content" "$<TARGET_FILE_DIR:AssetCookerCli>/Content"
    VERBATIM
)
add_dependencies(EngineContent AssetCookerCli)
