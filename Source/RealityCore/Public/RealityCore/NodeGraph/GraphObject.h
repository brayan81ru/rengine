#pragma once

#include <RealityCore/Serialization/ArchiveReadResult.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace reality::core
{

// A reflected object inside a node, as an archive: how a node embeds a curve, a gradient or its own settings
// without the graph knowing their type. The archive carries the type and its schema.
//
// A value type. Read it once, when the graph is compiled, not in every evaluation.
struct GraphObject
{
    std::vector<std::uint8_t> m_archive; // Bytes and not std::byte, which is not a reflected type.

    // Empty result in the cases of ArchiveSerializer::Write.
    template <class T>
    [[nodiscard]] static std::optional<GraphObject> Store(const ArchiveSerializer& serializer, const T& object)
    {
        const std::optional<std::vector<std::byte>> archive = serializer.Write(object);
        if (!archive)
        {
            return std::nullopt;
        }
        GraphObject result;
        result.m_archive.reserve(archive->size());
        for (const std::byte value : *archive)
        {
            result.m_archive.push_back(std::to_integer<std::uint8_t>(value));
        }
        return result;
    }

    // WrongRootType if it holds an object of another type.
    template <class T>
    [[nodiscard]] ArchiveReadResult Load(const ArchiveSerializer& serializer, T& object) const
    {
        return serializer.Read(std::as_bytes(std::span(m_archive)), object);
    }

    friend bool operator==(const GraphObject&, const GraphObject&) = default;
};

} // namespace reality::core
