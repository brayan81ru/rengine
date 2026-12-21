#include <RealityCore/Serialization/BinaryReader.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <vector>

using namespace reality::core;

TEST_CASE("BinaryWriter: little-endian, without padding, and read back from any address")
{
    BinaryWriter writer;
    writer.Write<std::uint8_t>(0xAB);
    writer.Write<std::uint32_t>(0x01020304);
    writer.Write(2.5);
    writer.WriteString("hi");
    CHECK(writer.GetSize() == 1 + 4 + 8 + 8 + 2);

    const std::array<std::byte, 1> patch{std::byte{0xCD}};
    writer.Overwrite(0, patch);
    const std::vector<std::byte> data = writer.Take();
    CHECK(writer.GetSize() == 0);
    CHECK(data[1] == std::byte{0x04});
    CHECK(data[4] == std::byte{0x01});

    BinaryReader reader(data);
    std::uint8_t first = 0;
    std::uint32_t second = 0;
    double third = 0.0;
    std::string text;
    CHECK(reader.Read(first));
    CHECK(reader.Read(second));
    CHECK(reader.Read(third));
    CHECK(reader.ReadString(text));
    CHECK(first == 0xCD);
    CHECK(second == 0x01020304);
    CHECK(third == 2.5);
    CHECK(text == "hi");
    CHECK(reader.GetRemaining() == 0);
    CHECK(reader.GetPosition() == data.size());
}

TEST_CASE("BinaryReader: a failed read changes neither the position nor the output")
{
    BinaryWriter writer;
    writer.Write<std::uint64_t>(std::numeric_limits<std::uint64_t>::max()); // A huge string length.
    const std::vector<std::byte> data = writer.Take();

    BinaryReader reader(data);
    std::string text = "kept";
    CHECK_FALSE(reader.ReadString(text));
    CHECK(text == "kept");
    CHECK(reader.GetPosition() == 0);
    CHECK_FALSE(reader.ReadSpan(data.size() + 1).has_value());
    CHECK_FALSE(reader.ReadSpan(std::numeric_limits<std::uint64_t>::max()).has_value());

    std::array<std::byte, 9> output{};
    CHECK_FALSE(reader.ReadBytes(output));
    CHECK(reader.GetPosition() == 0);
    CHECK(reader.ReadBytes({}));
}
