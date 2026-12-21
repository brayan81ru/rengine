#include <RealityCore/Reflection/TypeBuilder.h>
#include <RealityCore/Serialization/ArchiveSerializer.h>

#include "AllocationCounter.h"
#include "ArchiveImage.h"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

using namespace reality::core;

namespace
{

struct Item
{
    bool m_flag = false;
    std::string m_label;
};

struct Box
{
    std::vector<Item> m_items;
    std::vector<Box> m_boxes;
    double m_weight = 0.0;
};

void Register(TypeRegistry& registry)
{
    TypeBuilder<Item>(registry, "Item").Property<&Item::m_flag>("Flag").Property<&Item::m_label>("Label");
    TypeBuilder<Box>(registry, "Box")
        .Property<&Box::m_items>("Items")
        .Property<&Box::m_boxes>("Boxes")
        .Property<&Box::m_weight>("Weight");
    registry.Freeze();
}

// A sweep must never ask for memory out of proportion to these small files.
struct AllocationLimit
{
    AllocationLimit() { AllocationCounter::FailAllocationsLargerThan(64 * 1024); }
    ~AllocationLimit() { AllocationCounter::FailAllocationsLargerThan(0); }
};

std::vector<std::byte> MakeArchive(const ArchiveSerializer& serializer)
{
    const Box box{{Item{true, "one"}, Item{false, "d\xC3\xB3s"}}, {Box{{Item{true, ""}}, {}, 1.0}}, 2.5};
    return *serializer.Write(box);
}

} // namespace

TEST_CASE("ArchiveSerializer: every truncation is rejected")
{
    TypeRegistry registry;
    Register(registry);
    const ArchiveSerializer serializer(registry);
    const std::vector<std::byte> archive = MakeArchive(serializer);

    const AllocationLimit limit;
    Box box;
    for (std::size_t size = 0; size < archive.size(); ++size)
    {
        // An exact-size copy, so that an overread leaves the allocation.
        std::vector<std::byte> cut(archive.begin(), archive.begin() + static_cast<std::ptrdiff_t>(size));
        CHECK(serializer.Read(cut, box) != ArchiveReadResult::Success);

        // Also when the header and the hash agree with the new size.
        if (size >= sizeof(ArchiveHeader))
        {
            const std::uint64_t fileSize = size;
            std::memcpy(cut.data() + offsetof(ArchiveHeader, m_fileSize), &fileSize, sizeof(fileSize));
            ArchiveHeader header;
            std::memcpy(&header, cut.data(), sizeof(header));
            if (size >= header.m_dataOffset)
            {
                header.m_dataSize = size - header.m_dataOffset;
                std::memcpy(cut.data(), &header, sizeof(header));
            }
            ArchiveImage::Rehash(cut);
            CHECK(serializer.Read(cut, box) == ArchiveReadResult::Corrupt);
        }
    }
}

TEST_CASE("ArchiveSerializer: any altered byte is detected or harmless")
{
    TypeRegistry registry;
    Register(registry);
    const ArchiveSerializer serializer(registry);
    const std::vector<std::byte> archive = MakeArchive(serializer);

    const AllocationLimit limit;
    for (std::size_t position = 0; position < archive.size(); ++position)
    {
        for (const unsigned mask : {0x01U, 0x02U, 0x10U, 0x80U, 0xFFU})
        {
            std::vector<std::byte> altered = archive;
            altered[position] ^= static_cast<std::byte>(mask);
            Box box;
            const ArchiveReadResult direct = serializer.Read(altered, box);
            // The root id is outside the hash, but it is checked on its own.
            CHECK(direct != ArchiveReadResult::Success);

            // With a matching hash the validation behind it is what stands. Success is possible:
            // an altered letter or number is still a valid one.
            ArchiveImage::Rehash(altered);
            static_cast<void>(serializer.Read(altered, box));
            static_cast<void>(serializer.Write(box));
        }
    }
}

