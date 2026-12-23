#include "Material/MaterialPrograms.h"

#include "Material/IMaterialPass.h"
#include "Material/MaterialProgram.h"
#include "Material/ProgramStatus.h"
#include "RendererLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <algorithm>
#include <cstddef>
#include <deque>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace reality::renderer
{
namespace
{

using rendercore::PipelineStatus;

constexpr const char* kFallbackShader = "Material/Fallback";

struct Entry
{
    MaterialProgram program;
    PipelineStatus status = PipelineStatus::Pending;
};

std::size_t ToPlace(MaterialProgramId id) noexcept
{
    return static_cast<std::size_t>(id);
}

} // namespace

struct MaterialPrograms::Impl
{
    explicit Impl(std::span<IMaterialPass* const> usedPasses)
        : passes(usedPasses.begin(), usedPasses.end())
    {
    }

    MaterialProgramId Add(const MaterialProgram& program, bool isBlocking)
    {
        const auto id = static_cast<MaterialProgramId>(entries.size());
        entries.push_back({program, PipelineStatus::Pending});
        for (IMaterialPass* const pass : passes)
        {
            pass->AddProgram(id, entries.back().program, isBlocking);
        }
        UpdateStatus(id);
        return id;
    }

    // One that failed may become ready, when its shader is reloaded. One that is ready never stops being so.
    void UpdateStatus(MaterialProgramId id)
    {
        Entry& entry = entries[ToPlace(id)];
        if (entry.status == PipelineStatus::Ready)
        {
            return;
        }
        PipelineStatus status = PipelineStatus::Ready;
        for (const IMaterialPass* const pass : passes)
        {
            status = ProgramStatus::Combine(status, pass->GetProgramStatus(id));
        }
        if (status == PipelineStatus::Failed && entry.status != PipelineStatus::Failed)
        {
            REALITY_LOG(LogRenderer, Error, "The material shader {} [{}] could not be used: the fallback is drawn",
                        entry.program.shader, entry.program.options.ToString());
        }
        entry.status = status;
        readyCount += status == PipelineStatus::Ready ? 1u : 0u;
    }

    std::vector<IMaterialPass*> passes;
    std::deque<Entry> entries; // By id. They never move.
    std::size_t readyCount = 0;
    std::vector<const core::ShaderBaseDesc*> shadingModels;
    std::unordered_map<std::string_view, std::uint32_t> shadingModelsByShader; // By m_lightingShader.
};

MaterialPrograms::MaterialPrograms(std::unique_ptr<Impl> impl) noexcept
    : m_impl(std::move(impl))
{
}

MaterialPrograms::~MaterialPrograms() = default;

std::unique_ptr<MaterialPrograms> MaterialPrograms::Create(const core::MaterialShaderRegistry& registry,
                                                           std::span<IMaterialPass* const> passes)
{
    REALITY_ASSERT_MSG(registry.IsFrozen(), "The registry of material shaders must be frozen");
    // The fallback has the surface and the shading model of Core_PBR.
    const core::ShaderBaseDesc* const standard = registry.FindShaderBase(core::CorePbrMaterial::kShader);
    if (standard == nullptr || standard->m_lightingShader != core::ShaderBaseDesc{}.m_lightingShader)
    {
        REALITY_LOG(LogRenderer, Error, "The registry of material shaders does not have {}, or it is another one",
                    core::CorePbrMaterial::kShader);
        return nullptr;
    }

    auto impl = std::make_unique<Impl>(passes);
    const auto addShadingModel = [&impl](const core::ShaderBaseDesc& base) {
        const auto number = static_cast<std::uint32_t>(impl->shadingModels.size());
        if (impl->shadingModelsByShader.try_emplace(base.m_lightingShader, number).second)
        {
            impl->shadingModels.push_back(&base);
        }
    };
    addShadingModel(*standard);
    static_assert(kStandardShadingModel == 0, "The first one");
    for (const core::ShaderBaseDesc* const base : registry.GetShaderBases())
    {
        addShadingModel(*base);
    }
    if (impl->shadingModels.size() > kMaxShadingModels)
    {
        REALITY_LOG(LogRenderer, Error, "The shader bases have {} shading models, and there can be {}",
                    impl->shadingModels.size(), kMaxShadingModels);
        return nullptr;
    }

    const MaterialProgramId fallback = impl->Add({standard, kFallbackShader, {}}, true);
    REALITY_ASSERT(fallback == MaterialProgramId::Fallback);
    if (impl->entries[ToPlace(fallback)].status != PipelineStatus::Ready)
    {
        return nullptr;
    }
    for (const core::MaterialShaderDesc* const shader : registry.GetShaders())
    {
        const MaterialProgram program = MakeDefaultProgram(registry, *shader);
        // Two names may have the same shader.
        if (std::ranges::find(impl->entries, program, &Entry::program) == impl->entries.end())
        {
            impl->Add(program, true);
        }
    }
    return std::unique_ptr<MaterialPrograms>(new MaterialPrograms(std::move(impl)));
}

MaterialProgram MaterialPrograms::MakeDefaultProgram(const core::MaterialShaderRegistry& registry,
                                                     const core::MaterialShaderDesc& shader)
{
    MaterialProgram program{registry.FindShaderBase(shader.m_shaderBase), shader.m_shader, {}};
    REALITY_ASSERT(program.shaderBase != nullptr);
    for (const core::MaterialOptionDesc& option : shader.m_options)
    {
        program.options.Set(option.m_name, option.m_defaultValue);
    }
    return program;
}

MaterialProgramId MaterialPrograms::Request(const MaterialProgram& program)
{
    REALITY_ASSERT(program.shaderBase != nullptr);
    const auto found = std::ranges::find(m_impl->entries, program, &Entry::program);
    return found != m_impl->entries.end() ? static_cast<MaterialProgramId>(found - m_impl->entries.begin())
                                          : m_impl->Add(program, false);
}

void MaterialPrograms::Update()
{
    if (m_impl->readyCount == m_impl->entries.size())
    {
        return;
    }
    for (std::size_t i = 0; i < m_impl->entries.size(); ++i)
    {
        m_impl->UpdateStatus(static_cast<MaterialProgramId>(i));
    }
}

MaterialProgramId MaterialPrograms::GetUsable(MaterialProgramId id) const noexcept
{
    REALITY_ASSERT(ToPlace(id) < m_impl->entries.size());
    return m_impl->entries[ToPlace(id)].status == PipelineStatus::Ready ? id : MaterialProgramId::Fallback;
}

std::uint32_t MaterialPrograms::GetReadyCount() const noexcept
{
    return static_cast<std::uint32_t>(m_impl->readyCount);
}

const MaterialProgram& MaterialPrograms::Get(MaterialProgramId id) const noexcept
{
    REALITY_ASSERT(ToPlace(id) < m_impl->entries.size());
    return m_impl->entries[ToPlace(id)].program;
}

std::uint32_t MaterialPrograms::GetCount() const noexcept
{
    return static_cast<std::uint32_t>(m_impl->entries.size());
}

std::uint32_t MaterialPrograms::GetShadingModel(const core::ShaderBaseDesc& shaderBase) const noexcept
{
    const auto found = m_impl->shadingModelsByShader.find(shaderBase.m_lightingShader);
    REALITY_ASSERT_MSG(found != m_impl->shadingModelsByShader.end(), "The base is not of the registry");
    return found != m_impl->shadingModelsByShader.end() ? found->second : kStandardShadingModel;
}

const std::vector<const core::ShaderBaseDesc*>& MaterialPrograms::GetShadingModels() const noexcept
{
    return m_impl->shadingModels;
}

} // namespace reality::renderer
