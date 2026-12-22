#pragma once

namespace reality::core
{

struct TypeInfo;

// A value inside a reflected object. See PropertyPath.
struct PropertyTarget
{
    const TypeInfo* m_type = nullptr; // Null: there is no such value.
    void* m_value = nullptr; // Of that type. It lives as long as the object.
};

} // namespace reality::core
