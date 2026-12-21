#pragma once

#include <cstddef>

// Counts the calls to the global operator new made by the current thread.
class AllocationCounter
{
public:
    static std::size_t GetCount() noexcept;
};
