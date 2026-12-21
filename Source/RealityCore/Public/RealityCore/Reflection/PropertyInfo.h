#pragma once

#include <RealityCore/Reflection/Metadata.h>

#include <cstdint>
#include <string>

namespace reality::core
{

struct TypeInfo;

// One data member of a reflected struct.
// Owned by its TypeInfo, with the same lifetime and thread rules.
struct PropertyInfo
{
    std::string m_name; // Unique in its type.
    std::uint64_t m_nameHash = 0; // Fnv1a64 of m_name. Stored in files: do not rename properties.
    const TypeInfo* m_type = nullptr; // Never null in a registered type.
    void* (*m_access)(void* object) noexcept = nullptr; // Address of the member inside the object.

    // Read from old files so that TypeInfo::m_upgrade can convert it, but never written.
    bool m_isDeprecated = false;

    Metadata m_metadata;

    // object must be of the type that declares the property. Synchronizing the access to it, and
    // notifying the change if its owner needs to know, is up to the caller.
    void* GetPointer(void* object) const noexcept { return m_access(object); }

    // m_access only computes an address, so it does not modify the object.
    const void* GetPointer(const void* object) const noexcept { return m_access(const_cast<void*>(object)); }
};

} // namespace reality::core
