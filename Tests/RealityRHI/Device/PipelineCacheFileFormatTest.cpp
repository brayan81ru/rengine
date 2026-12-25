#include "Device/PipelineCacheFileFormat.h"

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <span>
#include <vector>

using namespace reality::rhi;

namespace
{

PipelineCacheFileHeader TestDevice()
{
    PipelineCacheFileHeader header;
    header.m_vendorId = 0x1002;
    header.m_deviceId = 0x744c;
    header.m_driverVersion = 42;
    header.m_pipelineCacheUuid.fill(7);
    return header;
}

constexpr std::array<std::byte, 8> kData{std::byte{1}, std::byte{2}, std::byte{3}, std::byte{4},
                                         std::byte{5}, std::byte{6}, std::byte{7}, std::byte{8}};

PipelineCacheLoadStatus Read(const std::vector<std::byte>& file, const PipelineCacheFileHeader& device)
{
    std::span<const std::byte> data;
    std::vector<std::uint64_t> keys;
    std::uint32_t keyVersion = 0;
    return PipelineCacheFileFormat::Read(file, device, data, keys, keyVersion);
}

constexpr std::array<std::uint64_t, 3> kKeys{2, 5, 9};

std::vector<std::byte> Write()
{
    return PipelineCacheFileFormat::Write(TestDevice(), kKeys, 1, kData);
}

} // namespace

TEST_CASE("Pipeline cache file: what is written is read back")
{
    const std::vector<std::byte> file = Write();
    REQUIRE(file.size() == sizeof(PipelineCacheFileHeader) + sizeof(kKeys) + kData.size());

    std::span<const std::byte> data;
    std::vector<std::uint64_t> keys;
    std::uint32_t keyVersion = 0;
    CHECK(PipelineCacheFileFormat::Read(file, TestDevice(), data, keys, keyVersion) == PipelineCacheLoadStatus::Loaded);
    CHECK(keys == std::vector<std::uint64_t>(kKeys.begin(), kKeys.end()));
    CHECK(keyVersion == 1);
    CHECK(std::vector<std::byte>(data.begin(), data.end()) == std::vector<std::byte>(kData.begin(), kData.end()));
}

TEST_CASE("Pipeline cache file: truncated and damaged files are corrupt")
{
    const std::vector<std::byte> file = Write();
    for (std::size_t size = 0; size < file.size(); ++size)
    {
        CAPTURE(size);
        CHECK(Read({file.begin(), file.begin() + static_cast<std::ptrdiff_t>(size)}, TestDevice()) ==
              PipelineCacheLoadStatus::Corrupt);
    }

    const auto flipped = [&file](std::size_t offset)
    {
        std::vector<std::byte> copy = file;
        copy[offset] ^= std::byte{0xFF};
        return Read(copy, TestDevice());
    };
    CHECK(flipped(0) == PipelineCacheLoadStatus::Corrupt);          // Magic.
    CHECK(flipped(6) == PipelineCacheLoadStatus::Corrupt);          // Header size.
    CHECK(flipped(8) == PipelineCacheLoadStatus::Corrupt);          // Data size.
    CHECK(flipped(16) == PipelineCacheLoadStatus::Corrupt);         // Hash.
    CHECK(flipped(file.size() - 1) == PipelineCacheLoadStatus::Corrupt); // Data.
    CHECK(flipped(56) == PipelineCacheLoadStatus::Corrupt);              // Key count.
    CHECK(flipped(63) == PipelineCacheLoadStatus::Corrupt);              // Key count that would overflow.
    constexpr std::array<std::uint64_t, 2> unsorted{5, 5};
    CHECK(Read(PipelineCacheFileFormat::Write(TestDevice(), unsorted, 1, kData), TestDevice()) ==
          PipelineCacheLoadStatus::Corrupt);

    std::vector<std::byte> longer = file;
    longer.push_back(std::byte{0});
    CHECK(Read(longer, TestDevice()) == PipelineCacheLoadStatus::Corrupt);
}

TEST_CASE("Pipeline cache file: another GPU, driver or format is incompatible")
{
    const std::vector<std::byte> file = Write();
    const auto readWith = [&file](auto change)
    {
        PipelineCacheFileHeader device = TestDevice();
        change(device);
        return Read(file, device);
    };
    using Header = PipelineCacheFileHeader;
    CHECK(readWith([](Header& h) { ++h.m_vendorId; }) == PipelineCacheLoadStatus::Incompatible);
    CHECK(readWith([](Header& h) { ++h.m_deviceId; }) == PipelineCacheLoadStatus::Incompatible);
    CHECK(readWith([](Header& h) { ++h.m_driverVersion; }) == PipelineCacheLoadStatus::Incompatible);
    CHECK(readWith([](Header& h) { h.m_pointerSize = 4; }) == PipelineCacheLoadStatus::Incompatible);
    CHECK(readWith([](Header& h) { h.m_pipelineCacheUuid[15] = 8; }) == PipelineCacheLoadStatus::Incompatible);

    std::vector<std::byte> newer = file;
    for (const std::byte version : {std::byte{1}, std::byte{3}}) // Format version.
    {
        newer[4] = version;
        CHECK(Read(newer, TestDevice()) == PipelineCacheLoadStatus::Incompatible);
    }
}
