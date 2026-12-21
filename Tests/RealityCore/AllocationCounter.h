#pragma once

#include <cstddef>

// Counts the calls to the global operator new made by the current thread.
class AllocationCounter
{
public:
    static std::size_t GetCount() noexcept;

    // Makes allocations of the current thread larger than size throw std::bad_alloc. 0 disables it.
    // Small ones keep working: the debug MSVC STL allocates inside noexcept constructors.
    static void FailAllocationsLargerThan(std::size_t size) noexcept;
};
