add_library(RealityEngine STATIC
    Private/Application/ApplicationHost.cpp
    Private/Application/ApplicationShaders.cpp
    Private/Application/FramePresenter.cpp
    Private/Application/FrameRenderer.cpp
    Private/Application/GraphicsHost.cpp
    Private/Application/ImageCapture.cpp
    Private/Application/PipelineProgramFiles.cpp
    Private/Application/PipelineStartup.cpp
    Private/Camera/CameraOptics.cpp
    Private/Camera/FreeCameraSystem.cpp
    Private/Camera/SceneCamera.cpp
    Private/Console/Console.cpp
    Private/Console/ConsoleArguments.cpp
    Private/Console/ConsoleCommands.cpp
    Private/Console/ConsoleHistory.cpp
    Private/Console/ConsoleLogSink.cpp
    Private/Console/ConsoleOutput.cpp
    Private/Console/ConsoleView.cpp
    Private/Game/GameScene.cpp
    Private/Game/SceneAssets.cpp
    Private/ImGui/DebugText.cpp
    Private/ImGui/ImGuiImages.cpp
    Private/ImGui/ImGuiInputFilter.cpp
    Private/ImGui/ImGuiSession.cpp
    Private/Light/LightPresets.cpp
    Private/Light/PunctualPhotometry.cpp
    Private/Project/GameWindowSettings.cpp
    Private/Project/ProjectSettings.cpp
    Private/Reflection/EngineTypes.cpp
    Private/RenderBridge/MaterialParameters.cpp
    Private/RenderBridge/AssetReplacement.cpp
        Private/RenderBridge/RenderAssets.cpp
    Private/RenderBridge/SceneExtractor.cpp
    Private/Scene/FrameClock.cpp
    Private/Scene/GameLoop.cpp
    Private/Scene/SceneLog.cpp
    Private/Scene/SystemSchedule.cpp
    Private/Scene/World.cpp
    Private/Serialization/ComponentRegistry.cpp
    Private/Serialization/OverrideBuilder.cpp
    Private/Serialization/PrefabLibrary.cpp
    Private/Serialization/PrefabLinks.cpp
    Private/Serialization/ReflectedValues.cpp
    Private/Serialization/SceneCapture.cpp
    Private/Serialization/SceneCreation.cpp
    Private/Serialization/SceneDataValidator.cpp
    Private/Serialization/SceneEntityId.cpp
    Private/Serialization/SceneEntityIds.cpp
    Private/Serialization/SceneExpander.cpp
    Private/Serialization/SceneFragment.cpp
    Private/Serialization/SceneFragments.cpp
    Private/Serialization/SceneLoader.cpp
    Private/Serialization/SceneSaver.cpp
    Private/Serialization/SceneSerializer.cpp
    Private/Serialization/UnknownValues.cpp
    Private/Stats/StatsOverlay.cpp
    Private/Transform/LayerFile.cpp
    Private/Transform/LayerRegistry.cpp
    Private/Transform/SiblingOrder.cpp
    Private/Transform/TagComponent.cpp
    Private/Transform/TagNames.cpp
    Private/Transform/TransformComponent.cpp
    Private/Transform/TransformHierarchy.cpp
)

