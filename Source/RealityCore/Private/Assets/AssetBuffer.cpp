#include <RealityCore/Assets/AssetBuffer.h>

namespace reality::core
{

AssetBuffer AssetBuffer::Allocate(std::size_t size) noexcept
{
    AssetBuffer buffer;
    if (size == 0)
    {
        return buffer;
    }
    // Deleter releases it with the matching aligned operator delete.
    buffer.m_bytes.reset(static_cast<std::byte*>(::operator new(size, kAlignment, std::nothrow)));
    buffer.m_size = buffer.m_bytes != nullptr ? size : 0;
    return buffer;
}

} // namespace reality::core
