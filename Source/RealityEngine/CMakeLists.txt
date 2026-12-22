add_library(RealityEngine STATIC
    Private/Camera/CameraOptics.cpp
    Private/Camera/FreeCameraSystem.cpp
    Private/Reflection/EngineTypes.cpp
    Private/RenderBridge/RenderAssets.cpp
    Private/RenderBridge/SceneExtractor.cpp
    Private/Scene/FrameClock.cpp
    Private/Scene/GameLoop.cpp
    Private/Scene/SceneLog.cpp
    Private/Scene/SystemSchedule.cpp
    Private/Scene/World.cpp
    Private/Transform/LayerRegistry.cpp
    Private/Transform/TagComponent.cpp
    Private/Transform/TransformComponent.cpp
    Private/Transform/TransformHierarchy.cpp
)

# As a header set so that CMake can check that each header compiles on its own. Not part of the default build:
#   cmake --build --preset <preset> --target RealityEngine_verify_interface_header_sets
target_sources(RealityEngine
    PUBLIC FILE_SET HEADERS
    BASE_DIRS Public
    FILES
        Public/RealityEngine/Camera/CameraComponent.h
        Public/RealityEngine/Camera/CameraOptics.h
        Public/RealityEngine/Camera/FreeCameraSystem.h
        Public/RealityEngine/Environment/EnvironmentComponent.h
        Public/RealityEngine/Light/DirectionalLightComponent.h
        Public/RealityEngine/Reflection/EngineTypes.h
        Public/RealityEngine/RenderBridge/MeshComponent.h
        Public/RealityEngine/RenderBridge/RenderAssets.h
        Public/RealityEngine/RenderBridge/RenderMeshInfo.h
        Public/RealityEngine/RenderBridge/SceneExtractor.h
        Public/RealityEngine/Scene/Entity.h
        Public/RealityEngine/Scene/FrameClock.h
        Public/RealityEngine/Scene/FrameTime.h
        Public/RealityEngine/Scene/GameLoop.h
        Public/RealityEngine/Scene/ISystem.h
        Public/RealityEngine/Scene/Registry.h
        Public/RealityEngine/Scene/SystemPhase.h
        Public/RealityEngine/Scene/SystemSchedule.h
        Public/RealityEngine/Scene/World.h
        Public/RealityEngine/Transform/HierarchyComponent.h
        Public/RealityEngine/Transform/LayerMask.h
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
