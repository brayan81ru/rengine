#include <RealityEngine/Serialization/PrefabLibrary.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetLoader.h>
#include <RealityCore/Assets/SceneFileView.h>
#include <RealityCore/Log/Log.h>
#include <RealityEngine/Serialization/SceneData.h>
#include <RealityEngine/Serialization/SceneSerializer.h>

#include "Scene/SceneLog.h"
#include "Serialization/SceneDataValidator.h"

#include <algorithm>
#include <cstddef>
#include <map>
#include <set>
#include <utility>
#include <vector>

namespace reality::engine
{

namespace
{

struct Prefab
{
    core::AssetHandle<core::PrefabView> handle; // While it loads.
    core::AssetLoadStatus status = core::AssetLoadStatus::Pending;
    SceneData data;
};

} // namespace

struct PrefabLibrary::Impl
{
    Impl(core::AssetLoader& assetLoader, const core::TypeRegistry& registry)
        : loader(assetLoader)
        , types(registry)
    {
    }

    core::AssetLoader& loader;
    const core::TypeRegistry& types;
    std::map<core::AssetId, Prefab> prefabs; // Its nodes are stable, see Find.
    std::vector<core::AssetId> loading; // So that Update costs nothing when there are none.
    std::set<core::AssetId> cycles; // Already logged.
};

PrefabLibrary::PrefabLibrary(core::AssetLoader& loader, const core::TypeRegistry& types)
    : m_impl(std::make_unique<Impl>(loader, types))
{
}

PrefabLibrary::~PrefabLibrary() = default;

void PrefabLibrary::Request(core::AssetId prefab)
{
    REALITY_ASSERT(prefab.m_value != 0);
    if (prefab.m_value == 0)
    {
        return;
    }
    const auto [found, isNew] = m_impl->prefabs.try_emplace(prefab);
    if (isNew)
    {
        found->second.handle = m_impl->loader.Load<core::PrefabView>(prefab);
        m_impl->loading.push_back(prefab);
    }
}

void PrefabLibrary::RequestAll(const SceneData& data)
{
    for (const PrefabInstanceData& instance : data.m_instances)
    {
        if (instance.m_prefab.m_value != 0)
        {
            Request(instance.m_prefab);
        }
    }
}

void PrefabLibrary::Update()
{
    // By index: what is read asks for more.
    for (std::size_t index = 0; index < m_impl->loading.size();)
    {
        const core::AssetId id = m_impl->loading[index];
        Prefab& prefab = m_impl->prefabs.at(id);
        if (!prefab.handle.IsNull() && prefab.handle.GetStatus() == core::AssetLoadStatus::Pending)
        {
            ++index;
            continue;
        }
        m_impl->loading.erase(m_impl->loading.begin() + static_cast<std::ptrdiff_t>(index));
        const core::PrefabView* const view = prefab.handle.Get();
        if (prefab.handle.IsNull())
        {
            continue; // Set replaced it.
        }
        SceneData data;
        SceneError error{SceneResult::InvalidFile};
        if (view != nullptr)
        {
            error = SceneSerializer(m_impl->types).Read(view->GetArchive(), core::AssetType::Prefab, data);
            if (!error.IsSuccess())
            {
                REALITY_LOG(LogScene, Error, "Cannot read the prefab {:016x}: {}", id.m_value,
                            error.m_result == SceneResult::NewerVersion ? "it is of a newer version"
                                                                       : "it is not valid");
            }
        }
        // Otherwise the loader has logged why.
        prefab.handle = {};
        prefab.status = error.IsSuccess() ? core::AssetLoadStatus::Ready : core::AssetLoadStatus::Failed;
        prefab.data = std::move(data);
        RequestAll(prefab.data);
    }
}

void PrefabLibrary::Set(core::AssetId prefab, SceneData data)
{
    REALITY_ASSERT(prefab.m_value != 0);
    if (prefab.m_value == 0)
    {
        return;
    }
    Prefab& entry = m_impl->prefabs[prefab];
    entry.handle = {};
    const bool isValid = SceneDataValidator::Check(data, core::AssetType::Prefab).IsSuccess();
    if (!isValid)
    {
        REALITY_LOG(LogScene, Error, "The prefab {:016x} breaks the rules of SceneData", prefab.m_value);
        data = SceneData{};
    }
    entry.status = isValid ? core::AssetLoadStatus::Ready : core::AssetLoadStatus::Failed;
    entry.data = std::move(data);
    m_impl->cycles.erase(prefab);
    RequestAll(entry.data);
}

core::AssetLoadStatus PrefabLibrary::GetStatus(core::AssetId prefab) const
{
    // Depth first without recursion: a chain of prefabs from files may be long.
    struct Step
    {
        core::AssetId id;
        const Prefab* prefab;
        std::size_t next = 0; // Instance to visit.
    };
    std::vector<Step> path;
    std::map<core::AssetId, bool> visited; // Whether it is in the path.
    bool isPending = false;

    // false if it is in the path, which is a cycle.
    const auto visit = [&](core::AssetId id)
    {
        const auto [state, isNew] = visited.try_emplace(id, false);
        if (!isNew)
        {
            return !state->second;
        }
        const auto found = m_impl->prefabs.find(id);
        if (found == m_impl->prefabs.end() || found->second.status == core::AssetLoadStatus::Pending)
        {
            isPending = true;
            return true;
        }
        state->second = true;
        path.push_back({id, &found->second});
        return true;
    };

    visit(prefab);
    bool isFailed = false;
    while (!path.empty() && !isFailed)
    {
        Step& step = path.back();
        if (step.prefab->status == core::AssetLoadStatus::Failed)
        {
            isFailed = true;
        }
        else if (step.next == step.prefab->data.m_instances.size())
        {
            visited[step.id] = false;
            path.pop_back();
        }
        else
        {
            const core::AssetId inner = step.prefab->data.m_instances[step.next++].m_prefab;
            if (!visit(inner))
            {
                isFailed = true;
                if (m_impl->cycles.insert(inner).second)
                {
                    REALITY_LOG(LogScene, Error, "The prefab {:016x} contains itself", inner.m_value);
                }
            }
        }
    }
    if (isFailed)
    {
        return core::AssetLoadStatus::Failed;
    }
    return isPending ? core::AssetLoadStatus::Pending : core::AssetLoadStatus::Ready;
}

const SceneData* PrefabLibrary::Find(core::AssetId prefab) const
{
    if (GetStatus(prefab) != core::AssetLoadStatus::Ready)
    {
        return nullptr;
    }
    return &m_impl->prefabs.at(prefab).data;
}

} // namespace reality::engine
