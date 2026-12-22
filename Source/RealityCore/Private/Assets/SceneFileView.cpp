#include <RealityCore/Assets/SceneFileView.h>

#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Formats/SceneFormat.h>
#include <RealityCore/Formats/SceneSection.h>

#include <array>
#include <cstdint>

namespace reality::core
{
namespace
{

constexpr std::array kRules{
    AssetSectionRule{static_cast<std::uint32_t>(SceneSection::Dependencies), sizeof(AssetId), 1},
    AssetSectionRule{static_cast<std::uint32_t>(SceneSection::Archive), 1, 1},
};

} // namespace

template <AssetType Type>
    requires(Type == AssetType::Scene || Type == AssetType::Prefab)
AssetReadResult SceneFileView<Type>::Open(std::span<const std::byte> file, SceneFileView& view) noexcept
{
    constexpr std::uint32_t kMagic =
        Type == AssetType::Scene ? SceneFormat::kSceneMagic : SceneFormat::kPrefabMagic;
    AssetContainer container;
    const AssetReadResult result = AssetContainer::Open(file, kMagic, SceneFormat::kVersion, kRules, container);
    if (result != AssetReadResult::Success)
    {
        return result;
    }

    SceneFileView opened;
    opened.m_dependencies = container.GetArray<AssetId>(SceneSection::Dependencies);
    opened.m_archive = container.GetArray<std::byte>(SceneSection::Archive);
    if (opened.m_archive.empty())
    {
        return AssetReadResult::Corrupt;
    }
    AssetId previous{}; // Zero, which is not valid either.
    for (const AssetId dependency : opened.m_dependencies)
    {
        if (dependency <= previous)
        {
            return AssetReadResult::Corrupt;
        }
        previous = dependency;
    }

    view = opened;
    return AssetReadResult::Success;
}

template class SceneFileView<AssetType::Scene>;
template class SceneFileView<AssetType::Prefab>;

} // namespace reality::core
