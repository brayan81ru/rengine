#include <RealityEditor/Picking/PickMeshes.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/CVar/CVar.h>

#include <algorithm>

namespace reality::editor
{
namespace
{

core::CVar<std::int32_t> CVarMaxMeshes("sys.Editor.Picking.MaxMeshes", 64,
                                       "Meshes that the editor keeps in the CPU to pick their triangles.");

} // namespace

core::AssetHandle<core::MeshView> PickMeshes::Request(core::AssetId mesh)
{
    REALITY_ASSERT(mesh.m_value != 0);
    auto found = m_entries.find(mesh.m_value);
    if (found == m_entries.end())
    {
        const std::size_t limit = static_cast<std::size_t>(std::max(CVarMaxMeshes.Get(), 1));
        while (m_entries.size() >= limit)
        {
            m_entries.erase(std::ranges::min_element(
                m_entries, {}, [](const auto& entry) { return entry.second.lastUse; }));
        }
        found = m_entries.emplace(mesh.m_value, Entry{m_loader.Load<core::MeshView>(mesh), 0}).first;
    }
    found->second.lastUse = ++m_useCount;
    return found->second.handle;
}

} // namespace reality::editor
