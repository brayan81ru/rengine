#pragma once

#include <RealityCore/Formats/MaterialEntryPoint.h>

#include <cstddef>
#include <vector>

namespace reality::core
{

// The SPIR-V of an entry point of a generated shader, in memory. A value type.
struct MaterialEntryCode
{
    MaterialEntryPoint m_entryPoint = MaterialEntryPoint::GBuffer;
    std::vector<std::byte> m_spirv{};

    friend bool operator==(const MaterialEntryCode&, const MaterialEntryCode&) = default;
};

} // namespace reality::core
