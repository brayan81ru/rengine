#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/PipelineSetView.h>
#include <RealityCore/Material/MaterialProgramList.h>

#include <doctest/doctest.h>

#include <ostream> // doctest prints strings.
#include <string>

using namespace reality::core;

TEST_CASE("A list of material programs is written as it is read, and an error says its line")
{
    MaterialProgramList list;
    std::string error;
    REQUIRE(list.Parse("\xEF\xBB\xBF# comment\r\nFoliage WIND=1 QUALITY=2 # why\r\n\r\n\"My Shader\"\r\nCore_PBR\r\n",
                       error));
    CHECK(list.Add({"Core_PBR", {{"A", 3}}}));
    CHECK_FALSE(list.Add({"Core_PBR", {}}));
    const std::string text = list.Write();
    CHECK(text == "Core_PBR\nCore_PBR A=3\nFoliage QUALITY=2 WIND=1\n\"My Shader\"\n");
    MaterialProgramList again;
    REQUIRE(again.Parse(text, error));
    CHECK(again.GetPrograms() == list.GetPrograms());

    for (const char* const line : {"\"open", "\"a\"b", "X WIND", "X WIND=-1", "X WIND=4294967296", "X A=1 A=2"})
    {
        CHECK_FALSE(again.Parse(std::string("Other\n# c\n") + line, error));
        CHECK(error.starts_with("line 3: "));
    }
    CHECK(again.GetPrograms() == list.GetPrograms()); // Unchanged, without "Other".
}

TEST_CASE("A pipeline set that is damaged is rejected")
{
    AssetBuffer buffer = AssetBuffer::Allocate(64);
    REQUIRE_FALSE(buffer.IsEmpty());
    for (std::byte& byte : buffer.GetBytes())
    {
        byte = std::byte{0x5A};
    }
    PipelineSetView view;
    CHECK(PipelineSetView::Open(buffer.GetBytes(), view) == AssetReadResult::WrongFormat);
    CHECK(view.GetPrograms().empty());
}
