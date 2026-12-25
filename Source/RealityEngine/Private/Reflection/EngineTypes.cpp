#include <RealityEngine/Reflection/EngineTypes.h>

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/WorldTransform.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Camera/CameraOptics.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/Light/LightUnit.h>
#include <RealityEngine/Light/PointLightComponent.h>
#include <RealityEngine/Light/PunctualPhotometry.h>
#include <RealityEngine/Light/SpotLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/NameComponent.h>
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
        .Property<&core::WorldTransform::m_position>("Position",
            {{"DisplayName", "Position"}, {"Tooltip", "Relative to the parent."}, {"Unit", "m"}, {"Step", 0.01}})
        .Property<&core::WorldTransform::m_rotation>("Rotation",
            {{"DisplayName", "Rotation"}, {"Tooltip", "Relative to the parent."}})
        .Property<&core::WorldTransform::m_scale>("Scale",
            {{"DisplayName", "Scale"}, {"Tooltip", "Relative to the parent."}, {"Step", 0.01}});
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

    core::TypeBuilder<NameComponent>(registry, "NameComponent")
        .Meta("DisplayName", "Name")
        .Meta("Tooltip", "What people call the entity.")
        .Meta("Category", "General")
        .Property<&NameComponent::m_name>("Name",
            {{"DisplayName", "Name"}, {"Tooltip", "Neither unique nor an identity."}});
    TagComponent::RegisterType(registry);
    TransformComponent::RegisterType(registry);

    core::TypeBuilder<CameraComponent>(registry, "CameraComponent")
        .Meta("DisplayName", "Camera")
        .Meta("Tooltip", "A physical camera that looks along -Z.")
        .Meta("Category", "Rendering")
        .Property<&CameraComponent::m_aperture>("Aperture",
            {{"DisplayName", "Aperture"}, {"Tooltip", "Size of the lens opening, in f-stops."}, {"Min", static_cast<double>(CameraOptics::kMinAperture)}, {"Max", static_cast<double>(CameraOptics::kMaxAperture)}, {"Step", 0.1}})
        .Property<&CameraComponent::m_shutterSpeed>("ShutterSpeed",
            {{"DisplayName", "Shutter Speed"}, {"Tooltip", "Exposure time."}, {"Min", static_cast<double>(CameraOptics::kMinShutterSpeed)}, {"Max", static_cast<double>(CameraOptics::kMaxShutterSpeed)}, {"Unit", "s"}, {"Step", 0.001}})
        .Property<&CameraComponent::m_sensitivity>("Sensitivity",
            {{"DisplayName", "ISO"}, {"Tooltip", "Sensitivity of the sensor."}, {"Min", static_cast<double>(CameraOptics::kMinSensitivity)}, {"Max", static_cast<double>(CameraOptics::kMaxSensitivity)}, {"Step", 1.0}})
        .Property<&CameraComponent::m_focalLength>("FocalLength",
            {{"DisplayName", "Focal Length"}, {"Tooltip", "With the sensor height, gives the vertical field of view."}, {"Min", static_cast<double>(CameraOptics::kMinFocalLength)}, {"Unit", "mm"}, {"Step", 0.1}})
        .Property<&CameraComponent::m_sensorHeight>("SensorHeight",
            {{"DisplayName", "Sensor Height"}, {"Tooltip", "Height of the sensor."}, {"Min", static_cast<double>(CameraOptics::kMinSensorHeight)}, {"Unit", "mm"}, {"Step", 0.1}})
        .Property<&CameraComponent::m_focusDistance>("FocusDistance",
            {{"DisplayName", "Focus Distance"}, {"Tooltip", "Distance in focus, for the depth of field."}, {"Min", 0.0}, {"Unit", "m"}})
        .Property<&CameraComponent::m_nearPlane>("NearPlane",
            {{"DisplayName", "Near Plane"}, {"Tooltip", "Nothing closer is drawn."}, {"Min", static_cast<double>(CameraOptics::kMinNearPlane)}, {"Unit", "m"}});
    core::TypeBuilder<DirectionalLightComponent>(registry, "DirectionalLightComponent")
        .Meta("DisplayName", "Directional Light")
        .Meta("Tooltip", "A distant light with parallel rays, such as the Sun.")
        .Meta("Category", "Lights")
        .Property<&DirectionalLightComponent::m_color>("Color",
            {{"DisplayName", "Color"}, {"Tooltip", "Linear color that multiplies the intensity."}, {"Color", true}})
        .Property<&DirectionalLightComponent::m_illuminance>("Illuminance",
            {{"DisplayName", "Illuminance"}, {"Tooltip", "On a surface that faces the light."}, {"Min", 0.0}, {"Unit", "lx"}, {"Step", 100.0}})
        .Property<&DirectionalLightComponent::m_angularRadius>("AngularRadius",
            {{"DisplayName", "Angular Radius"}, {"Tooltip", "Half of what the disc covers in the sky."}, {"Min", static_cast<double>(DirectionalLightComponent::kMinAngularRadius)}, {"Max", static_cast<double>(DirectionalLightComponent::kMaxAngularRadius)}, {"Unit", "\xC2\xB0"}})
        .Property<&DirectionalLightComponent::m_castShadows>("CastShadows",
            {{"DisplayName", "Cast Shadows"}, {"Tooltip", "Whether this light casts shadows."}});
    core::TypeBuilder<PointLightComponent>(registry, "PointLightComponent")
        .Meta("DisplayName", "Point Light")
        .Meta("Tooltip", "A light that emits in every direction.")
        .Meta("Category", "Lights")
        .Property<&PointLightComponent::m_color>("Color",
            {{"DisplayName", "Color"}, {"Tooltip", "Linear color that multiplies the intensity."}, {"Color", true}})
        .Property<&PointLightComponent::m_intensity>("Intensity",
            {{"DisplayName", "Intensity"}, {"Tooltip", "Power in the unit below. 0 turns the light off."}, {"Min", 0.0}, {"Step", 1.0}})
        .Property<&PointLightComponent::m_unit>("Unit",
            {{"DisplayName", "Intensity Unit"}, {"Tooltip", "Lumens or candelas."}})
        .Property<&PointLightComponent::m_range>("Range",
            {{"DisplayName", "Range"}, {"Tooltip", "Distance where the light fades to zero. 0 turns it off."}, {"Min", 0.0}, {"Unit", "m"}})
        .Property<&PointLightComponent::m_sourceRadius>("SourceRadius",
            {{"DisplayName", "Source Radius"}, {"Tooltip", "Radius of the emitter: size of the shadow penumbras."}, {"Min", 0.0}, {"Unit", "m"}, {"Step", 0.001}})
        .Property<&PointLightComponent::m_maxDistance>("MaxDistance",
            {{"DisplayName", "Max Distance"}, {"Tooltip", "Distance from the camera where the light is gone. 0: no limit."}, {"Min", 0.0}, {"Unit", "m"}})
        .Property<&PointLightComponent::m_maxShadowDistance>("MaxShadowDistance",
            {{"DisplayName", "Max Shadow Distance"}, {"Tooltip", "Distance from the camera where its shadow is gone. 0: no limit."}, {"Min", 0.0}, {"Unit", "m"}})
        .Property<&PointLightComponent::m_castShadows>("CastShadows",
            {{"DisplayName", "Cast Shadows"}, {"Tooltip", "Whether this light casts shadows."}});
    core::TypeBuilder<SpotLightComponent>(registry, "SpotLightComponent")
        .Meta("DisplayName", "Spot Light")
        .Meta("Tooltip", "A light that emits in a cone along -Z.")
        .Meta("Category", "Lights")
        .Property<&SpotLightComponent::m_color>("Color",
            {{"DisplayName", "Color"}, {"Tooltip", "Linear color that multiplies the intensity."}, {"Color", true}})
        .Property<&SpotLightComponent::m_intensity>("Intensity",
            {{"DisplayName", "Intensity"}, {"Tooltip", "Power in the unit below. 0 turns the light off."}, {"Min", 0.0}, {"Step", 1.0}})
        .Property<&SpotLightComponent::m_unit>("Unit",
            {{"DisplayName", "Intensity Unit"}, {"Tooltip", "Lumens or candelas."}})
        .Property<&SpotLightComponent::m_range>("Range",
            {{"DisplayName", "Range"}, {"Tooltip", "Distance where the light fades to zero. 0 turns it off."}, {"Min", 0.0}, {"Unit", "m"}})
        .Property<&SpotLightComponent::m_sourceRadius>("SourceRadius",
            {{"DisplayName", "Source Radius"}, {"Tooltip", "Radius of the emitter: size of the shadow penumbras."}, {"Min", 0.0}, {"Unit", "m"}, {"Step", 0.001}})
        .Property<&SpotLightComponent::m_maxDistance>("MaxDistance",
            {{"DisplayName", "Max Distance"}, {"Tooltip", "Distance from the camera where the light is gone. 0: no limit."}, {"Min", 0.0}, {"Unit", "m"}})
        .Property<&SpotLightComponent::m_maxShadowDistance>("MaxShadowDistance",
            {{"DisplayName", "Max Shadow Distance"}, {"Tooltip", "Distance from the camera where its shadow is gone. 0: no limit."}, {"Min", 0.0}, {"Unit", "m"}})
        .Property<&SpotLightComponent::m_innerAngle>("InnerAngle",
            {{"DisplayName", "Inner Angle"}, {"Tooltip", "Full light inside of it, from the axis of the cone."}, {"Min", static_cast<double>(PunctualPhotometry::kMinSpotAngle)}, {"Max", static_cast<double>(PunctualPhotometry::kMaxSpotAngle)}, {"Unit", "\xC2\xB0"}, {"Step", 0.25}})
        .Property<&SpotLightComponent::m_outerAngle>("OuterAngle",
            {{"DisplayName", "Outer Angle"}, {"Tooltip", "No light outside of it, from the axis of the cone."}, {"Min", static_cast<double>(PunctualPhotometry::kMinSpotAngle)}, {"Max", static_cast<double>(PunctualPhotometry::kMaxSpotAngle)}, {"Unit", "\xC2\xB0"}, {"Step", 0.25}})
        .Property<&SpotLightComponent::m_isFocused>("IsFocused",
            {{"DisplayName", "Focused"}, {"Tooltip", "The lumens go into the cone: a narrower one is brighter."}, {"EnabledIf", "Unit=Lumen"}})
        .Property<&SpotLightComponent::m_castShadows>("CastShadows",
            {{"DisplayName", "Cast Shadows"}, {"Tooltip", "Whether this light casts shadows."}});
    core::TypeBuilder<EnvironmentComponent>(registry, "EnvironmentComponent")
        .Meta("DisplayName", "Environment")
        .Meta("Tooltip", "The sky of the scene and its light.")
        .Meta("Category", "Environment")
        .Property<&EnvironmentComponent::m_skyTexture>("SkyTexture",
            {{"DisplayName", "Sky Texture"}, {"Tooltip", "Equirectangular HDR image. None: a single color."}, {"AssetType", "Texture"}})
        .Property<&EnvironmentComponent::m_skyColor>("SkyColor",
            {{"DisplayName", "Sky Color"}, {"Tooltip", "Linear color that multiplies the sky."}, {"Color", true}})
        .Property<&EnvironmentComponent::m_skyIntensity>("SkyIntensity",
            {{"DisplayName", "Sky Intensity"}, {"Tooltip", "Multiplies the texels, in cd/m2."}, {"Min", 0.0}, {"Step", 100.0}})
        .Property<&EnvironmentComponent::m_skyRotation>("SkyRotation",
            {{"DisplayName", "Sky Rotation"}, {"Tooltip", "Around +Y, counterclockwise seen from above."}, {"Unit", "\xC2\xB0"}, {"Step", 1.0}});
    core::TypeBuilder<MeshComponent>(registry, "MeshComponent")
        .Meta("DisplayName", "Mesh")
        .Meta("Tooltip", "Draws a mesh where the entity is.")
        .Meta("Category", "Rendering")
        .Property<&MeshComponent::m_mesh>("Mesh",
            {{"DisplayName", "Mesh"}, {"Tooltip", "The mesh to draw."}, {"AssetType", "Mesh"}})
        .Property<&MeshComponent::m_materials>("Materials",
            {{"DisplayName", "Materials"}, {"Tooltip", "Replace those of the mesh, by slot."}, {"AssetType", "Material"}})
        .Property<&MeshComponent::m_isVisible>("IsVisible",
            {{"DisplayName", "Visible"}, {"Tooltip", "Whether it is drawn."}})
        .Property<&MeshComponent::m_castShadows>("CastShadows",
            {{"DisplayName", "Cast Shadows"}, {"Tooltip", "Whether it casts shadows."}});

    SceneSerializer::RegisterTypes(registry);
}

void EngineTypes::RegisterComponents(ComponentRegistry& components, core::TypeRegistry& registry)
{
    components.Register<CameraComponent>(registry);
    components.Register<DirectionalLightComponent>(registry);
    components.Register<EnvironmentComponent>(registry);
    components.Register<MeshComponent>(registry);
    components.Register<NameComponent>(registry);
    components.Register<PointLightComponent>(registry);
    components.Register<SpotLightComponent>(registry);
    components.Register<TagComponent>(registry);
}

} // namespace reality::engine
