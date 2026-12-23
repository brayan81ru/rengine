#include "Material/IMaterialPass.h"
#include "Material/MaterialProgram.h"
#include "Material/MaterialPrograms.h"
#include "TestMaterialShaders.h"

#include "../RealityCore/MemoryLogSink.h"
#include "../RealityCore/ScopedLogSink.h"

#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialParameterCode.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

using namespace reality::renderer;
using reality::core::MaterialShaderRegistry;
using reality::rendercore::PipelineStatus;

namespace
{

// A pass whose pipelines have the status that the test says.
class FakePass final : public IMaterialPass
{
public:
    void AddProgram(MaterialProgramId id, const MaterialProgram& program, bool isBlocking) override
    {
        CHECK(static_cast<std::size_t>(id) == programs.size());
        programs.push_back(program);
        blocking.push_back(isBlocking);
        const bool isFailed = program.shader == failedShader;
        statuses.push_back(isFailed ? PipelineStatus::Failed : isBlocking ? PipelineStatus::Ready : next);
    }

    PipelineStatus GetProgramStatus(MaterialProgramId id) const override
    {
        return statuses.at(static_cast<std::size_t>(id));
    }

    std::string failedShader;
    PipelineStatus next = PipelineStatus::Pending;
    std::vector<MaterialProgram> programs;
    std::vector<bool> blocking;
    std::vector<PipelineStatus> statuses;
};

struct ProgramsFixture
{
    ProgramsFixture()
    {
        reality::core::CoreMaterialShaders::Register(registry);
        TestMaterialShaders::Register(registry);
        registry.Freeze();
    }

    MaterialProgram MakeProgram(const char* name) const
    {
        return MaterialPrograms::MakeDefaultProgram(registry, *registry.FindShader(name));
    }

    // With an option value that no material shader has by default.
    MaterialProgram MakeOther() const
    {
        MaterialProgram program = MakeProgram(TestMaterialShaders::kStripes);
        program.options = {};
        program.options.Set("MATERIAL_OTHER", 1);
        return program;
    }

    MaterialShaderRegistry registry;
    FakePass first;
    FakePass second;
    std::array<IMaterialPass*, 2> passes{&first, &second};
    std::shared_ptr<MemoryLogSink> log = std::make_shared<MemoryLogSink>();
    ScopedLogSink scopedLog{log};
};

} // namespace

TEST_CASE("MaterialPrograms: the fallback and those of the registry are requested to every pass before the first frame")
{
    ProgramsFixture f;
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    CHECK(programs->GetCount() == 5);
    CHECK(f.first.programs == f.second.programs);
    CHECK(f.first.blocking == std::vector<bool>(5, true));
    CHECK(f.first.programs[0].shader == "Material/Fallback");
    // The same shader with another default value of its option is another program.
    const MaterialProgramId stripes = programs->Request(f.MakeProgram(TestMaterialShaders::kStripes));
    const MaterialProgramId plain = programs->Request(f.MakeProgram(TestMaterialShaders::kPlain));
    CHECK(stripes != plain);
    CHECK(programs->Get(stripes).shader == programs->Get(plain).shader);
    CHECK(programs->Request(f.MakeProgram(TestMaterialShaders::kStripes)) == stripes);
    CHECK(programs->GetCount() == 5);
    CHECK(programs->GetUsable(stripes) == stripes);
    CHECK(f.log->m_entries.empty());
}

TEST_CASE("MaterialPrograms: the fallback in every pass until the last pipeline of all of them is ready")
{
    ProgramsFixture f;
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    const std::uint32_t ready = programs->GetReadyCount();
    const MaterialProgramId id = programs->Request(f.MakeOther());
    CHECK(programs->Request(f.MakeOther()) == id);
    CHECK_FALSE(f.first.blocking.back());
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback);

    f.first.statuses.back() = PipelineStatus::Ready;
    programs->Update();
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback);
    f.second.statuses.back() = PipelineStatus::Ready;
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback); // Only Update changes it.
    CHECK(programs->GetReadyCount() == ready);
    programs->Update();
    CHECK(programs->GetReadyCount() == ready + 1);
    CHECK(programs->GetUsable(id) == id);
}

TEST_CASE("MaterialPrograms: one that fails is logged once and recovers when its shader is reloaded")
{
    ProgramsFixture f;
    f.second.failedShader = "Test/Flat/Flat";
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    const MaterialProgramId id = programs->Request(f.MakeProgram(TestMaterialShaders::kFlat));
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback);
    programs->Update();
    REQUIRE(f.log->m_entries.size() == 1);
    CHECK(f.log->m_entries[0].m_message.find("Test/Flat/Flat") != std::string::npos);

    f.second.statuses[static_cast<std::size_t>(id)] = PipelineStatus::Ready;
    programs->Update();
    CHECK(programs->GetUsable(id) == id);
}

TEST_CASE("MaterialPrograms: nothing can be drawn without the fallback")
{
    ProgramsFixture f;
    f.first.failedShader = "Material/Fallback";
    CHECK(MaterialPrograms::Create(f.registry, f.passes) == nullptr);
    CHECK_FALSE(f.log->m_entries.empty());
}

TEST_CASE("MaterialPrograms: a shading model for each lighting shader, and 0 is that of Core_PBR")
{
    ProgramsFixture f;
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    REQUIRE(programs->GetShadingModels().size() == 2);
    CHECK(programs->GetShadingModel(*f.registry.FindShaderBase("Core_PBR")) == 0);
    CHECK(programs->GetShadingModel(*f.registry.FindShaderBase(TestMaterialShaders::kFlat)) == 1);
    CHECK(programs->GetShadingModels()[1]->m_lightingShader == "Test/Flat/Lighting");
}

// If it fails, the description has changed: replace the file with the text of the message.
TEST_CASE("MaterialPrograms: the parameters of the test shaders are those of their descriptions")
{
    const auto check = [](const reality::core::MaterialShaderDesc& desc, const char* folder) {
        const std::filesystem::path path =
            std::filesystem::path(REALITY_SHADER_SOURCE_DIR) / "Test" / folder / "MaterialParameters.hlsli";
        std::ifstream file(path, std::ios::binary);
        std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
        std::erase(text, '\r');
        CHECK(text == reality::core::MaterialParameterCode::Write(desc));
    };
    check(TestMaterialShaders::MakeFlat(), "Flat");
    check(TestMaterialShaders::MakeStripes(), "Stripes");
}
