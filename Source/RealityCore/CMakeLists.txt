# The only place that selects OS specific sources.
if(WIN32)
    set(platform_dir Windows)
elseif(APPLE)
    set(platform_dir Mac)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(platform_dir Linux)
else()
    message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
endif()

find_package(Threads REQUIRED)
find_package(glm CONFIG REQUIRED)

add_library(RealityCore STATIC
    Private/Assert/Assert.cpp
    Private/Assets/AssetBuffer.cpp
    Private/Assets/AssetContainer.cpp
    Private/Assets/AssetLoader.cpp
    Private/Assets/AssetLoadState.cpp
    Private/Assets/AssetPath.cpp
    Private/Assets/AssetSizeLimit.cpp
    Private/Assets/AssetStrings.cpp
    Private/Assets/DxgiFormatInfo.cpp
    Private/Assets/LooseAssetSource.cpp
    Private/Assets/ManifestView.cpp
    Private/Assets/MaterialView.cpp
    Private/Assets/MeshView.cpp
    Private/Assets/TextureView.cpp
    Private/Config/ConfigSession.cpp
    Private/Config/CVarCommandLine.cpp
    Private/Config/CVarIniFile.cpp
    Private/Config/IniDocument.cpp
    Private/Config/IniLine.cpp
    Private/Config/LogCategoryCVars.cpp
    Private/Config/ScalabilityController.cpp
    Private/CVar/CVar.cpp
    Private/CVar/CVarEntry.cpp
    Private/CVar/CVarRegistry.cpp
    Private/CVar/CVarSubscription.cpp
    Private/CVar/CVarText.cpp
    Private/Input/GamepadDeadZone.cpp
    Private/Input/InputSystem.cpp
    Private/Log/ConsoleLogSink.cpp
    Private/Log/CoreLogCategories.cpp
    Private/Log/LogCategoryRegistry.cpp
    Private/Log/FileLogSink.cpp
    Private/Log/LogFormatter.cpp
    Private/Log/Logger.cpp
    Private/Math/Aabb.cpp
    Private/Math/Exposure.cpp
    Private/Math/Frustum.cpp
    Private/Math/WorldOrigin.cpp
    Private/Math/WorldTransform.cpp
    Private/Memory/FrameAllocator.cpp
    Private/Memory/LinearAllocator.cpp
    Private/Memory/PoolAllocator.cpp
    Private/Memory/StackAllocator.cpp
    Private/Platform/FileSystem.cpp
    Private/Platform/Paths.cpp
    Private/Platform/Utf8.cpp
    Private/Reflection/BuiltInTypes.cpp
    Private/Reflection/TypeRegistry.cpp
    Private/Serialization/ArchiveDataReader.cpp
    Private/Serialization/ArchiveDataWriter.cpp
    Private/Serialization/ArchiveSchema.cpp
    Private/Serialization/ArchiveSchemaWriter.cpp
    Private/Serialization/ArchiveSerializer.cpp
    Private/Serialization/BinaryReader.cpp
    Private/Serialization/BinaryWriter.cpp
    Private/Threading/TaskGraph.cpp
    Private/Threading/TaskQueue.cpp
    Private/Threading/TaskSignal.cpp
    Private/Threading/ThreadPool.cpp
    Private/Platform/${platform_dir}/PlatformCommandLine.cpp
    Private/Platform/${platform_dir}/PlatformConsole.cpp
    Private/Platform/${platform_dir}/PlatformDebug.cpp
    Private/Platform/${platform_dir}/PlatformFile.cpp
    Private/Platform/${platform_dir}/PlatformPaths.cpp
    Private/Platform/${platform_dir}/PlatformProcess.cpp
)

