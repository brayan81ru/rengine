#pragma once

#include <RealityCore/Reflection/TypeInfo.h>
#include <RealityCore/Reflection/TypeRegistry.h>
#include <RealityCore/Serialization/ArchiveReadResult.h>

#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

namespace reality::core
{

// Converts reflected objects to and from archives. See ArchiveHeader for the format.
//
// Versions: properties are matched by name. One missing in the file keeps the value the object had
// before reading; one missing in the program, or whose type changed, is skipped. A skip because of a
// type change is logged as a warning, once per property and read. Arrays are replaced, so their
// elements start value-initialized. An object stored
// with an older version of its type is then passed to TypeInfo::m_upgrade, the innermost first.
//
// Values are never converted between types, not even to a wider integer. To change the type of a
// property, add one with another name, keep the old one as deprecated and convert it in the upgrade
// function. To change the underlying type of an enum, register the new enum with another name too,
// and keep the old one for the deprecated property.
//
// Values are not checked beyond their encoding: a loaded enum may have no named value, and a float
// may be NaN. Whoever uses the object validates its meaning.
//
// Ownership: none. The registry must be frozen and outlive the serializer.
// Threads: stateless; safe from any thread as long as nobody modifies the objects involved.
class ArchiveSerializer
{
public:
    explicit ArchiveSerializer(const TypeRegistry& registry) noexcept
        : m_registry(&registry)
    {
    }

    // The same object always produces the same bytes. Empty result if the type is not registered,
    // or if Read would reject the value: a string that is not UTF-8, more than
    // ArchiveHeader::kMaxDepth nested structs and arrays, or a non-empty array of empty structs.
    template <class T>
    [[nodiscard]] std::optional<std::vector<std::byte>> Write(const T& object) const
    {
        const TypeInfo* const type = m_registry->Find<T>();
        if (type == nullptr)
        {
            return std::nullopt;
        }
        std::vector<std::byte> archive = Write(*type, &object);
        return archive.empty() ? std::nullopt : std::optional(std::move(archive));
    }

    // The data is untrusted: any input is either read or rejected, without undefined behavior nor
    // allocations out of proportion to its size.
    // After a failure the object is valid, but may have been partially overwritten.
    template <class T>
    [[nodiscard]] ArchiveReadResult Read(std::span<const std::byte> data, T& object) const
    {
        const TypeInfo* const type = m_registry->Find<T>();
        return type != nullptr ? Read(data, *type, &object) : ArchiveReadResult::UnregisteredType;
    }

    // Type-erased versions. type must belong to the registry, and object must be of that type.
    // Write returns no bytes for a value that Read would reject.
    [[nodiscard]] std::vector<std::byte> Write(const TypeInfo& type, const void* object) const;
    [[nodiscard]] ArchiveReadResult Read(std::span<const std::byte> data, const TypeInfo& type, void* object) const;

private:
    const TypeRegistry* m_registry;
};

} // namespace reality::core
