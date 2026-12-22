// The checks that .rmesh, .rmat and the manifest share, through AssetContainer and through each view.
#include "AssetImage.h"
#include "ScopedAssertRecorder.h"
#include "TestAssets.h"

#include <RealityCore/Assets/AssetContainer.h>
#include <RealityCore/Assets/ManifestView.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Assets/MeshView.h>
#include <RealityCore/Formats/AssetFileHeader.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints string_view.

#include <array>
#include <cstring>
#include <functional>
#include <limits>
#include <string_view>

using namespace reality::core;

namespace
{

// Reads everything that an opened view gives, so that a bad span is an access that a sanitizer can see.
template <class T>
std::uint64_t Touch(std::span<const T> values)
{
    std::uint64_t sum = 0;
    for (const std::byte value : std::as_bytes(values))
    {
        sum += std::to_integer<std::uint64_t>(value);
    }
    return sum;
}

std::uint64_t Touch(std::string_view text)
{
    return Touch(std::span(text.data(), text.size()));
}

std::uint64_t Touch(const MeshView& view)
{
    std::uint64_t sum = Touch(view.GetMaterialSlots()) + Touch(view.GetLods());
    for (const MeshMaterialSlot& slot : view.GetMaterialSlots())
    {
        sum += Touch(view.GetString(slot.m_name));
    }
    for (std::uint32_t lod = 0; lod < view.GetLods().size(); ++lod)
    {
        const MeshLodStreams& streams = view.GetStreams(lod);
        sum += Touch(view.GetSubmeshes(lod)) + Touch(streams.m_positions) + Touch(streams.m_attributes) +
               Touch(streams.m_texCoords1) + Touch(streams.m_colors) + Touch(streams.m_indices);
    }
    return sum;
}

std::uint64_t Touch(const MaterialView& view)
{
    std::uint64_t sum = Touch(view.GetShader()) + Touch(view.GetParameters()) + Touch(view.GetTextures());
    for (const MaterialParameter& parameter : view.GetParameters())
    {
        sum += Touch(view.GetString(parameter.m_name));
    }
    for (const MaterialTexture& texture : view.GetTextures())
    {
        sum += Touch(view.GetString(texture.m_name));
    }
    return sum;
}

std::uint64_t Touch(const ManifestView& view)
{
    std::uint64_t sum = Touch(view.GetEntries());
    for (const ManifestEntry& entry : view.GetEntries())
    {
        sum += Touch(view.GetPath(entry)) + Touch(view.GetDependencies(entry));
    }
    return sum;
}

struct Format
{
    const char* name;
    std::vector<std::byte> file;
    AssetImage image;
    std::function<AssetReadResult(std::span<const std::byte>)> open; // Touches the view on success.
    std::function<std::vector<std::byte>(const AssetImage&)> build;
};

template <class View>
AssetReadResult OpenAndTouch(std::span<const std::byte> file)
{
    View view;
    const AssetReadResult result = View::Open(file, view);
    if (result == AssetReadResult::Success)
    {
        CHECK(Touch(view) > 0);
    }
    return result;
}

std::array<Format, 3> MakeFormats()
{
    const TestMesh mesh;
    const TestMaterial material;
    const TestManifest manifest(TestManifest::SampleAssets());
    return {Format{"rmesh", mesh.Build(), mesh.MakeImage(), OpenAndTouch<MeshView>,
                   [](const AssetImage& image) { return TestMesh::Build(image); }},
            Format{"rmat", material.Build(), material.MakeImage(), OpenAndTouch<MaterialView>,
                   [](const AssetImage& image) { return TestMaterial::Build(image); }},
            Format{"rmanifest", manifest.Build(), manifest.MakeImage(), OpenAndTouch<ManifestView>,
                   [](const AssetImage& image) { return TestManifest::Build(image); }}};
}

AssetReadResult Open(const Format& format, std::span<const std::byte> bytes)
{
    const AssetBuffer buffer = AssetImage::ToBuffer(bytes);
    return format.open(buffer.GetBytes());
}

template <class T>
void Patch(std::vector<std::byte>& file, std::size_t offset, const T& value)
{
    std::memcpy(file.data() + offset, &value, sizeof(value));
}

} // namespace