# As a header set so that CMake can check that each header compiles on its own. Not part of the default build:
#   cmake --build --preset <preset> --target RealityEngine_verify_interface_header_sets
target_sources(RealityEngine
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
        Public/RealityEngine/Application/ApplicationFrame.h
        Public/RealityEngine/Application/ApplicationHost.h
        Public/RealityEngine/Application/ApplicationHostDesc.h
        Public/RealityEngine/Application/ApplicationShaders.h
        Public/RealityEngine/Application/ApplicationStatus.h
        Public/RealityEngine/Application/FrameCaptureSource.h
        Public/RealityEngine/Application/FrameProxy.h
        Public/RealityEngine/Application/FrameRenderer.h
        Public/RealityEngine/Application/FrameReport.h
        Public/RealityEngine/Application/GraphicsHost.h
        Public/RealityEngine/Application/IApplicationClient.h
        Public/RealityEngine/Application/IFrameCapture.h
        Public/RealityEngine/Application/IFrameObserver.h
        Public/RealityEngine/Application/ImageCapture.h
        Public/RealityEngine/Application/PipelineStartup.h
        Public/RealityEngine/Application/StartupPhase.h
        Public/RealityEngine/Camera/SceneCamera.h
        Public/RealityEngine/Game/GameScene.h
        Public/RealityEngine/Game/GameSceneStatus.h
        Public/RealityEngine/Game/SceneAssets.h
        Public/RealityEngine/Camera/CameraComponent.h
        Public/RealityEngine/Camera/CameraOptics.h
        Public/RealityEngine/Camera/FreeCameraSystem.h
        Public/RealityEngine/Console/Console.h
        Public/RealityEngine/Console/ConsoleArguments.h
        Public/RealityEngine/Console/ConsoleCommand.h
        Public/RealityEngine/Console/ConsoleCommands.h
        Public/RealityEngine/Console/ConsoleHistory.h
        Public/RealityEngine/Console/ConsoleLine.h
        Public/RealityEngine/Console/ConsoleLogSink.h
        Public/RealityEngine/Console/ConsoleOutput.h
        Public/RealityEngine/Console/ConsoleView.h
        Public/RealityEngine/Environment/EnvironmentComponent.h
        Public/RealityEngine/ImGui/DebugText.h
        Public/RealityEngine/ImGui/IImGuiCustomization.h
        Public/RealityEngine/ImGui/ImGuiFrameDesc.h
        Public/RealityEngine/ImGui/ImGuiImages.h
        Public/RealityEngine/ImGui/ImGuiSession.h
        Public/RealityEngine/ImGui/ImGuiSessionDesc.h
        Public/RealityEngine/Light/DirectionalLightComponent.h
        Public/RealityEngine/Light/DirectionalLightPreset.h
        Public/RealityEngine/Light/LightPresets.h
        Public/RealityEngine/Light/LightUnit.h
        Public/RealityEngine/Light/PointLightComponent.h
        Public/RealityEngine/Light/PointLightPreset.h
        Public/RealityEngine/Light/PunctualPhotometry.h
        Public/RealityEngine/Light/SpotLightComponent.h
        Public/RealityEngine/Light/SpotLightPreset.h
        Public/RealityEngine/Reflection/EngineTypes.h
        Public/RealityEngine/Project/GameWindowSettings.h
        Public/RealityEngine/Project/ProjectSettings.h
        Public/RealityEngine/RenderBridge/MaterialParameters.h
        Public/RealityEngine/RenderBridge/MeshComponent.h
        Public/RealityEngine/RenderBridge/RenderAssets.h
        Public/RealityEngine/RenderBridge/RenderMeshInfo.h
        Public/RealityEngine/RenderBridge/SceneExtractor.h
        Public/RealityEngine/RenderBridge/SelectedComponent.h
        Public/RealityEngine/Scene/Entity.h
        Public/RealityEngine/Scene/FrameClock.h
        Public/RealityEngine/Scene/FrameTime.h
        Public/RealityEngine/Scene/GameLoop.h
        Public/RealityEngine/Scene/ISystem.h
        Public/RealityEngine/Scene/Registry.h
        Public/RealityEngine/Scene/SystemPhase.h
        Public/RealityEngine/Scene/SystemSchedule.h
        Public/RealityEngine/Scene/World.h
        Public/RealityEngine/Serialization/ComponentRegistry.h
        Public/RealityEngine/Serialization/ComponentTableData.h
        Public/RealityEngine/Serialization/ComponentType.h
        Public/RealityEngine/Serialization/EntityReference.h
        Public/RealityEngine/Serialization/PrefabInstanceComponent.h
        Public/RealityEngine/Serialization/PrefabInstanceData.h
        Public/RealityEngine/Serialization/PrefabLibrary.h
        Public/RealityEngine/Serialization/PrefabLinks.h
        Public/RealityEngine/Serialization/PrefabMemberComponent.h
        Public/RealityEngine/Serialization/PrefabOverrideData.h
        Public/RealityEngine/Serialization/PrefabOverrideKind.h
        Public/RealityEngine/Serialization/SceneContext.h
        Public/RealityEngine/Serialization/SceneData.h
        Public/RealityEngine/Serialization/SceneEntityData.h
        Public/RealityEngine/Serialization/SceneEntityId.h
        Public/RealityEngine/Serialization/SceneEntityIds.h
        Public/RealityEngine/Serialization/SceneError.h
        Public/RealityEngine/Serialization/SceneIdComponent.h
        Public/RealityEngine/Serialization/SceneLoader.h
        Public/RealityEngine/Serialization/SceneResult.h
        Public/RealityEngine/Serialization/SceneSaver.h
        Public/RealityEngine/Serialization/SceneSerializer.h
        Public/RealityEngine/Stats/FrameStats.h
        Public/RealityEngine/Stats/FrameStatsExchange.h
        Public/RealityEngine/Stats/StatsOverlay.h
        Public/RealityEngine/Transform/HierarchyComponent.h
        Public/RealityEngine/Transform/LayerMask.h
        Public/RealityEngine/Transform/LayerFile.h
        Public/RealityEngine/Transform/LayerRegistry.h
        Public/RealityEngine/Transform/Mobility.h
        Public/RealityEngine/Transform/ReparentMode.h
        Public/RealityEngine/Transform/Tag.h
        Public/RealityEngine/Transform/TagComponent.h
        Public/RealityEngine/Transform/TransformComponent.h
        Public/RealityEngine/Transform/TransformDesc.h
        Public/RealityEngine/Transform/TransformHierarchy.h
        Public/RealityEngine/Transform/TransformResult.h
        Public/RealityEngine/Transform/WorldTransformComponent.h
        Public/RealityEngine/Scene/NameComponent.h
        Public/RealityEngine/Serialization/FragmentPlace.h
        Public/RealityEngine/Serialization/FragmentPrefabLink.h
        Public/RealityEngine/Serialization/SceneFragment.h
        Public/RealityEngine/Serialization/SceneFragments.h
        Public/RealityEngine/Serialization/UnknownComponentData.h
        Public/RealityEngine/Serialization/UnknownDataComponent.h
        Public/RealityEngine/Transform/RootOrderComponent.h
        Public/RealityEngine/Transform/SiblingOrder.h
        Public/RealityEngine/Transform/TagNames.h
)
set_target_properties(RealityEngine PROPERTIES VERIFY_INTERFACE_HEADER_SETS ON)

target_include_directories(RealityEngine
    PUBLIC Public
    PRIVATE Private
)
target_compile_features(RealityEngine PUBLIC cxx_std_20)
reality_target_defaults(RealityEngine)

reality_link_layers(RealityEngine)

# PUBLIC: Registry.h includes it. Nobody else may, see RealityLayers.cmake.
find_package(EnTT CONFIG REQUIRED)
target_link_libraries(RealityEngine PUBLIC EnTT::EnTT)

# PRIVATE: no public header includes it. The editor and the applications also use it, see RealityLayers.cmake.
find_package(imgui CONFIG REQUIRED)
target_link_libraries(RealityEngine PRIVATE imgui::imgui)
