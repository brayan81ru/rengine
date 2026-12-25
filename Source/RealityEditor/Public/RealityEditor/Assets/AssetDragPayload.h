#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityCore/Formats/AssetType.h>

namespace reality::editor
{

// What is dragged from the browser to a field or to the viewport.
struct AssetDragPayload
{
    static constexpr const char* kName = "REALITY_ASSET"; // Of Dear ImGui.

    core::AssetId m_id{};
    core::AssetType m_type = core::AssetType::Unknown;
};

} // namespace reality::editor
