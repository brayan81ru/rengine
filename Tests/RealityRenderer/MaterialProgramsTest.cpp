#include "Material/IMaterialPass.h"
#include "Material/MaterialProgram.h"
#include "Material/MaterialPrograms.h"
#include "TestMaterialShaders.h"

#include "../RealityCore/MemoryLogSink.h"
#include "../RealityCore/ScopedLogSink.h"
#include "../RealityRHI/Gpu/ScopedCVar.h"

#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Material/MaterialParameterCode.h>
#include <RealityCore/Material/MaterialProgramRef.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <doctest/doctest.h>

#include <algorithm>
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
using reality::rendercore::PipelineUrgency;

namespace
{

// A pass whose pipelines have the status that the test says.
class FakePass final : public IMaterialPass
{
public:
    void AddProgram(MaterialProgramId id, const MaterialProgram& program, PipelineUrgency urgency) override
    {
        CHECK(static_cast<std::size_t>(id) == programs.size());
        programs.push_back(program);
        urgencies.push_back(urgency);
        meshlets.push_back(nextMeshlet);
        const bool isFailed = program.shader == failedShader;
        statuses.push_back(isFailed ? PipelineStatus::Failed : next);
    }

    void RaiseProgram(MaterialProgramId id, PipelineUrgency urgency) override
    {
        PipelineUrgency& current = urgencies.at(static_cast<std::size_t>(id));
        current = std::min(current, urgency);
    }

    PipelineStatus GetMeshletStatus(MaterialProgramId id) const override
    {
        return meshlets.at(static_cast<std::size_t>(id));
    }

    PipelineStatus GetProgramStatus(MaterialProgramId id) const override
    {
        return statuses.at(static_cast<std::size_t>(id));
    }

    std::string failedShader;
    PipelineStatus next = PipelineStatus::Ready;
    PipelineStatus nextMeshlet = PipelineStatus::Ready;
    std::vector<MaterialProgram> programs;
    std::vector<PipelineUrgency> urgencies;
    std::vector<PipelineStatus> meshlets;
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
    std::vector<PipelineUrgency> urgencies(5, PipelineUrgency::Predicted);
    urgencies[0] = PipelineUrgency::Required;
    CHECK(f.first.urgencies == urgencies);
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
    const std::uint32_t version = programs->GetVersion();
    f.first.next = f.second.next = PipelineStatus::Pending;
    const MaterialProgramId id = programs->Request(f.MakeOther());
    CHECK(programs->Request(f.MakeOther()) == id);
    CHECK(f.first.urgencies.back() == PipelineUrgency::InUse);
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback);

    f.first.statuses.back() = PipelineStatus::Ready;
    programs->Update();
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback);
    f.second.statuses.back() = PipelineStatus::Ready;
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback); // Only Update changes it.
    CHECK(programs->GetVersion() == version);
    programs->Update();
    CHECK(programs->GetVersion() == version + 1);
    CHECK(programs->GetUsable(id) == id);
}

TEST_CASE("MaterialPrograms: a prepared one is predicted until a material uses it")
{
    ProgramsFixture f;
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    f.first.next = PipelineStatus::Pending;
    using reality::core::MaterialProgramRef;
    // kPlain with its option at 1 is kStripes, which is there; the last three are wrong.
    const std::vector<MaterialProgramRef> refs{{TestMaterialShaders::kPlain, {{"MATERIAL_STRIPES", 1}}},
                                               {"Missing", {}},
                                               {TestMaterialShaders::kPlain, {{"MISSING", 1}}},
                                               {TestMaterialShaders::kPlain, {{"MATERIAL_STRIPES", 2}}}};
    programs->Prewarm(refs);
    CHECK(programs->GetCount() == 5);
    CHECK(f.log->m_entries.size() == 3);
}

TEST_CASE("MaterialPrograms: a generated shader is named by its material, and the list of the game foresees it")
{
    ProgramsFixture f;
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    programs->Prewarm(std::vector<reality::core::MaterialProgramRef>{{"Materials/Known.rmat", {}}});
    f.log->m_entries.clear(); // Its shader is not given: see the test of the graphs of the list.
    const auto request = [&](const char* name, const char* path) {
        reality::core::MaterialShaderDesc desc;
        desc.m_name = name;
        desc.m_shaderBase = "Core_PBR";
        desc.m_shader = path;
        const auto shared = std::make_shared<const reality::core::MaterialShaderDesc>(desc);
        return programs->Request(MaterialPrograms::MakeDefaultProgram(f.registry, *shared), shared);
    };
    const MaterialProgramId known = request("Materials/Known.rmat", "Generated/1");
    CHECK(programs->GetUnforeseen().empty());
    CHECK(f.log->m_entries.empty());
    CHECK(request("Materials/Copy.rmat", "Generated/1") == known); // The same code.
    CHECK(request("Materials/New.rmat", "Generated/2") != known);
    REQUIRE(programs->GetUnforeseen().size() == 1);
    CHECK(programs->GetUnforeseen()[0] == reality::core::MaterialProgramRef{"Materials/New.rmat", {}});
}

