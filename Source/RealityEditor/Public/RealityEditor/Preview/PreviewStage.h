#pragma once

#include <RealityCore/CVar/CVarSubscription.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Math/Aabb.h>
#include <RealityEditor/Preview/PreviewSettings.h>
#include <RealityEngine/Camera/CameraComponent.h>
#include <RealityEngine/Scene/Entity.h>

#include <cstddef>
#include <memory>

namespace reality::engine
{
class World;
}

namespace reality::editor
{

// The small scene where an asset is seen: a sky, a Sun, a ground and the asset, standing on it. A World of its own, with the
// components of any other, so that what draws it is the renderer of the game and there is nothing to imitate. It never
// touches the scene that is being edited. As the preview stage of the previous editor of the author (C) Brayan Rivas.
//
// Documents and thumbnails (Ticket E.23) use the same one.
//
// Ownership: the document. Threads: the Game Thread.
class PreviewStage
{
public:
    PreviewStage(); // Empty, with the default settings.
    ~PreviewStage();

    PreviewStage(const PreviewStage&) = delete;
    PreviewStage& operator=(const PreviewStage&) = delete;

    void ShowMaterial(core::AssetId material); // On PreviewSettings::m_shape.
    void ShowMesh(core::AssetId mesh, const core::Aabb& bounds); // bounds: RenderMeshInfo::bounds, not empty.
    bool IsMaterial() const noexcept { return m_material.m_value != 0; } // Shows ShowMaterial, not ShowMesh.

    // Replaces the material of a slot of the mesh, such as while another one is being chosen. Zero: the one of the mesh.
    void SetMeshMaterial(std::size_t slot, core::AssetId material);

    // Costs nothing if they are the same.
    void SetSettings(const PreviewSettings& settings);
    const PreviewSettings& GetSettings() const noexcept { return m_settings; }

    // Once per frame, before the extraction: the CVars of the stage and the hierarchy.
    void Update();

    const engine::World& GetWorld() const noexcept { return *m_world; }

    const core::Aabb& GetBounds() const noexcept { return m_bounds; } // Of the asset, where it is. To frame it.
    engine::CameraComponent GetOptics() const; // With the exposure of the settings.

private:
    void Place(const core::Aabb& bounds); // The subject, standing on the ground, and the ground.

    std::unique_ptr<engine::World> m_world;
    engine::Entity m_subject;
    engine::Entity m_ground;
    engine::Entity m_sun;
    engine::Entity m_sky;
    PreviewSettings m_settings;
    core::Aabb m_bounds;
    core::AssetId m_material{};
    bool m_isSkyStale = true; // A string CVar is not read in every frame.
    core::CVarSubscription m_skySubscription; // Last: its callback writes m_isSkyStale.
};

} // namespace reality::editor
