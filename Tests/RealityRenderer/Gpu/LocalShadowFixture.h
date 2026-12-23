#pragma once

#include "ShadowFixture.h"

#include "Shadows/LocalShadows.h"

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

// As ShadowFixture, for the point and spot lights of the scene: what a point sees of one of them, from
// Shaders/Test/LocalShadowTest.hlsl. The camera has the focal length of 1080p, whatever its image is.
struct LocalShadowFixture : ShadowFixture
{
    static constexpr float kFocalPixels = 1260.0f;

    struct LocalPoint
    {
        glm::dvec3 position{0.0};
        glm::vec3 normal{0.0f, 1.0f, 0.0f};
        std::uint32_t light = 0; // Place in SceneProxy::punctualLights.
    };

    // LocalShadowTestResult of the shader.
    struct LocalResult
    {
        float visibility = 0.0f; // 1 without a shadow.
        float penumbra = 0.0f;
        std::uint32_t side = 0; // Texels of its map. 0 without one.
        float previousBlend = 0.0f;
    };

    explicit LocalShadowFixture(reality::rhi::Device& usedDevice);
    ~LocalShadowFixture();

    // Static, white, of 1 candela.
    reality::renderer::PunctualLightProxy& AddPoint(const glm::dvec3& position, float range, float sourceRadius = 0.0f);
    reality::renderer::PunctualLightProxy& AddSpot(const glm::dvec3& position, const glm::dvec3& direction, float range,
                                                   double halfAngleDegrees, float sourceRadius = 0.0f);

    // Runs a frame, with the maps that it draws, and evaluates the points, at least one.
    std::vector<LocalResult> EvaluateLocal(std::span<const LocalPoint> points);

    const reality::renderer::LocalShadows::Stats& GetLocalStats() const { return localShadows->GetStats(); }

    std::unique_ptr<reality::renderer::LocalShadows> localShadows;
    nvrhi::BindingLayoutHandle localLayout;
    nvrhi::ComputePipelineHandle localPipeline;
    std::uint64_t nextLightId = 1;
};
