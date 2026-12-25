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
    Private/Assets/AssetContainerWriter.cpp
    Private/Assets/AssetLoader.cpp
    Private/Assets/AssetLoadState.cpp
    Private/Assets/AssetPath.cpp
    Private/Assets/AssetSizeLimit.cpp
    Private/Assets/AssetStrings.cpp
    Private/Assets/DxgiFormatInfo.cpp
    Private/Assets/FontView.cpp
    Private/Assets/LooseAssetSource.cpp
    Private/Assets/ManifestView.cpp
    Private/Assets/MaterialView.cpp
    Private/Assets/MeshClusterReader.cpp
    Private/Assets/MeshView.cpp
    Private/Assets/PipelineSetView.cpp
    Private/Assets/SceneFileView.cpp
    Private/Assets/TextureView.cpp
    Private/Config/ConfigSession.cpp
    Private/Config/CVarCommandLine.cpp
    Private/Config/CVarIniFile.cpp
    Private/Config/IniDocument.cpp
    Private/Config/IniLine.cpp
    Private/Config/LogCategoryCVars.cpp
    Private/Config/ScalabilityController.cpp
    Private/CurveParams/ColorGradient.cpp
    Private/CurveParams/CurveLut.cpp
    Private/CurveParams/CurveParamTypes.cpp
    Private/CurveParams/CurveTangents.cpp
    Private/CurveParams/ParameterCurve.cpp
    Private/Curves/ArcLengthSpline.cpp
    Private/Curves/CubicBezier.cpp
    Private/Curves/Spline.cpp
    Private/Curves/SplineSampler.cpp
    Private/CVar/CVar.cpp
    Private/CVar/CVarEntry.cpp
    Private/CVar/CVarRegistry.cpp
    Private/CVar/CVarSubscription.cpp
    Private/CVar/CVarText.cpp
    Private/DebugDraw/DebugDrawQueue.cpp
    Private/DebugDraw/DebugShapes.cpp
    Private/Input/GamepadDeadZone.cpp
    Private/Input/InputSystem.cpp
    Private/Log/ConsoleLogSink.cpp
    Private/Log/CoreLogCategories.cpp
    Private/Log/LogCategoryRegistry.cpp
    Private/Log/FileLogSink.cpp
    Private/Log/LogFormatter.cpp
    Private/Log/Logger.cpp
    Private/Material/CoreMaterialShaders.cpp
    Private/Material/GeneratedMaterialShader.cpp
    Private/Material/MaterialLayout.cpp
    Private/Material/MaterialParameterCode.cpp
    Private/Material/MaterialProgramList.cpp
    Private/Material/MaterialShaderRegistry.cpp
    Private/Math/Aabb.cpp
    Private/Math/ColorTemperature.cpp
    Private/Math/ColorText.cpp
    Private/Math/Exposure.cpp
    Private/Math/Frustum.cpp
    Private/Math/WorldOrigin.cpp
    Private/Math/WorldTransform.cpp
    Private/Memory/FrameAllocator.cpp
    Private/Memory/LinearAllocator.cpp
    Private/Memory/PoolAllocator.cpp
    Private/Memory/StackAllocator.cpp
    Private/NodeGraph/CodeNumber.cpp
    Private/NodeGraph/GraphAnnotations.cpp
    Private/NodeGraph/GraphCodeSession.cpp
    Private/NodeGraph/GraphConnectionRules.cpp
    Private/NodeGraph/GraphProgram.cpp
    Private/NodeGraph/GraphTopology.cpp
    Private/NodeGraph/NodeEmitContext.cpp
    Private/NodeGraph/NodeEvaluationContext.cpp
    Private/NodeGraph/NodeGraph.cpp
    Private/NodeGraph/NodeGraphSchema.cpp
    Private/NodeGraph/NodeGraphSerializer.cpp
    Private/NodeGraph/NodeType.cpp
    Private/Platform/FileSystem.cpp
    Private/Platform/Paths.cpp
    Private/Platform/ProcessLineFeed.cpp
    Private/Platform/Utf8.cpp
    Private/Project/GameContentCommandLine.cpp
    Private/Project/GameContentLocator.cpp
    Private/Project/ProjectFile.cpp
    Private/Project/ProjectLayout.cpp
    Private/Reflection/BuiltInTypes.cpp
    Private/Reflection/MetadataValidator.cpp
    Private/Reflection/PropertyCondition.cpp
    Private/Reflection/PropertyPath.cpp
    Private/Reflection/TypeRegistry.cpp
    Private/Reflection/ValueComparer.cpp
    Private/Serialization/ArchiveDataReader.cpp
    Private/Serialization/ArchiveDataWriter.cpp
    Private/Serialization/ArchiveDocument.cpp
    Private/Serialization/ArchiveElements.cpp
    Private/Serialization/ArchiveSchema.cpp
    Private/Serialization/ArchiveSchemaWriter.cpp
    Private/Serialization/ArchiveSerializer.cpp
    Private/Serialization/BinaryReader.cpp
    Private/Serialization/BinaryWriter.cpp
    Private/Threading/TaskGraph.cpp
    Private/Threading/TaskQueue.cpp
    Private/Threading/TaskSignal.cpp
    Private/Threading/ThreadPool.cpp
    Private/Tween/EasingFunctions.cpp
    Private/Tween/TweenInterpolator.cpp
    Private/Tween/TweenPlayer.cpp
    Private/Tween/TweenPlayerImpl.cpp
    Private/Tween/TweenSequence.cpp
    Private/Platform/${platform_dir}/PlatformCommandLine.cpp
    Private/Platform/${platform_dir}/PlatformConsole.cpp
    Private/Platform/${platform_dir}/PlatformDebug.cpp
    Private/Platform/${platform_dir}/PlatformFileDialog.cpp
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
        Public/RealityCore/Assets/AssetContainerWriter.h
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
        Public/RealityCore/Assets/FontView.h
        Public/RealityCore/Assets/IAssetSource.h
        Public/RealityCore/Assets/LooseAssetSource.h
        Public/RealityCore/Assets/ManifestView.h
        Public/RealityCore/Assets/MaterialView.h
        Public/RealityCore/Assets/MeshClusterStreams.h
        Public/RealityCore/Assets/MeshLodStreams.h
        Public/RealityCore/Assets/MeshView.h
        Public/RealityCore/Assets/PipelineSetView.h
        Public/RealityCore/Assets/SceneFileView.h
        Public/RealityCore/Assets/TextureSubresource.h
        Public/RealityCore/Assets/TextureView.h
        Public/RealityCore/Assets/TypedAssetLoadState.h
        Public/RealityCore/CurveParams/ColorGradient.h
        Public/RealityCore/CurveParams/CurveExtrapolation.h
        Public/RealityCore/CurveParams/CurveInterpolation.h
        Public/RealityCore/CurveParams/CurveKey.h
        Public/RealityCore/CurveParams/CurveLut.h
        Public/RealityCore/CurveParams/CurveLutDesc.h
        Public/RealityCore/CurveParams/CurveLutInfo.h
        Public/RealityCore/CurveParams/CurveParamTypes.h
        Public/RealityCore/CurveParams/CurveTangents.h
        Public/RealityCore/CurveParams/ParameterCurve.h
        Public/RealityCore/Curves/ArcLengthSpline.h
        Public/RealityCore/Curves/CubicBezier.h
        Public/RealityCore/Curves/CurvePoint.h
        Public/RealityCore/Curves/Spline.h
        Public/RealityCore/Curves/SplineSampler.h
        Public/RealityCore/DebugDraw/DebugDepthMode.h
        Public/RealityCore/DebugDraw/DebugDrawData.h
        Public/RealityCore/DebugDraw/DebugDrawQueue.h
        Public/RealityCore/DebugDraw/DebugLine.h
        Public/RealityCore/DebugDraw/DebugShapes.h
        Public/RealityCore/DebugDraw/DebugStyle.h
        Public/RealityCore/DebugDraw/DebugTriangle.h
        Public/RealityCore/DebugDraw/IDebugDraw.h
        Public/RealityCore/Formats/AssetFileHeader.h
        Public/RealityCore/Formats/AssetId.h
        Public/RealityCore/Formats/EngineContent.h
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
        Public/RealityCore/Formats/FontFormat.h
        Public/RealityCore/Formats/FontGlyph.h
        Public/RealityCore/Formats/FontInfo.h
        Public/RealityCore/Formats/FontKerning.h
        Public/RealityCore/Formats/FontSection.h
        Public/RealityCore/Formats/ManifestEntry.h
        Public/RealityCore/Formats/ManifestFormat.h
        Public/RealityCore/Formats/ManifestSection.h
        Public/RealityCore/Formats/MaterialAddressMode.h
        Public/RealityCore/Formats/MaterialBlendMode.h
        Public/RealityCore/Formats/MaterialEntryPoint.h
        Public/RealityCore/Formats/MaterialFilter.h
        Public/RealityCore/Formats/MaterialFormat.h
        Public/RealityCore/Formats/MaterialInfo.h
        Public/RealityCore/Formats/MaterialOption.h
        Public/RealityCore/Formats/MaterialParameter.h
        Public/RealityCore/Formats/MaterialParameterType.h
        Public/RealityCore/Formats/MaterialProgramEntry.h
        Public/RealityCore/Formats/MaterialProgramInfo.h
        Public/RealityCore/Formats/MaterialProgramTexture.h
        Public/RealityCore/Formats/MaterialSection.h
        Public/RealityCore/Formats/MaterialTexture.h
        Public/RealityCore/Formats/MeshCluster.h
        Public/RealityCore/Formats/MeshClusterFormat.h
        Public/RealityCore/Formats/MeshClusterGroup.h
        Public/RealityCore/Formats/MeshClusterNode.h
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
        Public/RealityCore/Formats/PipelineSetFormat.h
        Public/RealityCore/Formats/PipelineSetProgram.h
        Public/RealityCore/Formats/PipelineSetSection.h
        Public/RealityCore/Formats/SceneFormat.h
        Public/RealityCore/Formats/SceneSection.h
        Public/RealityCore/Input/CursorShape.h
        Public/RealityCore/Input/ICursor.h
        Public/RealityCore/Material/CoreMaterialShaders.h
        Public/RealityCore/Material/GeneratedMaterialShader.h
        Public/RealityCore/Material/MaterialEntryCode.h
        Public/RealityCore/Material/MaterialLayout.h
        Public/RealityCore/Material/MaterialOptionDesc.h
        Public/RealityCore/Material/MaterialParameterCode.h
        Public/RealityCore/Material/MaterialParameterDesc.h
        Public/RealityCore/Material/MaterialProgramList.h
        Public/RealityCore/Material/MaterialProgramRef.h
        Public/RealityCore/Material/MaterialShaderDesc.h
        Public/RealityCore/Material/MaterialShaderRegistry.h
        Public/RealityCore/Material/MaterialTextureDesc.h
        Public/RealityCore/Material/MaterialTextureUsage.h
        Public/RealityCore/Material/ShaderBaseDesc.h
        Public/RealityCore/Material/SurfaceFieldDesc.h
        Public/RealityCore/Math/ColorTemperature.h
        Public/RealityCore/Math/ColorText.h
        Public/RealityCore/Math/Exposure.h
        Public/RealityCore/NodeGraph/AnnotatedGraph.h
        Public/RealityCore/NodeGraph/CodeNumber.h
        Public/RealityCore/NodeGraph/GraphAnnotations.h
        Public/RealityCore/NodeGraph/GraphComment.h
        Public/RealityCore/NodeGraph/GraphGroup.h
        Public/RealityCore/NodeGraph/ConnectionData.h
        Public/RealityCore/NodeGraph/GeneratedCode.h
        Public/RealityCore/NodeGraph/GeneratedLine.h
        Public/RealityCore/NodeGraph/GraphCodeSession.h
        Public/RealityCore/NodeGraph/GraphCompileError.h
        Public/RealityCore/NodeGraph/GraphCompileResult.h
        Public/RealityCore/NodeGraph/GraphConnection.h
        Public/RealityCore/NodeGraph/GraphEditResult.h
        Public/RealityCore/NodeGraph/GraphLoadError.h
        Public/RealityCore/NodeGraph/GraphLoadResult.h
        Public/RealityCore/NodeGraph/GraphNode.h
        Public/RealityCore/NodeGraph/GraphObject.h
        Public/RealityCore/NodeGraph/GraphProgram.h
        Public/RealityCore/NodeGraph/GraphProgramState.h
        Public/RealityCore/NodeGraph/GraphTopology.h
        Public/RealityCore/NodeGraph/GraphValue.h
        Public/RealityCore/NodeGraph/GraphValueType.h
        Public/RealityCore/NodeGraph/ICodeLanguage.h
        Public/RealityCore/NodeGraph/INodeEmitter.h
        Public/RealityCore/NodeGraph/INodeEvaluator.h
        Public/RealityCore/NodeGraph/NodeData.h
        Public/RealityCore/NodeGraph/NodeEmitContext.h
        Public/RealityCore/NodeGraph/NodeEvaluationContext.h
        Public/RealityCore/NodeGraph/NodeGraph.h
        Public/RealityCore/NodeGraph/NodeGraphData.h
        Public/RealityCore/NodeGraph/NodeGraphSchema.h
        Public/RealityCore/NodeGraph/NodeGraphSerializer.h
        Public/RealityCore/NodeGraph/NodeId.h
        Public/RealityCore/NodeGraph/NodeMetadata.h
        Public/RealityCore/NodeGraph/NodeImplementationRegistry.h
        Public/RealityCore/NodeGraph/NodePropertyDesc.h
        Public/RealityCore/NodeGraph/NodeType.h
        Public/RealityCore/NodeGraph/NodeValueData.h
        Public/RealityCore/NodeGraph/PinCapacity.h
        Public/RealityCore/NodeGraph/PinConversion.h
        Public/RealityCore/NodeGraph/PinDesc.h
        Public/RealityCore/NodeGraph/PinKind.h
        Public/RealityCore/NodeGraph/PinType.h
        Public/RealityCore/NodeGraph/PinTypeId.h
        Public/RealityCore/Project/GameContent.h
        Public/RealityCore/Project/GameContentCommandLine.h
        Public/RealityCore/Project/GameContentLocator.h
        Public/RealityCore/Project/GameContentRequest.h
        Public/RealityCore/Project/ProjectDescriptor.h
        Public/RealityCore/Project/ProjectFile.h
        Public/RealityCore/Project/ProjectLayout.h
        Public/RealityCore/Reflection/PropertyPath.h
        Public/RealityCore/Reflection/PropertyTarget.h
        Public/RealityCore/Reflection/ValueComparer.h
        Public/RealityCore/Tween/Easing.h
        Public/RealityCore/Tween/EasingFunctions.h
        Public/RealityCore/Tween/ITweenTrack.h
        Public/RealityCore/Tween/TweenHandle.h
        Public/RealityCore/Tween/TweenInterpolator.h
        Public/RealityCore/Tween/TweenLoopMode.h
        Public/RealityCore/Tween/TweenPlayback.h
        Public/RealityCore/Tween/TweenPlayer.h
        Public/RealityCore/Tween/TweenSequence.h
        Public/RealityCore/Tween/ValueTween.h
        Public/RealityCore/Tween/ValueTweenDesc.h
        Public/RealityCore/CVar/CVarRange.h
        Public/RealityCore/Reflection/MetadataIssue.h
        Public/RealityCore/Reflection/MetadataValidator.h
        Public/RealityCore/Reflection/PropertyCondition.h
        Public/RealityCore/Reflection/PropertyMetadata.h
        Public/RealityCore/Serialization/ArchiveElementRef.h
        Public/RealityCore/Serialization/ArchiveElements.h
)
set_target_properties(RealityCore PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

# What Linux and macOS share of processes and file locks.
if(WIN32)
    target_sources(RealityCore PRIVATE Private/Platform/Windows/PlatformFileLock.cpp)
endif()
if(NOT WIN32)
    target_sources(RealityCore PRIVATE Private/Platform/Posix/PosixChildProcess.cpp
        Private/Platform/Posix/PosixFileLock.cpp)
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
# The curves promise the same bits on every platform. GCC and Clang may join a product and a sum in one instruction,
# with other rounding, on processors that have it (macOS ARM64); MSVC does not. PUBLIC because GLM is made of
# inline functions, and the linker keeps the copy of any translation unit.
if(NOT MSVC)
    target_compile_options(RealityCore PUBLIC $<$<COMPILE_LANGUAGE:CXX>:-ffp-contract=off>)
endif()
# Header only: the compiled GLM library is built without the GLM_FORCE_* macros above, so linking it
# would mix two configurations of the same symbols.
target_link_libraries(RealityCore PUBLIC Threads::Threads glm::glm-header-only)
if(WIN32)
    target_link_libraries(RealityCore PRIVATE shell32 ole32 uuid)
endif()
reality_target_defaults(RealityCore)
