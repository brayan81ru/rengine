#pragma once

#include <cstddef>

// While alive, GLFW allocates through a counter. Create it before the WindowSystem and destroy it
// after: the allocator is read by glfwInit.
class CountingGlfwAllocator
{
public:
    CountingGlfwAllocator();
    ~CountingGlfwAllocator();

    CountingGlfwAllocator(const CountingGlfwAllocator&) = delete;
    CountingGlfwAllocator& operator=(const CountingGlfwAllocator&) = delete;

    std::size_t GetLiveBlocks() const noexcept;
    std::size_t GetTotalAllocations() const noexcept;
};