# Only the binary formats, their readers and the newest contracts, so that CMake can check that each header compiles on its own and
# that its layout assertions hold. Not part of the default build:
#   cmake --build --preset <preset> --target RealityCore_verify_interface_header_sets
target_sources(RealityCore
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
        Public/RealityCore/Assets/AssetBuffer.h
        Public/RealityCore/Assets/AssetContainer.h
        Public/RealityCore/Assets/AssetHandle.h
        Public/RealityCore/Assets/AssetInfo.h
        Public/RealityCore/Assets/AssetLoadError.h
        Public/RealityCore/Assets/AssetLoadState.h
        Public/RealityCore/Assets/AssetLoadStatus.h
        Public/RealityCore/Assets/AssetLoader.h
        Public/RealityCore/Assets/AssetPath.h
        Public/RealityCore/Assets/AssetSectionRule.h
        Public/RealityCore/Assets/AssetStrings.h
        Public/RealityCore/Assets/AssetView.h
        Public/RealityCore/Assets/DxgiFormatInfo.h
        Public/RealityCore/Assets/IAssetSource.h
        Public/RealityCore/Assets/LooseAssetSource.h
        Public/RealityCore/Assets/ManifestView.h
        Public/RealityCore/Assets/MaterialView.h
        Public/RealityCore/Assets/MeshLodStreams.h
        Public/RealityCore/Assets/MeshView.h
        Public/RealityCore/Assets/TextureSubresource.h
        Public/RealityCore/Assets/TextureView.h
        Public/RealityCore/Assets/TypedAssetLoadState.h
        Public/RealityCore/Formats/AssetFileHeader.h
        Public/RealityCore/Formats/AssetId.h
        Public/RealityCore/Formats/AssetReadResult.h
        Public/RealityCore/Formats/AssetSectionRecord.h
        Public/RealityCore/Formats/AssetType.h
        Public/RealityCore/Formats/CorePbrMaterial.h
        Public/RealityCore/Formats/DdsFileHeader.h
        Public/RealityCore/Formats/DdsHeader.h
        Public/RealityCore/Formats/DdsHeaderDxt10.h
        Public/RealityCore/Formats/DdsPixelFormat.h
        Public/RealityCore/Formats/DxgiFormat.h
        Public/RealityCore/Formats/FileString.h
        Public/RealityCore/Formats/ManifestEntry.h
        Public/RealityCore/Formats/ManifestFormat.h
        Public/RealityCore/Formats/ManifestSection.h
        Public/RealityCore/Formats/MaterialAddressMode.h
        Public/RealityCore/Formats/MaterialBlendMode.h
        Public/RealityCore/Formats/MaterialFilter.h
        Public/RealityCore/Formats/MaterialFormat.h
        Public/RealityCore/Formats/MaterialInfo.h
        Public/RealityCore/Formats/MaterialParameter.h
        Public/RealityCore/Formats/MaterialParameterType.h
        Public/RealityCore/Formats/MaterialSection.h
        Public/RealityCore/Formats/MaterialTexture.h
        Public/RealityCore/Formats/MeshFormat.h
        Public/RealityCore/Formats/MeshInfo.h
        Public/RealityCore/Formats/MeshLod.h
        Public/RealityCore/Formats/MeshMaterialSlot.h
        Public/RealityCore/Formats/MeshSection.h
        Public/RealityCore/Formats/MeshSubmesh.h
        Public/RealityCore/Formats/MeshVertexAttributes.h
        Public/RealityCore/Formats/MeshVertexColor.h
        Public/RealityCore/Formats/MeshVertexPosition.h
        Public/RealityCore/Formats/MeshVertexTexCoord.h
        Public/RealityCore/Math/Exposure.h
)
set_target_properties(RealityCore PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

# What Linux and macOS share of running processes.
if(NOT WIN32)
    target_sources(RealityCore PRIVATE Private/Platform/Posix/PosixChildProcess.cpp)
endif()

target_include_directories(RealityCore
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityCore PUBLIC cxx_std_20)
target_compile_definitions(RealityCore PUBLIC
    REALITY_SHIPPING=$<BOOL:${REALITY_SHIPPING}>
    # Required by RealityCore/Math/Glm.h.
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    GLM_FORCE_EXPLICIT_CTOR
)
# Header only: the compiled GLM library is built without the GLM_FORCE_* macros above, so linking it
# would mix two configurations of the same symbols.
target_link_libraries(RealityCore PUBLIC Threads::Threads glm::glm-header-only)
if(WIN32)
    target_link_libraries(RealityCore PRIVATE shell32 ole32)
endif()
reality_target_defaults(RealityCore)
