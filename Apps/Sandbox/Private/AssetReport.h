#pragma once

#include <RealityCore/Assets/AssetInfo.h>

namespace reality::core
{
class IAssetSource;
class MaterialView;
class MeshView;
class TextureView;
} // namespace reality::core

namespace reality::sandbox
{

// Writes the data of a loaded asset to the log.
class AssetReport
{
public:
    static void Log(const core::AssetInfo& info, const core::MeshView& mesh);
    // source: gives the paths of the textures and of the master.
    static void Log(const core::AssetInfo& info, const core::MaterialView& material, const core::IAssetSource& source);
    static void Log(const core::AssetInfo& info, const core::TextureView& texture);
};

} // namespace reality::sandbox
