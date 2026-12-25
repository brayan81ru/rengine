#include "Material/MaterialPrograms.h"

#include "Material/IMaterialPass.h"
#include "Material/MaterialProgram.h"
#include "Material/ProgramStatus.h"
#include "RendererLogCategories.h"

#include <RealityCore/Assert/Assert.h>
#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Formats/CorePbrMaterial.h>
#include <RealityCore/Log/Log.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Material/MaterialProgramRef.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>

#include <algorithm>
#include <cstddef>
#include <deque>
#include <functional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace reality::renderer
{
namespace
{

using rendercore::PipelineStatus;
using rendercore::PipelineUrgency;

constexpr const char* kFallbackShader = "Material/Fallback";

core::CVar<bool> CVarHideUnready("r.Pipelines.HideUnready", false,
                                 "While the pipelines of a material are being created, does not draw its objects. "
                                 "Otherwise they are drawn in grey.");

struct Entry
{
    MaterialProgram program;
    PipelineStatus status = PipelineStatus::Pending;
    std::shared_ptr<const core::MaterialShaderDesc> generated{}; // nullptr if it is of the registry.
};

std::size_t ToPlace(MaterialProgramId id) noexcept
{
    return static_cast<std::size_t>(id);
}

} // namespace

struct MaterialPrograms::Impl
{
    Impl(const core::MaterialShaderRegistry& usedRegistry, std::span<IMaterialPass* const> usedPasses)
        : registry(usedRegistry)
        , passes(usedPasses.begin(), usedPasses.end())
    {
    }

    MaterialProgramId Add(const MaterialProgram& program, PipelineUrgency urgency,
                          std::shared_ptr<const core::MaterialShaderDesc> generated = nullptr)
    {
        const auto id = static_cast<MaterialProgramId>(entries.size());
        entries.push_back({program, PipelineStatus::Pending, std::move(generated)});
        for (IMaterialPass* const pass : passes)
        {
            pass->AddProgram(id, entries.back().program, urgency);
        }
        UpdateStatus(id);
        UpdateMeshlets();
        return id;
    }

    // The same, or the one that was already there, at least with that urgency.
    MaterialProgramId Require(const MaterialProgram& program, PipelineUrgency urgency,
                              std::shared_ptr<const core::MaterialShaderDesc> generated = nullptr)
    {
        const auto found = std::ranges::find(entries, program, &Entry::program);
        if (found == entries.end())
        {
            return Add(program, urgency, std::move(generated));
        }
        const auto id = static_cast<MaterialProgramId>(found - entries.begin());
        if (found->status == PipelineStatus::Pending)
        {
            for (IMaterialPass* const pass : passes)
            {
                pass->RaiseProgram(id, urgency);
            }
        }
        return id;
    }

    // As MaterialProgramRef names it.
    core::MaterialProgramRef Describe(const MaterialProgram& program, const core::MaterialShaderDesc* generated) const
    {
        core::MaterialProgramRef ref;
        if (generated != nullptr)
        {
            ref.m_shader = generated->m_name;
            return ref; // It has no options.
        }
        for (const core::MaterialShaderDesc* const shader : registry.GetShaders())
        {
            if (shader->m_shader == program.shader && registry.FindShaderBase(shader->m_shaderBase) == program.shaderBase)
            {
                ref.m_shader = shader->m_name;
                break;
            }
        }
        for (const rendercore::ShaderDefine& define : program.options.GetDefines())
        {
            ref.m_options.emplace(define.name, define.value);
        }
        return ref;
    }

    void UpdateMeshlets()
    {
        areMeshletsReady = true;
        for (std::size_t i = 0; i < entries.size(); ++i)
        {
            if (entries[i].status != PipelineStatus::Ready)
            {
                continue;
            }
            for (const IMaterialPass* const pass : passes)
            {
                areMeshletsReady = areMeshletsReady
                    && pass->GetMeshletStatus(static_cast<MaterialProgramId>(i)) == PipelineStatus::Ready;
            }
        }
    }

    PipelineStatus GetStatus(MaterialProgramId id) const
    {
        PipelineStatus status = PipelineStatus::Ready;
        for (const IMaterialPass* const pass : passes)
        {
            status = ProgramStatus::Combine(status, pass->GetProgramStatus(id));
            if (areMeshletsReady && status == PipelineStatus::Ready
                && pass->GetMeshletStatus(id) == PipelineStatus::Pending)
            {
                status = PipelineStatus::Pending; // See AreMeshletsReady.
            }
        }
        return status;
    }

    void SetStatus(Entry& entry, PipelineStatus status)
    {
        if (status == entry.status)
        {
            return;
        }
        if (status == PipelineStatus::Failed)
        {
            REALITY_LOG(LogRenderer, Error, "The material shader {} [{}] could not be used: the fallback is drawn",
                        entry.program.shader, entry.program.options.ToString());
        }
        ++version;
        readyCount -= entry.status == PipelineStatus::Ready ? 1u : 0u;
        readyCount += status == PipelineStatus::Ready ? 1u : 0u;
        entry.status = status;
    }

    // One that failed may become ready, when its shader is reloaded. One that is ready never stops being so, except with
    // more passes.
    void UpdateStatus(MaterialProgramId id)
    {
        Entry& entry = entries[ToPlace(id)];
        if (entry.status != PipelineStatus::Ready)
        {
            SetStatus(entry, GetStatus(id));
        }
    }

    const core::MaterialShaderRegistry& registry;
    std::vector<IMaterialPass*> passes;
    std::deque<Entry> entries; // By id. They never move.
    std::vector<core::MaterialProgramRef> unforeseen;
    std::set<std::string, std::less<>> foreseenGenerated; // Names that Prewarm has given.
    bool isExpecting = false; // Prewarm has said what the game is going to use.
    std::size_t readyCount = 0;
    std::uint32_t version = 0;
    bool isHiding = false; // r.Pipelines.HideUnready, in the last Update.
    bool areMeshletsReady = false;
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

    auto impl = std::make_unique<Impl>(registry, passes);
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

    const MaterialProgramId fallback = impl->Add({standard, kFallbackShader, {}}, PipelineUrgency::Required);
    REALITY_ASSERT(fallback == MaterialProgramId::Fallback);
    if (impl->entries[ToPlace(fallback)].status == PipelineStatus::Failed)
    {
        return nullptr;
    }
    for (const core::MaterialShaderDesc* const shader : registry.GetShaders())
    {
        // Two names may have the same shader.
        impl->Require(MakeDefaultProgram(registry, *shader), PipelineUrgency::Predicted);
    }
    return std::unique_ptr<MaterialPrograms>(new MaterialPrograms(std::move(impl)));
}

void MaterialPrograms::AddPasses(std::span<IMaterialPass* const> passes)
{
    for (IMaterialPass* const pass : passes)
    {
        for (std::size_t i = 0; i < m_impl->entries.size(); ++i)
        {
            const auto id = static_cast<MaterialProgramId>(i);
            pass->AddProgram(id, m_impl->entries[i].program,
                             id == MaterialProgramId::Fallback ? PipelineUrgency::Required : PipelineUrgency::Predicted);
        }
        m_impl->passes.push_back(pass);
    }
    for (std::size_t i = 0; i < m_impl->entries.size(); ++i)
    {
        m_impl->SetStatus(m_impl->entries[i], m_impl->GetStatus(static_cast<MaterialProgramId>(i)));
    }
    m_impl->UpdateMeshlets();
}

void MaterialPrograms::RemovePasses(std::span<IMaterialPass* const> passes) noexcept
{
    std::erase_if(m_impl->passes, [&passes](const IMaterialPass* pass) {
        return std::ranges::find(passes, pass) != passes.end();
    });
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

MaterialProgramId MaterialPrograms::Request(const MaterialProgram& program,
                                            std::shared_ptr<const core::MaterialShaderDesc> generated)
{
    REALITY_ASSERT(program.shaderBase != nullptr);
    const std::size_t count = m_impl->entries.size();
    const MaterialProgramId id = m_impl->Require(program, PipelineUrgency::InUse, generated);
    const bool isForeseen = generated && m_impl->foreseenGenerated.contains(generated->m_name);
    if (m_impl->isExpecting && m_impl->entries.size() != count && !isForeseen)
    {
        REALITY_LOG(LogRenderer, Warning,
                    "The material shader {} [{}] is not in the pipeline list of the game: it is compiled now",
                    generated ? generated->m_name : program.shader, program.options.ToString());
        m_impl->unforeseen.push_back(m_impl->Describe(program, generated.get()));
    }
    return id;
}

std::span<const core::MaterialProgramRef> MaterialPrograms::GetUnforeseen() const noexcept
{
    return m_impl->unforeseen;
}

void MaterialPrograms::Prewarm(std::span<const core::MaterialProgramRef> programs,
                               std::span<const core::GeneratedMaterialShader> generated)
{
    m_impl->isExpecting = true;
    for (const core::MaterialProgramRef& ref : programs)
    {
        if (core::GeneratedMaterialShader::IsGeneratedName(ref.m_shader))
        {
            m_impl->foreseenGenerated.insert(ref.m_shader);
            const auto found = std::ranges::find_if(generated, [&ref](const core::GeneratedMaterialShader& shader) {
                return shader.m_desc->m_name == ref.m_shader;
            });
            if (found == generated.end())
            {
                REALITY_LOG(LogRenderer, Warning,
                            "The material shader of {} is not there: its pipelines are compiled when it is loaded",
                            ref.m_shader);
                continue;
            }
            m_impl->Require(MakeDefaultProgram(m_impl->registry, *found->m_desc), PipelineUrgency::Predicted,
                            found->m_desc);
            continue;
        }
        const core::MaterialShaderDesc* const shader = m_impl->registry.FindShader(ref.m_shader);
        if (shader == nullptr)
        {
            REALITY_LOG(LogRenderer, Warning, "The material shader {} of the programs to prepare does not exist",
                        ref.m_shader);
            continue;
        }
        MaterialProgram program = MakeDefaultProgram(m_impl->registry, *shader);
        bool isKnown = true;
        for (const auto& [name, value] : ref.m_options)
        {
            const auto option = std::ranges::find(shader->m_options, name, &core::MaterialOptionDesc::m_name);
            if (option == shader->m_options.end() || value >= option->m_valueCount)
            {
                REALITY_LOG(LogRenderer, Warning, "{} = {} is not an option of the material shader {}: not prepared", name,
                            value, ref.m_shader);
                isKnown = false;
                break;
            }
            program.options.Set(name, value);
        }
        if (isKnown)
        {
            m_impl->Require(program, PipelineUrgency::Predicted);
        }
    }
}

void MaterialPrograms::Update()
{
    const bool areAllReady = m_impl->readyCount == m_impl->entries.size();
    if (const bool isHiding = CVarHideUnready.Get(); isHiding != m_impl->isHiding)
    {
        m_impl->isHiding = isHiding;
        m_impl->version += areAllReady ? 0u : 1u;
    }
    if (areAllReady && m_impl->areMeshletsReady)
    {
        return;
    }
    for (std::size_t i = 0; i < m_impl->entries.size(); ++i)
    {
        m_impl->UpdateStatus(static_cast<MaterialProgramId>(i));
    }
    m_impl->UpdateMeshlets();
}

MaterialProgramId MaterialPrograms::GetUsable(MaterialProgramId id) const noexcept
{
    REALITY_ASSERT(ToPlace(id) < m_impl->entries.size());
    return m_impl->entries[ToPlace(id)].status == PipelineStatus::Ready ? id : MaterialProgramId::Fallback;
}

bool MaterialPrograms::IsPending(MaterialProgramId id) const noexcept
{
    REALITY_ASSERT(ToPlace(id) < m_impl->entries.size());
    return m_impl->entries[ToPlace(id)].status == PipelineStatus::Pending;
}

bool MaterialPrograms::IsHidden(MaterialProgramId id) const noexcept
{
    REALITY_ASSERT(ToPlace(id) < m_impl->entries.size());
    return m_impl->isHiding && m_impl->entries[ToPlace(id)].status == PipelineStatus::Pending;
}

bool MaterialPrograms::HasHidden() const noexcept
{
    return m_impl->isHiding && m_impl->readyCount != m_impl->entries.size();
}

bool MaterialPrograms::AreMeshletsReady() const noexcept
{
    return m_impl->areMeshletsReady;
}

std::uint32_t MaterialPrograms::GetVersion() const noexcept
{
    return m_impl->version;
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