TEST_CASE("Assets: valid containers open")
{
    for (const Format& format : MakeFormats())
    {
        CAPTURE(format.name);
        CHECK(Open(format, format.file) == AssetReadResult::Success);
    }
}

TEST_CASE("Assets: a container truncated at any length or with a byte too many is rejected")
{
    for (const Format& format : MakeFormats())
    {
        CAPTURE(format.name);
        for (std::size_t length = 0; length < format.file.size(); ++length)
        {
            CAPTURE(length);
            const AssetReadResult result = Open(format, std::span(format.file).first(length));
            CHECK(result == (length < sizeof(AssetFileHeader) ? AssetReadResult::WrongFormat
                                                              : AssetReadResult::Corrupt));
        }
        std::vector<std::byte> longer = format.file;
        longer.push_back(std::byte{0});
        CHECK(Open(format, longer) == AssetReadResult::Corrupt);
    }
}

TEST_CASE("Assets: wrong magic, version, header fields and hashes")
{
    for (const Format& format : MakeFormats())
    {
        CAPTURE(format.name);
        const auto with = [&format](std::size_t offset, auto value) {
            std::vector<std::byte> file = format.file;
            Patch(file, offset, value);
            return Open(format, file);
        };
        CHECK(with(0, std::uint32_t{0x12345678}) == AssetReadResult::WrongFormat);
        CHECK(with(offsetof(AssetFileHeader, m_formatVersion), std::uint16_t{2}) ==
              AssetReadResult::UnsupportedVersion);
        CHECK(with(offsetof(AssetFileHeader, m_headerSize), std::uint16_t{48}) == AssetReadResult::Corrupt);
        CHECK(with(offsetof(AssetFileHeader, m_tableHash), std::uint64_t{1}) == AssetReadResult::Corrupt);
        CHECK(with(offsetof(AssetFileHeader, m_sectionCount), std::uint32_t{0}) == AssetReadResult::Corrupt);
        CHECK(with(offsetof(AssetFileHeader, m_sectionCount), std::numeric_limits<std::uint32_t>::max()) ==
              AssetReadResult::Corrupt);
        // The last byte belongs to the last section.
        std::vector<std::byte> file = format.file;
        file.back() ^= std::byte{1};
        CHECK(Open(format, file) == AssetReadResult::Corrupt);
    }
}

TEST_CASE("Assets: sizes and offsets that overflow are rejected")
{
    constexpr std::uint64_t kMax = std::numeric_limits<std::uint64_t>::max();
    for (const Format& format : MakeFormats())
    {
        CAPTURE(format.name);
        const auto with = [&format](auto change) {
            std::vector<std::byte> file = format.file;
            AssetSectionRecord record = AssetImage::GetRecord(file, 0);
            change(record);
            AssetImage::SetRecord(file, 0, record);
            return Open(format, file);
        };
        const auto corrupt = AssetReadResult::Corrupt;
        CHECK(with([](AssetSectionRecord& r) { r.m_offset = kMax - 15; }) == corrupt);
        CHECK(with([](AssetSectionRecord& r) { r.m_size = kMax - r.m_stride + 1; }) == corrupt);
        // offset + size wraps around to a small number.
        CHECK(with([](AssetSectionRecord& r) {
                  r.m_stride = 16;
                  r.m_size = kMax - 15;
              }) == corrupt);
        CHECK(with([](AssetSectionRecord& r) { r.m_offset += 16; }) == corrupt);
        CHECK(with([](AssetSectionRecord& r) { r.m_size = 0; }) == corrupt);
        CHECK(with([](AssetSectionRecord& r) { r.m_stride = 0; }) == corrupt);
        CHECK(with([](AssetSectionRecord& r) { r.m_stride += 1; }) == corrupt);
        CHECK(with([](AssetSectionRecord& r) { r.m_type = 0; }) == corrupt);
        CHECK(with([](AssetSectionRecord& r) { r.m_type = 1000; }) == corrupt); // Out of order.
        CHECK(with([](AssetSectionRecord& r) { r.m_flags |= 2; }) == AssetReadResult::UnsupportedFeature);
    }
}

