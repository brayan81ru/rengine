#pragma once

#include <RealityCore/Formats/AssetId.h>
#include <RealityRenderer/ImGui/ImGuiTextureId.h>

namespace reality::renderer
{

// A texture asset that an ImGuiProxy draws. See ImGuiProxy::assets.
struct ImGuiAssetImage
{
    ImGuiTextureId id = ImGuiTextureId::Invalid; // IsExternal.
    core::AssetId asset;
};

} // namespace reality::renderer
