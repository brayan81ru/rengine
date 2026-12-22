#pragma once

#include <memory>

namespace reality::engine
{

struct ComponentType;

// A component outside of a World.
struct ExpandedComponent
{
    const ComponentType* m_type = nullptr;
    std::shared_ptr<void> m_array; // std::vector<T> with one element, which owns the value.
    void* m_value = nullptr; // That element.
};

} // namespace reality::engine
