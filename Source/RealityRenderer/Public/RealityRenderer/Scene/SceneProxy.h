#pragma once

#include <RealityCore/DebugDraw/DebugDrawData.h>
#include <RealityCore/Formats/AssetId.h>
#include <RealityRenderer/Scene/CameraProxy.h>
#include <RealityRenderer/Scene/DirectionalLightProxy.h>
#include <RealityRenderer/Scene/EnvironmentProxy.h>
#include <RealityRenderer/Scene/MeshProxy.h>
#include <RealityRenderer/Scene/PunctualLightProxy.h>
#include <RealityRenderer/Scene/SceneAssetUpdates.h>
#include <RealityRenderer/Scene/SceneViewSettings.h>
#include <RealityRenderer/UI/UiProxy.h>

#include <optional>
#include <vector>

namespace reality::renderer
{

// Everything that the renderer knows of the scene in a frame: a copy, without pointers to the game. RealityEngine
// fills it, see its SceneExtractor; this module does not know where it comes from.
//
// It goes through a rendercore::ProxyBuffer<SceneProxy>, which gives the rules of ownership, lifetime and threads.
// Positions are in double and in world space. RelativeScene converts them on the Render Thread.
struct SceneProxy
{
    std::optional<CameraProxy> camera; // Without it, there is nothing to draw. The assets must be applied anyway.
    SceneViewSettings view{}; // SceneExtractor leaves the defaults: who asks for something else writes it after.
    std::vector<MeshProxy> meshes; // In any order, but the same in every run.
    std::vector<core::AssetId> materials; // See MeshProxy. Zero: the default material of the engine.
    std::vector<DirectionalLightProxy> directionalLights;
    std::vector<PunctualLightProxy> punctualLights;
    std::optional<EnvironmentProxy> environment; // Without it, the sky is black and gives no light.
    SceneAssetUpdates assets;

    core::DebugDrawData debugDraw; // Gizmos and helpers. The application copies it, see core::DebugDrawQueue.
    UiProxy ui; // It needs no camera: see SceneRenderer::AddUiPass.

    // Keeps the memory of the vectors, so that filling it again allocates nothing.
    void Clear() noexcept
    {
        camera.reset();
        view = {};
        meshes.clear();
        materials.clear();
        directionalLights.clear();
        punctualLights.clear();
        environment.reset();
        assets.Clear();
        debugDraw.Clear();
        ui.Clear();
    }
};

} // namespace reality::renderer
