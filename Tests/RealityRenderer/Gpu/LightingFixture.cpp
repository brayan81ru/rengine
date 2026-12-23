#include "LightingFixture.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstring>

using namespace reality;

LightingFixture::LightingFixture(rhi::Device& usedDevice, std::uint32_t size, RegisterShaders registerShaders)
    : RendererFixture(usedDevice, nvrhi::Format::RGBA32_FLOAT, size, size, registerShaders)
{
}

void LightingFixture::RenderLight(renderer::TonemapMode mode)
{
    const ScopedCVar tonemap("r.Tonemap.Mode", static_cast<std::int32_t>(mode));
    bytes = RenderBytes(renderer::SceneDebugView::None);
}

glm::dvec3 LightingFixture::At(std::uint32_t x, std::uint32_t y) const
{
    glm::vec4 pixel(0.0f);
    std::memcpy(&pixel, bytes.data() + (std::size_t{y} * target->getDesc().width + x) * sizeof(pixel), sizeof(pixel));
    if (pixel.a != 1.0f)
    {
        CHECK(pixel.a == 1.0f);
    }
    // This format has no curve of its own, so the shader applied it.
    return {FromSrgb(pixel.r), FromSrgb(pixel.g), FromSrgb(pixel.b)};
}

renderer::DirectionalLightProxy& LightingFixture::AddLight(const glm::vec3& toLight, float illuminance)
{
    renderer::DirectionalLightProxy& light = scene.directionalLights.emplace_back();
    light.direction = -glm::normalize(toLight);
    light.illuminance = illuminance;
    return light;
}

void LightingFixture::SetExposure(double exposure)
{
    scene.camera->ev100 = static_cast<float>(std::log2(1.0 / (1.2 * exposure)));
}

double LightingFixture::FromSrgb(double code)
{
    return code <= 0.04045 ? code / 12.92 : std::pow((code + 0.055) / 1.055, 2.4);
}

double LightingFixture::Quantize(double value)
{
    return std::round(value * 255.0) / 255.0;
}

double LightingFixture::RelativeError(const glm::dvec3& value, const glm::dvec3& expected)
{
    double error = 0.0;
    for (int channel = 0; channel < 3; ++channel)
    {
        error = std::max(error, expected[channel] == 0.0 ? std::abs(value[channel])
                                                         : std::abs(value[channel] / expected[channel] - 1.0));
    }
    return error;
}
