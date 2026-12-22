#pragma once

#include <nvrhi/nvrhi.h>

#include <cstddef>
#include <cstdint>
#include <vector>

// What FakeResourceUploader.cpp has been asked for, to check the rules of rhi::ResourceUploader that a GPU would break
// silently.
struct FakeUploads
{
    struct Write
    {
        nvrhi::BufferHandle buffer;
        std::uint64_t offset = 0;
        std::uint64_t size = 0;
    };

    std::vector<Write> pending; // Since the last Submit.
    std::uint32_t repeatedCount = 0; // Writes of bytes that the same Submit had already written.
    std::uint32_t copyCount = 0; // Calls to CopyBuffer.
    std::uint32_t uploadsUntilFailure = 0; // The upload with this number fails, from 1. 0: none.

    // The one of all the uploaders.
    static FakeUploads& Get();

    void Add(nvrhi::IBuffer& buffer, std::uint64_t offset, std::uint64_t size);
};
