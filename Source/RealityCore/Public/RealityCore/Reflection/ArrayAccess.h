#pragma once

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace reality::core
{

template <class T>
inline constexpr bool kIsStdVector = false;

template <class Element, class Allocator>
inline constexpr bool kIsStdVector<std::vector<Element, Allocator>> = true;

// Type-erased operations on a reflected std::vector. "array" points to the vector itself.
// Stateless; the usual rules of std::vector apply to threads and to element pointers.
struct ArrayAccess
{
    std::size_t (*m_getSize)(const void* array) noexcept = nullptr;
    void (*m_resize)(void* array, std::size_t size) = nullptr; // New elements are value-initialized.
    void* (*m_getElement)(void* array, std::size_t index) noexcept = nullptr; // index < size.
    const void* (*m_getConstElement)(const void* array, std::size_t index) noexcept = nullptr;

    template <class Vector>
        requires kIsStdVector<Vector>
    static ArrayAccess Of() noexcept
    {
        static_assert(!std::is_same_v<typename Vector::value_type, bool>,
                      "std::vector<bool> has no addressable elements: use std::vector<std::uint8_t>");
        static_assert(std::is_default_constructible_v<typename Vector::value_type>);

        ArrayAccess access;
        access.m_getSize = [](const void* array) noexcept -> std::size_t
        { return static_cast<const Vector*>(array)->size(); };
        access.m_resize = [](void* array, std::size_t size) { static_cast<Vector*>(array)->resize(size); };
        access.m_getElement = [](void* array, std::size_t index) noexcept -> void*
        { return static_cast<Vector*>(array)->data() + index; };
        access.m_getConstElement = [](const void* array, std::size_t index) noexcept -> const void*
        { return static_cast<const Vector*>(array)->data() + index; };
        return access;
    }
};

} // namespace reality::core
