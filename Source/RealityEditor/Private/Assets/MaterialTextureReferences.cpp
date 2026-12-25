#include "MaterialTextureReferences.h"

#include <RealityCore/Assets/TextureView.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityEditor/Assets/AssetCatalog.h>

#include <filesystem>

namespace reality::editor
{
namespace
{

bool IsSrgb(const std::filesystem::path& file)
{
    const auto bytes = core::FileSystem::ReadBinary(file);
    core::TextureView view;
    if (!bytes || core::TextureView::Open(*bytes, view) != core::AssetReadResult::Success)
    {
        return false;
    }
    switch (view.GetFormat())
    {
    case core::DxgiFormat::R8G8B8A8UnormSrgb:
    case core::DxgiFormat::Bc1UnormSrgb:
    case core::DxgiFormat::Bc2UnormSrgb:
    case core::DxgiFormat::Bc3UnormSrgb:
    case core::DxgiFormat::Bc7UnormSrgb: return true;
    default: return false;
    }
}

} // namespace

// As the cooker: by its identity path, or by the current place of its source.
const AssetCatalogEntry* MaterialTextureReferences::FindEntry(const AssetCatalog& catalog, core::AssetType type, std::string_view path,
                                   std::string_view extension)
{
    const AssetCatalogEntry* moved = nullptr;
    for (const AssetCatalogEntry& entry : catalog.GetData().m_entries)
    {
        if (entry.m_type != type)
        {
            continue;
        }
        if (entry.m_cookedPath == path)
        {
            return &entry;
        }
        const std::size_t dot = entry.m_path.rfind('.');
        if (path.size() == dot + extension.size() && path.substr(0, dot) == std::string_view(entry.m_path).substr(0, dot)
            && path.substr(dot) == extension)
        {
            moved = &entry;
        }
    }
    return moved;
}

// The id that the cooker writes for a use of a texture, which may be of a file that only a new cook writes.
std::optional<core::AssetId> MaterialTextureReferences::FindId(const AssetCatalog& catalog, std::string_view path,
                                           core::MaterialTextureUsage usage, std::map<std::string, bool>& srgb)
{
    const AssetCatalogEntry* const entry = FindEntry(catalog, core::AssetType::Texture, path, ".dds");
    if (entry == nullptr)
    {
        return std::nullopt;
    }
    if (usage == core::MaterialTextureUsage::Color)
    {
        return entry->m_id;
    }
    const std::string& cooked = entry->m_cookedPath;
    const std::string variant = cooked.substr(0, cooked.rfind('.'))
        + (usage == core::MaterialTextureUsage::Normal ? "_normal.dds" : "_linear.dds");
    const core::AssetId variantId = core::AssetId::FromPath(variant);
    if (catalog.Find(variantId) != nullptr)
    {
        return variantId;
    }
    if (!entry->m_isCooked)
    {
        return entry->m_id;
    }
    // Without a variant the file itself is of this use, unless it is a color: then this use is not cooked yet.
    auto found = srgb.find(cooked);
    if (found == srgb.end())
    {
        const auto relative = core::Paths::FromUtf8(cooked);
        found = srgb.emplace(cooked, relative && IsSrgb(catalog.GetDesc().m_cookedDirectory / *relative)).first;
    }
    return found->second ? variantId : entry->m_id;
}

std::string MaterialTextureReferences::FindPath(const AssetCatalog& catalog, const std::map<std::uint64_t, std::string>& resolved,
                            core::AssetId id)
{
    if (const auto found = resolved.find(id.m_value); found != resolved.end())
    {
        return found->second;
    }
    const AssetCatalogEntry* const entry = catalog.Find(id);
    if (entry == nullptr)
    {
        return {};
    }
    if (entry->m_type == core::AssetType::Material)
    {
        return entry->m_cookedPath;
    }
    if (entry->m_type != core::AssetType::Texture)
    {
        return {};
    }
    std::string path = entry->m_cookedPath;
    // A variant of another use is named by its image.
    if (entry->m_file.empty())
    {
        for (const std::string_view suffix : {"_normal.dds", "_linear.dds"})
        {
            if (path.ends_with(suffix))
            {
                const std::string base = path.substr(0, path.size() - suffix.size()) + ".dds";
                if (catalog.Find(core::AssetId::FromPath(base)) != nullptr)
                {
                    return base;
                }
            }
        }
    }
    return path;
}

} // namespace reality::editor
