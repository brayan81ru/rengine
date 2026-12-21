// Replaces the global allocation functions of the test executable. Kept in its own translation
// unit so that compilers do not inline them and report mismatched new/free pairs.
#include "AllocationCounter.h"

#include <cstdlib>
#include <new>

namespace
{
thread_local std::size_t t_allocations = 0;
thread_local std::size_t t_failureThreshold = 0;
}

std::size_t AllocationCounter::GetCount() noexcept
{
    return t_allocations;
}

void AllocationCounter::FailAllocationsLargerThan(std::size_t size) noexcept
{
    t_failureThreshold = size;
}

void* operator new(std::size_t size)
{
    ++t_allocations;
    if (t_failureThreshold != 0 && size > t_failureThreshold)
    {
        throw std::bad_alloc();
    }
    if (void* memory = std::malloc(size != 0 ? size : 1))
    {
        return memory;
    }
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept
{
    std::free(memory);
}

void operator delete(void* memory, std::size_t) noexcept
{
    std::free(memory);
}
