#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>

#include <cstdint>

namespace reality::editor
{

// What is dragged from the browser to a field or to the viewport.
struct AssetDragPayload
{
    static constexpr const char* kName = "REALITY_ASSET"; // Of Dear ImGui.

    core::AssetId m_id{};
    core::AssetType m_type = core::AssetType::Unknown;
    std::uint32_t m_count = 1; // Selected in the browser. Fields and the viewport take only this one.
};

} // namespace reality::editor
