#pragma once

#include <filesystem>

namespace reality::core
{
class ThreadPool;
}

namespace reality::engine
{
class ImGuiImages;
class OffscreenImageExchange;
}

namespace reality::editor
{

// What an AssetThumbnails uses. All of it must outlive it.
struct AssetThumbnailsDesc
{
    engine::ImGuiImages& images;
    engine::OffscreenImageExchange& results; // Of ApplicationHost. Nobody else takes from it.
    core::ThreadPool& workers;
    std::filesystem::path directory; // See ThumbnailDiskCache.
    bool isReadOnly = false;
};

} // namespace reality::editor
