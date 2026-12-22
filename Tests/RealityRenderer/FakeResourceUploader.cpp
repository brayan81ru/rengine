// rhi::ResourceUploader without a GPU: it replaces, when the test is linked, every function of the one of the library.
#include "FakeBuffer.h"
#include "FakeUploads.h"

#include <RealityCore/CVar/CVar.h>
#include <RealityRHI/Resources/ResourceUploader.h>

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace
{

// The one that the library registers, and that SceneResources reads.
reality::core::CVar<std::int32_t> CVarUploadMaxRetainedMemory("r.Upload.MaxRetainedMemory", 64, "MiB.");

} // namespace

FakeUploads& FakeUploads::Get()
{
    static FakeUploads uploads;
    return uploads;
}

void FakeUploads::Add(nvrhi::IBuffer& buffer, std::uint64_t offset, std::uint64_t size)
{
    repeatedCount += std::ranges::any_of(pending, [&](const Write& write) {
        return write.buffer.Get() == &buffer && offset < write.offset + write.size && write.offset < offset + size;
    })
        ? 1u
        : 0u;
    pending.push_back({&buffer, offset, size});
}

namespace reality::rhi
{

ResourceUploader::ResourceUploader(Device& device)
    : m_device(device)
{
}

ResourceUploader::~ResourceUploader() = default;

bool ResourceUploader::UploadBuffer(nvrhi::IBuffer& buffer, std::span<const std::byte> data, std::uint64_t offset)
{
    static_cast<void>(m_device);
    static_cast<void>(m_isOpen);
    FakeUploads& uploads = FakeUploads::Get();
    if (uploads.uploadsUntilFailure != 0 && --uploads.uploadsUntilFailure == 0)
    {
        return false;
    }
    std::vector<std::byte>& bytes = static_cast<FakeBuffer&>(buffer).bytes;
    if (data.empty())
    {
        return true;
    }
    if (offset % 4 != 0 || data.size() % 4 != 0 || offset + data.size() > bytes.size())
    {
        return false;
    }
    uploads.Add(buffer, offset, data.size());
    std::memcpy(bytes.data() + static_cast<std::size_t>(offset), data.data(), data.size());
    m_pendingBytes += data.size();
    return true;
}

bool ResourceUploader::UploadTexture(nvrhi::ITexture&, const TextureSubresourceData&)
{
    return false;
}

bool ResourceUploader::CopyBuffer(nvrhi::IBuffer& destination, nvrhi::IBuffer& source, std::uint64_t size)
{
    std::vector<std::byte>& to = static_cast<FakeBuffer&>(destination).bytes;
    const std::vector<std::byte>& from = static_cast<FakeBuffer&>(source).bytes;
    if (&destination == &source || size % 4 != 0 || size > to.size() || size > from.size())
    {
        return false;
    }
    ++FakeUploads::Get().copyCount;
    if (size != 0)
    {
        FakeUploads::Get().Add(destination, 0, size);
        std::memcpy(to.data(), from.data(), static_cast<std::size_t>(size));
    }
    return true;
}

bool ResourceUploader::Submit()
{
    FakeUploads::Get().pending.clear();
    m_pendingBytes = 0;
    return true;
}

} // namespace reality::rhi
