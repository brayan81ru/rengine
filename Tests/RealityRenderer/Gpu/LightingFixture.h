#pragma once

#include "RendererFixture.h"

#include <RealityCore/Math/Glm.h>
#include <RealityRenderer/Renderer/TonemapMode.h>
#include <RealityRenderer/Scene/DirectionalLightProxy.h>

#include <cstddef>
#include <cstdint>
#include <vector>

// The light of each pixel of a SceneRenderer, with linear tone mapping.
struct LightingFixture : RendererFixture
{
    explicit LightingFixture(reality::rhi::Device& usedDevice, std::uint32_t size = 64,
                             RegisterShaders registerShaders = nullptr);

    void RenderLight(reality::renderer::TonemapMode mode = reality::renderer::TonemapMode::Linear);

    glm::dvec3 At(std::uint32_t x, std::uint32_t y) const;
    glm::dvec3 AtCenter() const { return At(target->getDesc().width / 2, target->getDesc().height / 2); }

    reality::renderer::DirectionalLightProxy& AddLight(const glm::vec3& toLight, float illuminance);
    void SetExposure(double exposure);

    static double FromSrgb(double code);
    // The nearest value that an 8-bit channel of the G-buffer has, so that storing it changes nothing: with a
    // roughness of 0.1, half a code is 14 % of the luminance.
    static double Quantize(double value);
    // The largest one of the channels.
    static double RelativeError(const glm::dvec3& value, const glm::dvec3& expected);

    std::vector<std::byte> bytes;
};
