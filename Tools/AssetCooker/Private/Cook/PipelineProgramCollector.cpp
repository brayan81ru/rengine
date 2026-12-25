#include <Cook/PipelineProgramCollector.h>

#include <RealityCore/Assets/AssetBuffer.h>
#include <RealityCore/Assets/MaterialView.h>
#include <RealityCore/Material/GeneratedMaterialShader.h>
#include <RealityCore/Material/MaterialProgramList.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <set>
#include <system_error>
#include <utility>

namespace reality::cooker
{
namespace
{

constexpr std::uintmax_t kMaxListBytes = 1024 * 1024;

} // namespace

PipelineProgramCollector::PipelineProgramCollector(const core::MaterialShaderRegistry& registry, CookReport& report,
                                                   bool requirePrograms)
    : m_registry(registry)
    , m_report(report)
    , m_requirePrograms(requirePrograms)
{
}

void PipelineProgramCollector::Reject(const std::string& message) const
{
    m_requirePrograms ? m_report.AddError(message) : m_report.AddWarning(message);
}

void PipelineProgramCollector::AddMaterial(const std::string& path, std::span<const std::byte> bytes)
{
    core::AssetBuffer buffer = core::AssetBuffer::Allocate(bytes.size());
    core::MaterialView view;
    if (!buffer.IsEmpty())
    {
        std::ranges::copy(bytes, buffer.GetBytes().begin());
    }
    if (buffer.IsEmpty() || core::MaterialView::Open(buffer.GetBytes(), view) != core::AssetReadResult::Success)
    {
        m_report.SetContext(path);
        m_report.AddError("the cooked material cannot be read back");
        return;
    }
    if (view.IsInstance())
    {
        return;
    }
    core::MaterialProgramRef program;
    program.m_shader = view.GetShader();
    if (view.HasProgram())
    {
        ++m_uses[std::move(program)]; // Its code is inside of the material: there is nothing to check.
        return;
    }
    for (const core::MaterialOption& option : view.GetOptions())
    {
        program.m_options.emplace(view.GetString(option.m_name), option.m_value);
    }
    Add(path, program, 1, false);
}

void PipelineProgramCollector::AddList(const std::filesystem::path& file)
{
    std::error_code status;
    if (!std::filesystem::exists(file, status))
    {
        return;
    }
    const std::string name = core::Paths::ToUtf8(file.filename()).value_or("?");
    m_report.SetContext(name);
    const std::uintmax_t size = std::filesystem::file_size(file, status);
    const auto text = !status && size <= kMaxListBytes ? core::FileSystem::ReadText(file) : std::nullopt;
    core::MaterialProgramList list;
    std::string error;
    if (!text)
    {
        m_report.AddError("cannot be read, or is larger than 1 MiB");
    }
    else if (!list.Parse(*text, error))
    {
        m_report.AddError(error);
    }
    for (const core::MaterialProgramRef& program : list.GetPrograms())
    {
        Add(name, program, 0, true);
    }
}

void PipelineProgramCollector::Add(const std::string& context, const core::MaterialProgramRef& given, std::size_t uses,
                                   bool strict)
{
    m_report.SetContext(context);
    // A name of the list of the project: a graph is only known by the material that was cooked with it.
    if (core::GeneratedMaterialShader::IsGeneratedName(given.m_shader))
    {
        const auto known = m_uses.find(core::MaterialProgramRef{given.m_shader, {}});
        if (known != m_uses.end())
        {
            known->second += uses;
        }
        else
        {
            m_report.AddWarning("there is no material graph \"" + given.m_shader + "\": its pipelines are not prepared");
        }
        return;
    }
    const core::MaterialShaderDesc* const shader = m_registry.FindShader(given.m_shader);
    if (shader == nullptr)
    {
        Reject("the material shader \"" + given.m_shader + "\" is not registered: its pipelines are not "
                            "prepared");
        return;
    }
    core::MaterialProgramRef program;
    program.m_shader = given.m_shader;
    for (const core::MaterialOptionDesc& option : shader->m_options)
    {
        program.m_options.emplace(option.m_name, option.m_defaultValue);
    }
    for (const auto& [name, value] : given.m_options)
    {
        const auto option = std::ranges::find(shader->m_options, name, &core::MaterialOptionDesc::m_name);
        if (option != shader->m_options.end() && value < option->m_valueCount)
        {
            program.m_options[name] = value;
            continue;
        }
        // In a material the renderer ignores the option and draws with the default, so that is the program to prepare.
        if (strict)
        {
            Reject(name + "=" + std::to_string(value) + " is not an option of the material shader \"" +
                                given.m_shader + "\": the program is not prepared");
            return;
        }
    }
    m_uses[std::move(program)] += uses;
}

std::vector<core::MaterialProgramRef> PipelineProgramCollector::GetPrograms() const
{
    std::vector<std::pair<core::MaterialProgramRef, std::size_t>> sorted(m_uses.begin(), m_uses.end());
    // Stable over the order of the map: shader and options.
    std::ranges::stable_sort(sorted, std::ranges::greater{}, &std::pair<core::MaterialProgramRef, std::size_t>::second);
    std::vector<core::MaterialProgramRef> programs;
    programs.reserve(sorted.size());
    for (auto& [program, uses] : sorted)
    {
        programs.push_back(std::move(program));
    }
    return programs;
}

void PipelineProgramCollector::CheckShaders(const std::filesystem::path& directory) const
{
    m_report.SetContext({});
    std::set<std::string> checked;
    for (const auto& [program, uses] : m_uses)
    {
        if (core::GeneratedMaterialShader::IsGeneratedName(program.m_shader))
        {
            continue;
        }
        const core::MaterialShaderDesc& shader = *m_registry.FindShader(program.m_shader);
        // As rendercore::ShaderKey::ToString names the files.
        std::string permutation;
        for (const auto& [name, value] : program.m_options)
        {
            permutation += "." + name + "-" + std::to_string(value);
        }
        const bool canBlend = m_registry.FindShaderBase(shader.m_shaderBase)->m_canBlend;
        for (const char* const entry : {"maskedPS", "gbufferPS", "forwardPS"})
        {
            if (!canBlend && std::string_view(entry) == "forwardPS")
            {
                continue;
            }
            const std::string file = shader.m_shader + "." + entry + permutation + ".spv";
            const auto relative = core::Paths::FromUtf8(file);
            std::error_code status;
            if (checked.insert(file).second &&
                (!relative || !std::filesystem::is_regular_file(directory / *relative, status)))
            {
                Reject("the material shader \"" + program.m_shader + "\" has no compiled SPIR-V: " + file);
            }
        }
    }
}

} // namespace reality::cooker
