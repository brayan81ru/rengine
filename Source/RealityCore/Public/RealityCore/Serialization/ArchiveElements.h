#pragma once

#include <RealityCore/Reflection/TypeId.h>
#include <RealityCore/Serialization/ArchiveElementRef.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <vector>

namespace reality::core
{

// Works on archives of types that the program does not know, with the schema that each one has inside. So that saving a
// scene keeps the components of a plugin that is not there.
//
// The archives are untrusted: they are checked as ArchiveSerializer::Read does, and any input is either used or rejected.
//
// Stateless; safe from any thread as long as nobody modifies the archives.
class ArchiveElements
{
public:
    ArchiveElements() = delete;

    // Elements of an archive whose root is an array. Empty result if it is not one, or is corrupt.
    static std::optional<std::uint64_t> GetCount(std::span<const std::byte> archive);

    // One archive of one element for each element, as Gather would give it, checking archive only once. Empty result as
    // GetCount.
    static std::optional<std::vector<std::vector<std::byte>>> Split(std::span<const std::byte> archive);

    // An archive of an array with those elements, in that order; they may repeat. The bytes of each one are copied as they
    // are, so gathering all the elements of one archive in their order gives the same archive.
    // Empty if elements is, if an index is out of range or if the archives do not have exactly the same schema.
    static std::vector<std::byte> Gather(std::span<const ArchiveElementRef> elements);

    // Calls function with the bytes of every value of a type inside of any archive, its root included, and leaves the hash
    // of the content up to date. The function may change them but not their size, so type must be one of fixed size, such as
    // "SceneEntityId". false, and nothing changes, if the archive is corrupt or the type has no fixed size.
    static bool ForEachValue(std::span<std::byte> archive, TypeId type,
                             const std::function<void(std::span<std::byte> value)>& function);
};

} // namespace reality::core
