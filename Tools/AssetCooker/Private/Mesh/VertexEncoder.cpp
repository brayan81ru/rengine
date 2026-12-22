#include <Mesh/VertexEncoder.h>

#include <algorithm>
#include <cmath>

namespace reality::cooker
{

namespace
{

// std::round: halfway cases away from zero, on every platform.
std::int16_t Snorm(double value) noexcept
{
    return static_cast<std::int16_t>(std::round(std::clamp(value, -1.0, 1.0) * 32767.0));
}

std::uint8_t Unorm(float value) noexcept
{
    return static_cast<std::uint8_t>(std::round(std::clamp(static_cast<double>(value), 0.0, 1.0) * 255.0));
}

} // namespace

void VertexEncoder::EncodeOctahedral(const float (&vector)[3], double (&e)[2]) noexcept
{
    const double x = static_cast<double>(vector[0]);
    const double y = static_cast<double>(vector[1]);
    const double z = static_cast<double>(vector[2]);
    const double sum = std::abs(x) + std::abs(y) + std::abs(z);
    const double px = sum > 0.0 ? x / sum : 0.0;
    const double py = sum > 0.0 ? y / sum : 0.0;
    if (z >= 0.0)
    {
        e[0] = px;
        e[1] = py;
    }
    else
    {
        e[0] = (1.0 - std::abs(py)) * (px >= 0.0 ? 1.0 : -1.0);
        e[1] = (1.0 - std::abs(px)) * (py >= 0.0 ? 1.0 : -1.0);
    }
}

MeshVertex VertexEncoder::Encode(const ImportedCorner& corner) noexcept
{
    MeshVertex vertex;
    std::copy(corner.position, corner.position + 3, vertex.position.m_position);

    double e[2] = {};
    EncodeOctahedral(corner.normal, e);
    vertex.attributes.m_normal[0] = Snorm(e[0]);
    vertex.attributes.m_normal[1] = Snorm(e[1]);

    EncodeOctahedral(corner.tangent, e);
    const double y = std::clamp(e[1] * 0.5 + 0.5, 0.0, 1.0);
    const int magnitude = 1 + static_cast<int>(std::round(y * 32766.0));
    vertex.attributes.m_tangent[0] = Snorm(e[0]);
    vertex.attributes.m_tangent[1] = static_cast<std::int16_t>(corner.handedness < 0.0f ? -magnitude : magnitude);

    std::copy(corner.texCoord, corner.texCoord + 2, vertex.attributes.m_texCoord);
    std::copy(corner.texCoord1, corner.texCoord1 + 2, vertex.texCoord1.m_texCoord);
    for (int i = 0; i < 4; ++i)
    {
        vertex.color.m_rgba[i] = Unorm(corner.color[i]);
    }
    return vertex;
}

} // namespace reality::cooker