TEST_CASE("ArchiveSerializer: rejects invalid values and counts")
{
    TypeRegistry registry;
    Register(registry);
    const ArchiveSerializer serializer(registry);
    const AllocationLimit limit;

    const auto read = [&serializer](const ArchiveImage& image)
    {
        Box box;
        return serializer.Read(image.Build("Box"), box);
    };
    const auto items = []
    {
        ArchiveImage image;
        image.Scalar("Bool", TypeKind::Bool)
            .Scalar("String", TypeKind::String)
            .Struct("Item", {{"Flag", "Bool"}, {"Label", "String"}})
            .Composite("Array<Item>", TypeKind::Array, "Item")
            .Struct("Box", {{"Items", "Array<Item>"}});
        return image;
    };
    const auto withItem = [&items](std::uint8_t flag, std::string_view label)
    {
        ArchiveImage image = items();
        image.Data().Write<std::uint64_t>(1);
        image.Data().Write(flag);
        image.Data().WriteString(label);
        return image;
    };

    CHECK(read(withItem(1, "ok")) == ArchiveReadResult::Success);
    CHECK(read(withItem(2, "ok")) == ArchiveReadResult::Corrupt);
    CHECK(read(withItem(1, "\xC0\x80")) == ArchiveReadResult::Corrupt);

    for (const std::uint64_t count : {std::uint64_t{1}, std::uint64_t{1} << 40,
                                      std::numeric_limits<std::uint64_t>::max()})
    {
        ArchiveImage image = items();
        image.Data().Write(count);
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }

    ArchiveImage trailing = items();
    trailing.Data().Write<std::uint64_t>(0);
    trailing.Data().Write<std::uint8_t>(0);
    CHECK(read(trailing) == ArchiveReadResult::Corrupt);
}

TEST_CASE("ArchiveSerializer: rejects inconsistent schemas")
{
    TypeRegistry registry;
    Register(registry);
    const ArchiveSerializer serializer(registry);
    const AllocationLimit limit;

    const auto read = [&serializer](const ArchiveImage& image)
    {
        Box box;
        return serializer.Read(image.Build("Box"), box);
    };

    SUBCASE("a struct that contains itself by value")
    {
        ArchiveImage image;
        image.Struct("Box", {{"Other", "Loop"}}).Struct("Loop", {{"Back", "Box"}});
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }
    SUBCASE("a missing type")
    {
        ArchiveImage image;
        image.Struct("Box", {{"Weight", "Double"}});
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }
    SUBCASE("a repeated property")
    {
        ArchiveImage image;
        image.Scalar("Double", TypeKind::Double).Struct("Box", {{"Weight", "Double"}, {"Weight", "Double"}});
        image.Data().Write(1.0);
        image.Data().Write(1.0);
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }
    SUBCASE("an unknown kind")
    {
        ArchiveImage image;
        image.Scalar("Odd", static_cast<TypeKind>(200)).Struct("Box", {});
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }
    SUBCASE("a vector of strings")
    {
        ArchiveImage image;
        image.Scalar("String", TypeKind::String).Composite("Odd", TypeKind::Vector, "String", 3).Struct("Box", {});
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }
    SUBCASE("elements without data")
    {
        ArchiveImage image;
        image.Struct("Nothing", {})
            .Composite("List", TypeKind::Array, "Nothing")
            .Struct("Box", {{"Gone", "List"}});
        image.Data().Write(std::numeric_limits<std::uint64_t>::max());
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }
    SUBCASE("nesting beyond the limit, in an unknown property")
    {
        AllocationCounter::FailAllocationsLargerThan(0); // The file itself is big.
        ArchiveImage image;
        image.Composite("Deep", TypeKind::Array, "Deep").Struct("Box", {{"Gone", "Deep"}});
        for (std::uint32_t level = 0; level < 100000; ++level)
        {
            image.Data().Write<std::uint64_t>(1);
        }
        image.Data().Write<std::uint64_t>(0);
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }
    SUBCASE("a long chain of structs")
    {
        AllocationCounter::FailAllocationsLargerThan(0);
        ArchiveImage image;
        std::vector<std::string> names{"Box"};
        for (std::uint32_t level = 0; level < 5000; ++level)
        {
            names.push_back("S" + std::to_string(level));
        }
        for (std::size_t level = 0; level + 1 < names.size(); ++level)
        {
            image.Struct(names[level], {{"Next", names[level + 1]}});
        }
        image.Struct(names.back(), {});
        CHECK(read(image) == ArchiveReadResult::Corrupt);
    }
}

TEST_CASE("ArchiveSerializer: empty structs that fan out do not take exponential time")
{
    TypeRegistry registry;
    Register(registry);
    const ArchiveSerializer serializer(registry);

    ArchiveImage image;
    std::vector<std::string> names;
    for (std::uint32_t level = 0; level < 64; ++level)
    {
        names.push_back("E" + std::to_string(level));
    }
    for (std::size_t level = 0; level + 1 < names.size(); ++level)
    {
        image.Struct(names[level], {{"A", names[level + 1]}, {"B", names[level + 1]}});
    }
    image.Struct(names.back(), {}).Struct("Box", {{"Gone", names.front()}});

    Box box;
    CHECK(serializer.Read(image.Build("Box"), box) == ArchiveReadResult::Success);
}
