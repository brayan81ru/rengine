#pragma once

#include <RealityCore/Reflection/TypeInfo.h>

#include <memory>
#include <typeinfo>

namespace reality::editor
{

// A copy of a value of a type known only through its reflection, which a drawer edits before writing it. It never points
// into the World: m_owner is what contains the value, such as a component of its own (ComponentType::m_makeArray), because
// a TypeInfo cannot construct objects.
//
// Copying it shares the value: ask the source for another one to have two. Threads: one at a time.
struct PropertyValue
{
    const core::TypeInfo* m_type = nullptr; // Null: no value.
    std::shared_ptr<void> m_owner{};
    void* m_value = nullptr; // Inside of m_owner.

    explicit operator bool() const noexcept { return m_type != nullptr; }

    // nullptr if it is of another type.
    template <class T>
    T* Get() const noexcept
    {
        return m_type != nullptr && m_type->m_cppType == typeid(T) ? static_cast<T*>(m_value) : nullptr;
    }
};

} // namespace reality::editor