TEST_CASE("MaterialPrograms: the graphs of the list are requested by Prewarm, and one without its shader is logged")
{
    ProgramsFixture f;
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    reality::core::GeneratedMaterialShader shader;
    reality::core::MaterialShaderDesc desc;
    desc.m_name = "Materials/Known.rmat";
    desc.m_shaderBase = "Core_PBR";
    desc.m_shader = "Generated/1";
    shader.m_desc = std::make_shared<const reality::core::MaterialShaderDesc>(desc);
    const std::uint32_t count = programs->GetCount();
    programs->Prewarm(std::vector<reality::core::MaterialProgramRef>{{"Materials/Known.rmat", {}},
                                                                     {"Materials/Gone.rmat", {}}},
                      std::span(&shader, 1));
    REQUIRE(programs->GetCount() == count + 1);
    CHECK(f.first.programs.back().shader == "Generated/1");
    CHECK(f.first.urgencies.back() == PipelineUrgency::Predicted);
    CHECK(f.log->m_entries.size() == 1);
    // Its material finds it there.
    programs->Request(MaterialPrograms::MakeDefaultProgram(f.registry, *shader.m_desc), shader.m_desc);
    CHECK(programs->GetCount() == count + 1);
    CHECK(programs->GetUnforeseen().empty());
}

TEST_CASE("MaterialPrograms: only what is pending can be hidden, and mesh shaders are used when they all are ready")
{
    ProgramsFixture f;
    f.first.nextMeshlet = PipelineStatus::Pending;
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    CHECK_FALSE(programs->AreMeshletsReady());
    CHECK(programs->GetUsable(MaterialProgramId{1}) == MaterialProgramId{1}); // With the index buffer.
    f.first.meshlets.assign(5, PipelineStatus::Ready);
    programs->Update();
    CHECK(programs->AreMeshletsReady());

    // From then on, a new one waits for its mesh shaders, and the others go on with theirs.
    const MaterialProgramId id = programs->Request(f.MakeOther());
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback);
    CHECK(programs->AreMeshletsReady());
    CHECK_FALSE(programs->IsHidden(id));
    const std::uint32_t version = programs->GetVersion();
    {
        const ScopedCVar hide("r.Pipelines.HideUnready", true);
        programs->Update();
        CHECK(programs->IsHidden(id));
        CHECK_FALSE(programs->IsHidden(MaterialProgramId{1}));
        CHECK(programs->GetVersion() != version);
        f.first.statuses.back() = PipelineStatus::Failed;
        programs->Update();
        CHECK_FALSE(programs->IsHidden(id)); // It would never appear.
    }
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

TEST_CASE("MaterialPrograms: the passes of another view get every program, and decide while they are there")
{
    ProgramsFixture f;
    const auto programs = MaterialPrograms::Create(f.registry, f.passes);
    REQUIRE(programs);
    const MaterialProgramId id = programs->Request(f.MakeOther());
    const std::uint32_t version = programs->GetVersion();

    FakePass ready;
    FakePass pending;
    const std::array<IMaterialPass*, 1> readyPasses{&ready};
    programs->AddPasses(readyPasses);
    CHECK(ready.programs == f.first.programs);
    CHECK(ready.urgencies.front() == PipelineUrgency::Required);
    CHECK(ready.urgencies.back() == PipelineUrgency::Predicted);
    CHECK(programs->GetUsable(id) == id);
    CHECK(programs->GetVersion() == version); // What the other views keep is valid.

    pending.next = PipelineStatus::Pending;
    const std::array<IMaterialPass*, 1> pendingPasses{&pending};
    programs->AddPasses(pendingPasses);
    CHECK(programs->GetUsable(id) == MaterialProgramId::Fallback);
    programs->RemovePasses(pendingPasses);
    programs->Update();
    CHECK(programs->GetUsable(id) == id);
}
