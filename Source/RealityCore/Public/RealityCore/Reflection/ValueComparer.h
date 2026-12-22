#pragma once

namespace reality::core
{

struct TypeInfo;

// Compares two objects through their reflection. Stateless. Whoever calls synchronizes the access to them.
class ValueComparer
{
public:
    ValueComparer() = delete;

    // Whether both would be stored with the same bytes, see ArchiveSerializer: numbers are compared by their bits, so
    // 0.0 and -0.0 are different and a NaN is equal to itself; deprecated properties are ignored.
    // a, b: of that type.
    static bool AreEqual(const TypeInfo& type, const void* a, const void* b) noexcept;
};

} // namespace reality::core
