#pragma once

#include <RealityRHI/Device/DeviceFeature.h>

#include <cstdint>
#include <string_view>

namespace reality::rhi
{

// Set of DeviceFeature. Value type.
class DeviceFeatureSet
{
public:
    constexpr DeviceFeatureSet() noexcept = default;

    // Names separated by commas, as in r.Device.DisabledFeatures: "RayQuery, MeshShader". Spaces
    // around the names, empty names and ASCII case are ignored. Unknown names are skipped and
    // logged as a warning.
    static DeviceFeatureSet Parse(std::string_view names);

    constexpr bool Has(DeviceFeature feature) const noexcept { return (m_bits & BitOf(feature)) != 0; }
    constexpr void Add(DeviceFeature feature) noexcept { m_bits |= BitOf(feature); }
    constexpr void Remove(DeviceFeature feature) noexcept { m_bits &= ~BitOf(feature); }

    constexpr bool operator==(const DeviceFeatureSet&) const noexcept = default;

private:
    static_assert(kDeviceFeatureCount <= 32);

    static constexpr std::uint32_t BitOf(DeviceFeature feature) noexcept
    {
        return std::uint32_t{1} << static_cast<std::uint32_t>(feature);
    }

    std::uint32_t m_bits = 0;
};

} // namespace reality::rhi
