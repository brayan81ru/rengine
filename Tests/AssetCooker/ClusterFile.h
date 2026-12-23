#pragma once

#include <RealityCore/Formats/AssetSectionRecord.h>
#include <RealityCore/Formats/AssetReadResult.h>
#include <RealityCore/Formats/MeshCluster.h>
#include <RealityCore/Formats/MeshClusterGroup.h>
#include <RealityCore/Formats/MeshClusterNode.h>
#include <RealityCore/Formats/MeshSection.h>
#include <RealityCore/Formats/MeshVertexPosition.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

// The sections of a .rmesh, to read its hierarchy of clusters and to write it again with damage whose hashes are right.
class ClusterFile
{
public:
    explicit ClusterFile(const std::vector<std::byte>& bytes);

    template <class T>
    std::vector<T> Read(reality::core::MeshSection type) const
    {
        const Section* const section = Find(type);
        if (section == nullptr)
        {
            return {};
        }
        std::vector<T> elements(section->data.size() / sizeof(T));
        std::memcpy(elements.data(), section->data.data(), elements.size() * sizeof(T));
        return elements;
    }

    // Replaces the content of a section that the file has.
    template <class T>
    void Replace(reality::core::MeshSection type, const std::vector<T>& elements)
    {
        const auto bytes = std::as_bytes(std::span(elements));
        SetData(type, std::vector<std::byte>(bytes.begin(), bytes.end()));
    }

    void Remove(reality::core::MeshSection type);

    std::vector<std::byte> Build() const;

    // What core::MeshView::Open says about these bytes.
    static reality::core::AssetReadResult Open(const std::vector<std::byte>& bytes);

private:
    struct Section
    {
        reality::core::AssetSectionRecord record;
        std::vector<std::byte> data;
    };

    const Section* Find(reality::core::MeshSection type) const;
    void SetData(reality::core::MeshSection type, std::vector<std::byte> data);

    std::vector<Section> m_sections;
};
