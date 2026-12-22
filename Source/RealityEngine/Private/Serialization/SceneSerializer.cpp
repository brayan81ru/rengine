#include <RealityEngine/Serialization/SceneSerializer.h>

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/SceneFormat.h>
#include <RealityCore/Formats/SceneSection.h>
#include <RealityCore/Reflection/EnumBuilder.h>
#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>
#include <RealityEngine/Serialization/SceneData.h>

#include "Serialization/SceneDataValidator.h"

#include <algorithm>
#include <cstdint>

namespace reality::engine
{

void SceneSerializer::RegisterTypes(core::TypeRegistry& types)
{
    core::TypeBuilder<SceneEntityData>(types, "SceneEntityData")
        .Property<&SceneEntityData::m_id>("Id")
        .Property<&SceneEntityData::m_parent>("Parent")
        .Property<&SceneEntityData::m_hasTransform>("HasTransform")
        .Property<&SceneEntityData::m_transform>("Transform")
        .Property<&SceneEntityData::m_instance>("Instance");
    core::TypeBuilder<ComponentTableData>(types, "ComponentTableData")
        .Property<&ComponentTableData::m_type>("Type")
        .Property<&ComponentTableData::m_entities>("Entities")
        .Property<&ComponentTableData::m_components>("Components");
    core::EnumBuilder<PrefabOverrideKind>(types, "PrefabOverrideKind")
        .Value("SetProperty", PrefabOverrideKind::SetProperty)
        .Value("AddComponent", PrefabOverrideKind::AddComponent)
        .Value("RemoveComponent", PrefabOverrideKind::RemoveComponent)
        .Value("RemoveEntity", PrefabOverrideKind::RemoveEntity);
    core::TypeBuilder<PrefabOverrideData>(types, "PrefabOverrideData")
        .Property<&PrefabOverrideData::m_kind>("Kind")
        .Property<&PrefabOverrideData::m_entity>("Entity")
        .Property<&PrefabOverrideData::m_component>("Component")
        .Property<&PrefabOverrideData::m_property>("Property")
        .Property<&PrefabOverrideData::m_value>("Value");
    core::TypeBuilder<PrefabInstanceData>(types, "PrefabInstanceData")
        .Property<&PrefabInstanceData::m_prefab>("Prefab")
        .Property<&PrefabInstanceData::m_overrides>("Overrides");
    core::TypeBuilder<SceneData>(types, "SceneData")
        .Property<&SceneData::m_entities>("Entities")
        .Property<&SceneData::m_components>("Components")
        .Property<&SceneData::m_instances>("Instances");
}

std::vector<std::byte> SceneSerializer::Write(const SceneData& data, core::AssetType type) const
{
    REALITY_ASSERT(type == core::AssetType::Scene || type == core::AssetType::Prefab);

    const std::optional<std::vector<std::byte>> archive = core::ArchiveSerializer(*m_types).Write(data);
    if (!archive)
    {
        return {};
    }
    // The rules of the section, whatever the data has.
    std::vector<core::AssetId> dependencies = data.m_dependencies;
    std::ranges::sort(dependencies);
    dependencies.erase(std::unique(dependencies.begin(), dependencies.end()), dependencies.end());
    std::erase(dependencies, core::AssetId{});

    constexpr std::uint32_t kRequired = core::AssetSectionRecord::kFlagRequired;
    core::AssetContainerWriter container;
    container.AddArray(static_cast<std::uint32_t>(core::SceneSection::Dependencies), 0, kRequired, dependencies);
    container.AddArray(static_cast<std::uint32_t>(core::SceneSection::Archive), 0, kRequired, *archive);
    return container.Build(type == core::AssetType::Scene ? core::SceneFormat::kSceneMagic
                                                          : core::SceneFormat::kPrefabMagic,
                           core::SceneFormat::kVersion);
}

SceneError SceneSerializer::Read(std::span<const std::byte> archive, core::AssetType type, SceneData& data) const
{
    REALITY_ASSERT(type == core::AssetType::Scene || type == core::AssetType::Prefab);

    data = SceneData{};
    SceneData read;
    const core::ArchiveReadResult result = core::ArchiveSerializer(*m_types).Read(archive, read);
    if (result == core::ArchiveReadResult::NewerType || result == core::ArchiveReadResult::UnsupportedFormat)
    {
        return {SceneResult::NewerVersion};
    }
    if (result != core::ArchiveReadResult::Success)
    {
        return {SceneResult::InvalidFile};
    }
    SceneError error = SceneDataValidator::Check(read, type);
    if (error.IsSuccess())
    {
        data = std::move(read);
    }
    return error;
}

} // namespace reality::engine