TEST_CASE("Assets: an unknown section is skipped unless it is required")
{
    for (Format& format : MakeFormats())
    {
        CAPTURE(format.name);
        const std::array<std::byte, 7> data{};
        AssetImage image = format.image;
        image.Set(900, 3, 1, data, 0);
        std::vector<std::byte> file = format.build(image);
        CHECK(Open(format, file) == AssetReadResult::Success);
        // Its hash is not checked.
        file.back() ^= std::byte{1};
        CHECK(Open(format, file) == AssetReadResult::Success);

        image.Set(900, 3, 1, data, AssetImage::kRequired);
        CHECK(Open(format, format.build(image)) == AssetReadResult::UnsupportedFeature);
    }
}

TEST_CASE("Assets: a known section with another stride or index is rejected")
{
    for (Format& format : MakeFormats())
    {
        CAPTURE(format.name);
        const std::array<std::byte, 8> data{};
        AssetImage image = format.image;
        image.Set(1, 1, 8, data); // The first section of the three formats has one index.
        CHECK(Open(format, format.build(image)) == AssetReadResult::Corrupt);
        image = format.image;
        image.Set(1, 0, 8, data);
        CHECK(Open(format, format.build(image)) == AssetReadResult::Corrupt);
    }
}

TEST_CASE("Assets: changing any bit of a container never breaks the reader")
{
    for (const Format& format : MakeFormats())
    {
        CAPTURE(format.name);
        for (std::size_t offset = 0; offset < format.file.size(); ++offset)
        {
            for (int bit = 0; bit < 8; ++bit)
            {
                std::vector<std::byte> file = format.file;
                file[offset] ^= static_cast<std::byte>(1u << bit);
                Open(format, file);
                // With the hashes of the change, so that it reaches the rules of the format. Twice, because a
                // change of the table itself is hashed by the second step only.
                AssetImage::Rehash(file);
                Open(format, file);
            }
        }
    }
}

TEST_CASE("Assets: AssetContainer gives the sections that the file has")
{
    constexpr std::array kRules{AssetSectionRule{5, 4, 3}};
    const std::vector<std::uint32_t> values{1, 2, 3};
    AssetImage image;
    image.SetArray(std::uint32_t{5}, values, 0);
    image.SetArray(std::uint32_t{5}, values, 2);
    const AssetBuffer buffer = AssetImage::ToBuffer(image.Build(7, 1));

    AssetContainer container;
    REQUIRE(AssetContainer::Open(buffer.GetBytes(), 7, 1, kRules, container) == AssetReadResult::Success);
    enum class Section : std::uint32_t
    {
        Values = 5
    };
    CHECK(container.GetArray<std::uint32_t>(Section::Values, 2).size() == 3);
    CHECK(container.GetArray<std::uint32_t>(Section::Values, 2)[2] == 3);
    CHECK(container.GetArray<std::uint32_t>(Section::Values, 1).empty());
    CHECK(container.Find(4) == nullptr);

    // It does not change when it fails.
    CHECK(AssetContainer::Open(buffer.GetBytes(), 8, 1, kRules, container) == AssetReadResult::WrongFormat);
    CHECK(container.Find(5, 0) != nullptr);
}

TEST_CASE("Assets: AssetBuffer is aligned, movable and empty without memory")
{
    AssetBuffer buffer = AssetBuffer::Allocate(3);
    REQUIRE(buffer.GetBytes().size() == 3);
    CHECK(reinterpret_cast<std::uintptr_t>(buffer.GetBytes().data()) % 16 == 0);
    const std::byte* const data = buffer.GetBytes().data();
    AssetBuffer moved = std::move(buffer);
    CHECK(moved.GetBytes().data() == data);
    CHECK(buffer.IsEmpty()); // NOLINT(bugprone-use-after-move): the contract says it is empty.
    CHECK(AssetBuffer::Allocate(0).IsEmpty());
    CHECK(AssetBuffer::Allocate(std::numeric_limits<std::size_t>::max() / 2).IsEmpty());
}
