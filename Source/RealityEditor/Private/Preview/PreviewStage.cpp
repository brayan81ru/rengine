#include <RealityEditor/Preview/PreviewStage.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Math/WorldTransform.h>
#include <RealityEngine/Camera/CameraOptics.h>
#include <RealityEngine/Environment/EnvironmentComponent.h>
#include <RealityEngine/Light/DirectionalLightComponent.h>
#include <RealityEngine/RenderBridge/MeshComponent.h>
#include <RealityEngine/Scene/World.h>

#include <glm/gtc/quaternion.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <variant>

namespace reality::editor
{
namespace
{

core::CVar<std::string> CVarSky("sys.Editor.Preview.Sky", "Engine/Sky/DefaultSky.dds",
                                "Sky texture of the previews of assets. Empty: a sky of a single color.");
core::CVar<float> CVarSkyIntensity("sys.Editor.Preview.SkyIntensity", 9000.0f,
                                   "Luminance of a texel of value 1 of the sky of the previews, cd/m2.");
core::CVar<float> CVarSunIlluminance("sys.Editor.Preview.SunIlluminance", 60000.0f,
                                     "Illuminance of the Sun of the previews, lux.");
core::CVar<float> CVarEv100("sys.Editor.Preview.Ev100", 15.0f, "Exposure of the previews, EV100.");
core::CVar<float> CVarGround("sys.Editor.Preview.GroundSize", 12.0f,
                             "Side of the ground of the previews, meters: at least this, of 12, 48, 192 or 768. It grows with large "
                             "assets.");

// Content/Generators/generate_preview_ground.py. Each one has a repeat of the texture per meter, which a scale would stretch.
constexpr std::array<int, 4> kGroundSizes{12, 48, 192, 768};

constexpr float kLift = 0.001f; // Meters over the ground, so that a flat asset does not fight with it.

// In the folder of sys.Editor.Primitives, which the menu Create also uses.
core::AssetId Primitive(const char* name)
{
    std::string folder = "Editor/Primitives";
    if (const core::ICVar* const cvar = core::CVarRegistry::Get().Find("sys.Editor.Primitives"))
    {
        folder = std::get<std::string>(cvar->GetValue());
    }
    return core::AssetId::FromPath(folder + "/" + name + ".rmesh");
}

// The smallest one that is large enough, or the largest one.
core::AssetId GetGround(float size)
{
    const auto found = std::ranges::find_if(kGroundSizes, [size](int side) { return static_cast<float>(side) >= size; });
    const int side = found != kGroundSizes.end() ? *found : kGroundSizes.back();
    return core::AssetId::FromPath("Engine/Preview/Ground" + std::to_string(side) + ".rmesh");
}

glm::dquat Rotation(double yaw, double pitch)
{
    return glm::angleAxis(glm::radians(yaw), glm::dvec3(0.0, 1.0, 0.0))
        * glm::angleAxis(glm::radians(pitch), glm::dvec3(1.0, 0.0, 0.0));
}

engine::Entity AddEntity(engine::World& world)
{
    const engine::Entity entity = world.Create();
    // Cannot fail: a new entity without parent.
    static_cast<void>(world.GetTransforms().Add(entity, {}));
    return entity;
}

} // namespace

PreviewStage::PreviewStage()
    : m_world(std::make_unique<engine::World>())
    , m_subject(AddEntity(*m_world))
    , m_ground(AddEntity(*m_world))
    , m_sun(AddEntity(*m_world))
    , m_sky(m_world->Create())
    , m_bounds(glm::vec3(-0.5f, 0.0f, -0.5f), glm::vec3(0.5f, 1.0f, 0.5f))
{
    engine::Registry& registry = m_world->GetRegistry();
    registry.emplace<engine::MeshComponent>(m_subject);
    registry.emplace<engine::MeshComponent>(m_ground); // Without material: the grid of the engine.
    registry.emplace<engine::DirectionalLightComponent>(m_sun);
    registry.emplace<engine::EnvironmentComponent>(m_sky);
    m_skySubscription =
        core::CVarRegistry::Get().Subscribe(CVarSky, [this](const core::ICVar&) { m_isSkyStale = true; });
    Place(m_bounds);
    Update();
}

PreviewStage::~PreviewStage() = default;

void PreviewStage::ShowMaterial(core::AssetId material)
{
    m_material = material;
    engine::MeshComponent& mesh = m_world->GetRegistry().get<engine::MeshComponent>(m_subject);
    glm::vec3 min(-0.5f);
    glm::vec3 max(0.5f);
    const char* name = "Sphere";
    double pitch = 0.0;
    switch (m_settings.m_shape)
    {
    case PreviewShape::Cube: name = "Cube"; break;
    case PreviewShape::Plane:
        // Standing, facing the camera.
        name = "Plane";
        pitch = 90.0;
        min.z = -kLift;
        max.z = kLift;
        break;
    case PreviewShape::Capsule:
        name = "Capsule";
        min.y = -1.0f;
        max.y = 1.0f;
        break;
    case PreviewShape::Sphere:
    case PreviewShape::Count: break;
    }
    mesh.m_mesh = Primitive(name);
    mesh.m_materials.assign(1, material);
    static_cast<void>(m_world->GetTransforms().SetLocal(m_subject, {.m_rotation = Rotation(0.0, pitch)}));
    Place(core::Aabb(min, max));
}

void PreviewStage::ShowMesh(core::AssetId asset, const core::Aabb& bounds)
{
    REALITY_ASSERT(!bounds.IsEmpty());
    m_material = {};
    engine::MeshComponent& mesh = m_world->GetRegistry().get<engine::MeshComponent>(m_subject);
    if (mesh.m_mesh != asset)
    {
        mesh.m_mesh = asset;
        mesh.m_materials.clear();
    }
    static_cast<void>(m_world->GetTransforms().SetLocal(m_subject, {}));
    Place(bounds);
}

void PreviewStage::SetMeshMaterial(std::size_t slot, core::AssetId material)
{
    std::vector<core::AssetId>& materials = m_world->GetRegistry().get<engine::MeshComponent>(m_subject).m_materials;
    materials.resize(std::max(materials.size(), slot + 1));
    materials[slot] = material;
}

// bounds: of the subject as it is turned, around its origin.
void PreviewStage::Place(const core::Aabb& bounds)
{
    engine::TransformHierarchy& transforms = m_world->GetTransforms();
    transforms.Update();
    const glm::vec3 center = bounds.GetCenter();
    const glm::vec3 offset(-center.x, kLift - bounds.GetMin().y, -center.z);
    core::WorldTransform local = transforms.GetWorld(m_subject);
    local.m_position = glm::dvec3(offset);
    static_cast<void>(transforms.SetLocal(m_subject, local));
    m_bounds = core::Aabb(bounds.GetMin() + offset, bounds.GetMax() + offset);

    const glm::vec3 extents = bounds.GetExtents();
    const float size = std::max(CVarGround.Get(), 8.0f * std::max(extents.x, extents.z));
    m_world->GetRegistry().get<engine::MeshComponent>(m_ground).m_mesh = GetGround(size);
}

void PreviewStage::SetSettings(const PreviewSettings& settings)
{
    if (settings == m_settings)
    {
        return;
    }
    const bool isShapeChanged = settings.m_shape != m_settings.m_shape;
    m_settings = settings;
    if (isShapeChanged && IsMaterial())
    {
        ShowMaterial(m_material);
    }
}

void PreviewStage::Update()
{
    engine::Registry& registry = m_world->GetRegistry();
    registry.get<engine::MeshComponent>(m_ground).m_isVisible = m_settings.m_isGroundVisible;

    auto& sun = registry.get<engine::DirectionalLightComponent>(m_sun);
    sun.m_illuminance = m_settings.m_isSunVisible ? std::max(CVarSunIlluminance.Get(), 0.0f) : 0.0f;
    sun.m_castShadows = m_settings.m_isSunVisible;
    const glm::dquat rotation = Rotation(m_settings.m_lightYaw, m_settings.m_lightPitch);
    if (m_world->GetTransforms().GetWorld(m_sun).m_rotation != rotation)
    {
        static_cast<void>(m_world->GetTransforms().SetLocal(m_sun, {.m_rotation = rotation}));
    }

    auto& sky = registry.get<engine::EnvironmentComponent>(m_sky);
    if (m_isSkyStale)
    {
        m_isSkyStale = false;
        const std::string path = CVarSky.Get();
        sky.m_skyTexture = path.empty() ? core::AssetId{} : core::AssetId::FromPath(path);
    }
    sky.m_skyIntensity = std::max(CVarSkyIntensity.Get(), 0.0f);
    // The sky turns with the Sun.
    sky.m_skyRotation = m_settings.m_lightYaw - PreviewSettings{}.m_lightYaw;
    m_world->GetTransforms().Update();
}

engine::CameraComponent PreviewStage::GetOptics() const
{
    engine::CameraComponent optics;
    // Positive stops are brighter: a lower EV100. With f/16 and ISO 100, EV100 = log2(256 / shutter).
    const float ev100 = CVarEv100.Get() - m_settings.m_exposureStops;
    optics.m_shutterSpeed = std::clamp(256.0f * std::exp2(-ev100), engine::CameraOptics::kMinShutterSpeed,
                                       engine::CameraOptics::kMaxShutterSpeed);
    optics.m_nearPlane = 0.01f;
    return optics;
}

} // namespace reality::editor
