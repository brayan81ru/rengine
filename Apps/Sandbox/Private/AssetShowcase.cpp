#include "AssetShowcase.h"

#include "AssetReport.h"
#include "SandboxLog.h"

#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/LooseAssetSource.h>
#include <RealityCore/Log/Log.h>

#include <utility>

namespace reality::sandbox
{

std::unique_ptr<AssetShowcase> AssetShowcase::Create(const std::filesystem::path& directory,
                                                     core::ThreadPool& workers)
{
    core::AssetLoadError error = core::AssetLoadError::None;
    auto source = core::LooseAssetSource::Open(directory, error);
    if (!source)
    {
        REALITY_LOG(LogSandbox, Warning, "No cooked assets: build Sandbox with REALITY_BUILD_COOKER=ON");
        return nullptr;
    }
    return std::unique_ptr<AssetShowcase>(new AssetShowcase(std::move(source), workers));
}

AssetShowcase::AssetShowcase(std::unique_ptr<core::LooseAssetSource> source, core::ThreadPool& workers)
    : m_source(std::move(source))
    , m_loader(std::make_unique<core::AssetLoader>(*m_source, workers))
    , m_start(std::chrono::steady_clock::now())
{
    const core::ManifestView& manifest = m_source->GetManifest();
    std::unordered_set<std::uint64_t> used;
    for (const core::ManifestEntry& entry : manifest.GetEntries())
    {
        // A scene or a prefab is not shown, so what it uses is still asked for.
        if (entry.m_type == core::AssetType::Scene || entry.m_type == core::AssetType::Prefab)
        {
            continue;
        }
        for (const core::AssetId dependency : manifest.GetDependencies(entry))
        {
            used.insert(dependency.m_value);
        }
    }
    REALITY_LOG(LogSandbox, Info, "Loading {} cooked assets", manifest.GetEntries().size());
    for (const core::ManifestEntry& entry : manifest.GetEntries())
    {
        if (!used.contains(entry.m_id.m_value))
        {
            Request(entry.m_id);
        }
    }
}

AssetShowcase::~AssetShowcase() = default;

void AssetShowcase::Request(core::AssetId id)
{
    const auto info = m_source->Find(id);
    // Zero is the default material of the engine.
    if (id == core::AssetId{} || !info || !m_requested.insert(id.m_value).second)
    {
        return;
    }
    switch (info->m_type)
    {
    case core::AssetType::Mesh:
        m_meshes.push_back(m_loader->Load<core::MeshView>(id));
        break;
    case core::AssetType::Material:
        m_materials.push_back(m_loader->Load<core::MaterialView>(id));
        break;
    case core::AssetType::Texture:
        m_textures.push_back(m_loader->Load<core::TextureView>(id));
        break;
    case core::AssetType::Font:
    case core::AssetType::Scene:
    case core::AssetType::Prefab:
    case core::AssetType::Unknown:
        break; // Not part of the showcase.
    }
}

template <class T, class Follow>
void AssetShowcase::Poll(std::vector<core::AssetHandle<T>>& pending, const Follow& follow)
{
    // Apart, because follow may ask for more of the same type.
    std::vector<core::AssetHandle<T>> current = std::move(pending);
    pending.clear();
    std::erase_if(current, [this, &follow](const core::AssetHandle<T>& handle) {
        const core::AssetLoadStatus status = handle.GetStatus();
        if (status == core::AssetLoadStatus::Pending)
        {
            return false;
        }
        // The loader has already logged why a load failed.
        if (const T* const asset = handle.Get())
        {
            ++m_loadedCount;
            follow(*m_source->Find(handle.GetId()), *asset);
        }
        else
        {
            ++m_failedCount;
        }
        return true;
    });
    pending.insert(pending.end(), current.begin(), current.end());
}

void AssetShowcase::Update()
{
    if (m_isDone)
    {
        return;
    }
    // In this order: each one only adds to its list, such as the master of a material, and to those after it.
    Poll(m_meshes, [this](const core::AssetInfo& info, const core::MeshView& mesh) {
        AssetReport::Log(info, mesh);
        for (const core::MeshMaterialSlot& slot : mesh.GetMaterialSlots())
        {
            Request(slot.m_material);
        }
    });
    Poll(m_materials, [this](const core::AssetInfo& info, const core::MaterialView& material) {
        AssetReport::Log(info, material, *m_source);
        Request(material.GetParent());
        for (const core::MaterialTexture& texture : material.GetTextures())
        {
            Request(texture.m_texture);
        }
    });
    Poll(m_textures, [](const core::AssetInfo& info, const core::TextureView& texture) {
        AssetReport::Log(info, texture);
    });

    if (m_meshes.empty() && m_materials.empty() && m_textures.empty())
    {
        m_isDone = true;
        REALITY_LOG(LogSandbox, Info, "Assets: {} loaded, {} failed, {:.1f} ms after the start of the loads",
                    m_loadedCount, m_failedCount,
                    std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_start).count());
    }
}

} // namespace reality::sandbox
