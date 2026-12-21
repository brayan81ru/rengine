#include "CountingGlfwAllocator.h"

#include <GLFW/glfw3.h>

#include <cstdlib>

namespace
{

std::size_t g_live = 0;
std::size_t g_total = 0;

void* Allocate(std::size_t size, void*)
{
    void* const block = std::malloc(size);
    if (block != nullptr)
    {
        ++g_live;
        ++g_total;
    }
    return block;
}

void* Reallocate(void* block, std::size_t size, void*)
{
    return std::realloc(block, size);
}

void Deallocate(void* block, void*)
{
    --g_live;
    std::free(block);
}

} // namespace

CountingGlfwAllocator::CountingGlfwAllocator()
{
    g_live = 0;
    g_total = 0;
    const GLFWallocator allocator{&Allocate, &Reallocate, &Deallocate, nullptr};
    glfwInitAllocator(&allocator);
}

CountingGlfwAllocator::~CountingGlfwAllocator()
{
    glfwInitAllocator(nullptr);
}

std::size_t CountingGlfwAllocator::GetLiveBlocks() const noexcept
{
    return g_live;
}

std::size_t CountingGlfwAllocator::GetTotalAllocations() const noexcept
{
    return g_total;
}
