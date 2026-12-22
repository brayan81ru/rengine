#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Assets/AssetContainerWriter.h>
#include <RealityCore/Hash/Fnv1a64.h>

#include "ScopedAssertRecorder.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace reality::core;

namespace
{

constexpr std::uint32_t kMagic = 0x54534554;
constexpr std::uint16_t kVersion = 3;

enum class TestSection : std::uint32_t
{
    Numbers = 1,
    Bytes = 2
};

} // namespace

TEST_CASE("AssetContainerWriter: what it builds opens, in any order of the sections")
{
    const std::vector<std::uint32_t> first = {1, 2, 3};
    const std::vector<std::uint32_t> second = {4};
    const std::vector<std::uint8_t> bytes = {5, 6, 7, 8, 9};
    const auto numbers = static_cast<std::uint32_t>(TestSection::Numbers);
    const auto raw = static_cast<std::uint32_t>(TestSection::Bytes);

    AssetContainerWriter writer;
    writer.AddArray(numbers, 0, 0, first);
    writer.AddArray(numbers, 1, 0, second);
    writer.AddArray(raw, 0, 0, bytes);
    writer.AddArray(raw, 1, 0, std::vector<std::uint8_t>{}); // No section.
    AssetContainerWriter reversed;
    reversed.AddArray(raw, 0, 0, bytes);
    reversed.AddArray(numbers, 1, 0, second);
    reversed.AddArray(numbers, 0, 0, first);
    const std::vector<std::byte> file = writer.Build(kMagic, kVersion);
    CHECK(file == reversed.Build(kMagic, kVersion));

    // Open needs the alignment of the sections.
    struct alignas(AssetFileHeader::kSectionAlignment) Block
    {
        std::byte data[AssetFileHeader::kSectionAlignment];
    };
    std::vector<Block> blocks((file.size() + sizeof(Block) - 1) / sizeof(Block));
    std::memcpy(blocks.data(), file.data(), file.size());

    const AssetSectionRule rules[] = {{numbers, sizeof(std::uint32_t), 2}, {raw, sizeof(std::uint8_t), 2}};
    AssetContainer container;
    const std::span<const std::byte> aligned = std::as_bytes(std::span(blocks)).first(file.size());
    REQUIRE(AssetContainer::Open(aligned, kMagic, kVersion, rules, container)
            == AssetReadResult::Success);
    CHECK(std::ranges::equal(container.GetArray<std::uint32_t>(TestSection::Numbers, 0), first));
    CHECK(std::ranges::equal(container.GetArray<std::uint32_t>(TestSection::Numbers, 1), second));
    CHECK(std::ranges::equal(container.GetArray<std::uint8_t>(TestSection::Bytes), bytes));
    CHECK(container.Find(raw, 1) == nullptr);
}

TEST_CASE("AssetContainerWriter: a section that is repeated is an error of the program")
{
    AssetContainerWriter writer;
    const std::vector<std::uint32_t> data = {1};
    writer.AddArray(1, 0, 0, data);
    const ScopedAssertRecorder asserts;
    writer.AddArray(1, 0, 0, data);
    CHECK(asserts.GetCount() == (REALITY_SHIPPING ? 0u : 1u));
}
