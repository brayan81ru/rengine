#include "CookFixture.h"

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/PipelineSetView.h>
#include <RealityCore/Formats/PipelineSetFormat.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <doctest/doctest.h>

#include <algorithm>
#include <ostream> // doctest prints strings.
#include <string>
#include <string_view>
#include <vector>

using namespace reality::core;

namespace
{

void Register(MaterialShaderRegistry& registry)
{
    CoreMaterialShaders::Register(registry);
    MaterialShaderDesc shader;
    shader.m_name = "Stripes";
    shader.m_shaderBase = "Core_PBR";
    shader.m_shader = "Test/Stripes/Stripes";
    shader.m_options = {{"MATERIAL_STRIPES", 2, 0}};
    REQUIRE(registry.AddShader(std::move(shader)));
    registry.Freeze();
}

// Each program of the set as a line of Pipelines.txt.
std::vector<std::string> ReadPrograms(const std::vector<std::byte>& bytes)
{
    AssetBuffer buffer = AssetBuffer::Allocate(bytes.size());
    REQUIRE_FALSE(buffer.IsEmpty());
    std::ranges::copy(bytes, buffer.GetBytes().begin());
    PipelineSetView view;
    REQUIRE(PipelineSetView::Open(buffer.GetBytes(), view) == AssetReadResult::Success);
    std::vector<std::string> programs;
    for (const PipelineSetProgram& program : view.GetPrograms())
    {
        std::string line(view.GetString(program.m_shader));
        for (const MaterialOption& option : view.GetOptions(program))
        {
            line += " " + std::string(view.GetString(option.m_name)) + "=" + std::to_string(option.m_value);
        }
        programs.push_back(line);
    }
    return programs;
}

std::string Name()
{
    return std::string(PipelineSetFormat::kFileName);
}

} // namespace

TEST_CASE("The pipeline set has each program of the masters and of the list once, with the same bytes each cook")
{
    MaterialShaderRegistry registry;
    Register(registry);
    CookFixture fixture;
    for (int i = 0; i < 1000; ++i)
    {
        fixture.Write("M" + std::to_string(i) + ".rmaterial", std::string_view(R"({"shader": "Stripes"})"));
    }
    fixture.Write("Instance.rmatinst", std::string_view(R"({"parent": "M0.rmat"})"));
    fixture.GetOptions().cacheDirectory = fixture.GetOutput().parent_path() / "cache";
    fixture.GetOptions().pipelineListFile = fixture.GetSource() / "Pipelines.txt";
    REQUIRE(fixture.Cook({}, &registry));
    CHECK(ReadPrograms(fixture.ReadOutput().at(Name())) == std::vector<std::string>{"Stripes MATERIAL_STRIPES=0"});

    fixture.Write("Striped.rmaterial",
                  std::string_view(R"({"shader": "Stripes", "options": {"MATERIAL_STRIPES": 1}})"));
    // One that the materials have, one of its own, and two that cannot be.
    fixture.Write("Pipelines.txt",
                  std::string_view("Stripes\nCore_PBR\nMissing\nStripes MATERIAL_STRIPES=7\n"));
    REQUIRE(fixture.Cook({}, &registry));
    const auto first = fixture.ReadOutput().at(Name());
    CHECK(ReadPrograms(first) == std::vector<std::string>{"Stripes MATERIAL_STRIPES=0", "Stripes MATERIAL_STRIPES=1",
                                                          "Core_PBR"});
    CHECK(fixture.GetWarnings().find("\"Missing\" is not registered") != std::string::npos);
    CHECK(fixture.GetWarnings().find("MATERIAL_STRIPES=7") != std::string::npos);
    CHECK(fixture.GetWarnings().find("SPIR-V") == std::string::npos);

    fixture.GetOptions().shaderDirectory = fixture.GetOutput().parent_path() / "no-shaders";
    REQUIRE(fixture.Cook({}, &registry));
    CHECK(fixture.ReadOutput().at(Name()) == first);
    CHECK(fixture.GetWarnings().find("\"Stripes\" has no compiled SPIR-V: "
                                     "Test/Stripes/Stripes.gbufferPS.MATERIAL_STRIPES-1.spv") != std::string::npos);

    fixture.Write("Pipelines.txt", std::string_view("Core_PBR\nStripes X\n"));
    CHECK_FALSE(fixture.Cook({}, &registry));
    CHECK(fixture.GetErrors().find("Pipelines.txt: line 2") != std::string::npos);
}
