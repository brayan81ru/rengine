#include <RealityEngine/Reflection/EngineTypes.h>

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/WorldTransform.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/LightUnit.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Serialization/ComponentRegistry.h>
#include <RealityEngine/Serialization/EntityReference.h>
#include <RealityEngine/Serialization/SceneEntityId.h>
#include <RealityEngine/Serialization/SceneSerializer.h>
#include <RealityEngine/Transform/Mobility.h>
#include <RealityEngine/Transform/Tag.h>
#include <RealityEngine/Transform/TagComponent.h>
#include <RealityEngine/Transform/TransformComponent.h>

namespace reality::engine
{

void EngineTypes::Register(core::TypeRegistry& registry)
{
    // Those used by a property go before it.
    core::TypeBuilder<core::AssetId>(registry, "AssetId").Property<&core::AssetId::m_value>("Value");
    core::TypeBuilder<core::WorldTransform>(registry, "WorldTransform")
        .Property<&core::WorldTransform::m_position>("Position")
        .Property<&core::WorldTransform::m_rotation>("Rotation")
        .Property<&core::WorldTransform::m_scale>("Scale");
    core::EnumBuilder<Mobility>(registry, "Mobility")
        .Value("Static", Mobility::Static)
        .Value("Stationary", Mobility::Stationary)
        .Value("Movable", Mobility::Movable);
    core::EnumBuilder<LightUnit>(registry, "LightUnit")
        .Value("Lumen", LightUnit::Lumen)
        .Value("Candela", LightUnit::Candela);
    core::TypeBuilder<Tag>(registry, "Tag").Property<&Tag::m_value>("Value");
    core::TypeBuilder<SceneEntityId>(registry, "SceneEntityId").Property<&SceneEntityId::m_value>("Value");
    core::TypeBuilder<EntityReference>(registry, "EntityReference").Property<&EntityReference::m_id>("Id");

    TagComponent::RegisterType(registry);
    TransformComponent::RegisterType(registry);

    core::TypeBuilder<CameraComponent>(registry, "CameraComponent")
        .Property<&CameraComponent::m_aperture>("Aperture")
        .Property<&CameraComponent::m_shutterSpeed>("ShutterSpeed")
        .Property<&CameraComponent::m_sensitivity>("Sensitivity")
        .Property<&CameraComponent::m_focalLength>("FocalLength")
        .Property<&CameraComponent::m_sensorHeight>("SensorHeight")
        .Property<&CameraComponent::m_focusDistance>("FocusDistance")
        .Property<&CameraComponent::m_nearPlane>("NearPlane");
    core::TypeBuilder<DirectionalLightComponent>(registry, "DirectionalLightComponent")
        .Property<&DirectionalLightComponent::m_color>("Color")
        .Property<&DirectionalLightComponent::m_illuminance>("Illuminance")
        .Property<&DirectionalLightComponent::m_angularRadius>("AngularRadius")
        .Property<&DirectionalLightComponent::m_castShadows>("CastShadows");
    core::TypeBuilder<PointLightComponent>(registry, "PointLightComponent")
        .Property<&PointLightComponent::m_color>("Color")
        .Property<&PointLightComponent::m_intensity>("Intensity")
        .Property<&PointLightComponent::m_unit>("Unit")
        .Property<&PointLightComponent::m_range>("Range")
        .Property<&PointLightComponent::m_sourceRadius>("SourceRadius")
        .Property<&PointLightComponent::m_maxDistance>("MaxDistance")
        .Property<&PointLightComponent::m_maxShadowDistance>("MaxShadowDistance")
        .Property<&PointLightComponent::m_castShadows>("CastShadows");
    core::TypeBuilder<SpotLightComponent>(registry, "SpotLightComponent")
        .Property<&SpotLightComponent::m_color>("Color")
        .Property<&SpotLightComponent::m_intensity>("Intensity")
        .Property<&SpotLightComponent::m_unit>("Unit")
        .Property<&SpotLightComponent::m_range>("Range")
        .Property<&SpotLightComponent::m_sourceRadius>("SourceRadius")
        .Property<&SpotLightComponent::m_maxDistance>("MaxDistance")
        .Property<&SpotLightComponent::m_maxShadowDistance>("MaxShadowDistance")
        .Property<&SpotLightComponent::m_innerAngle>("InnerAngle")
        .Property<&SpotLightComponent::m_outerAngle>("OuterAngle")
        .Property<&SpotLightComponent::m_isFocused>("IsFocused")
        .Property<&SpotLightComponent::m_castShadows>("CastShadows");
    core::TypeBuilder<EnvironmentComponent>(registry, "EnvironmentComponent")
        .Property<&EnvironmentComponent::m_skyTexture>("SkyTexture")
        .Property<&EnvironmentComponent::m_skyColor>("SkyColor")
        .Property<&EnvironmentComponent::m_skyIntensity>("SkyIntensity")
        .Property<&EnvironmentComponent::m_skyRotation>("SkyRotation");
    core::TypeBuilder<MeshComponent>(registry, "MeshComponent")
        .Property<&MeshComponent::m_mesh>("Mesh")
        .Property<&MeshComponent::m_materials>("Materials")
        .Property<&MeshComponent::m_isVisible>("IsVisible")
        .Property<&MeshComponent::m_castShadows>("CastShadows");

    SceneSerializer::RegisterTypes(registry);
}

void EngineTypes::RegisterComponents(ComponentRegistry& components, core::TypeRegistry& registry)
{
    components.Register<CameraComponent>(registry);
    components.Register<DirectionalLightComponent>(registry);
    components.Register<EnvironmentComponent>(registry);
    components.Register<MeshComponent>(registry);
    components.Register<PointLightComponent>(registry);
    components.Register<SpotLightComponent>(registry);
    components.Register<TagComponent>(registry);
}

} // namespace reality::engine
