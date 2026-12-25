#include <Cook/GraphPreviewCommand.h>

#include <Material/GeneratedShaderCompiler.h>

#include <RealityAssetMeta/Material/MaterialResolver.h>
#include <RealityAssetMeta/Material/MaterialWriter.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphCompiler.h>
#include <RealityAssetMeta/MaterialGraph/MaterialGraphFile.h>
#include <RealityAssetMeta/MaterialGraph/MaterialNodeLibrary.h>
#include <RealityCore/Material/CoreMaterialShaders.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <optional>
#include <string_view>
#include <system_error>
#include <vector>

namespace reality::cooker
{

namespace
{

constexpr std::string_view kCommand = "--compile-graph";
constexpr std::uintmax_t kMaxGraphBytes = 16 * 1024 * 1024;

struct Arguments
{
    std::filesystem::path m_graph{};
    std::filesystem::path m_output{};
    std::filesystem::path m_cache{};
    std::string m_name{};
};

int Fail(const std::string& message)
{
    std::fprintf(stderr, "AssetCooker: %s\n", message.c_str());
    return 2;
}

void Print(const std::vector<assetmeta::MaterialGraphDiagnostic>& diagnostics)
{
    for (const assetmeta::MaterialGraphDiagnostic& diagnostic : diagnostics)
    {
        const bool isError = diagnostic.m_severity == assetmeta::MaterialGraphDiagnostic::Severity::Error;
        std::printf("%s %llu %s\n", isError ? "graph-error" : "graph-warning",
                    static_cast<unsigned long long>(diagnostic.m_node.m_value), diagnostic.m_message.c_str());
    }
    std::fflush(stdout);
}

// Empty, or what is wrong. The options of the tools and --cvar were read by the caller.
std::string Parse(std::span<const std::string> arguments, Arguments& result)
{
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string& argument = arguments[i];
        if (argument.starts_with("--cvar="))
        {
            continue;
        }
        if (i + 1 >= arguments.size())
        {
            return argument + " needs a value";
        }
        const std::string& value = arguments[++i];
        if (argument == "--cvar" || argument == "--dxc" || argument == "--spirv-val" || argument == "--shader-include")
        {
            continue;
        }
        if (argument == "--name")
        {
            result.m_name = value;
            continue;
        }
        std::filesystem::path* const target = argument == kCommand            ? &result.m_graph
                                              : argument == "--output"       ? &result.m_output
                                              : argument == "--shader-cache" ? &result.m_cache
                                                                             : nullptr;
        const auto path = core::Paths::FromUtf8(value);
        if (target == nullptr || !path || path->empty())
        {
            return "unknown argument or not a path: " + argument;
        }
        *target = *path;
    }
    if (result.m_graph.empty() || result.m_output.empty() ||
        !core::GeneratedMaterialShader::IsGeneratedName(result.m_name))
    {
        return "--compile-graph <file.rmatgraph> --name <asset path of the .rmat> --output <file.rmat> are required";
    }
    return {};
}

} // namespace

bool GraphPreviewCommand::IsRequested(std::span<const std::string> arguments) noexcept
{
    return std::find(arguments.begin(), arguments.end(), kCommand) != arguments.end();
}

int GraphPreviewCommand::Run(std::span<const std::string> arguments, const ShaderTools& tools,
                             const std::filesystem::path& shaderDirectory)
{
    Arguments given;
    if (const std::string error = Parse(arguments, given); !error.empty())
    {
        return Fail(error);
    }
    std::error_code status;
    if (!std::filesystem::is_regular_file(tools.compiler, status) ||
        !std::filesystem::is_regular_file(tools.validator, status) ||
        !std::filesystem::is_directory(shaderDirectory, status))
    {
        return Fail("DXC, spirv-val or the Shaders folder of the engine is missing: install the Vulkan SDK");
    }
    const std::uintmax_t size = std::filesystem::file_size(given.m_graph, status);
    const auto text =
        !status && size <= kMaxGraphBytes ? core::FileSystem::ReadText(given.m_graph) : std::nullopt;
    if (!text)
    {
        return Fail("the graph cannot be read, or is larger than 16 MiB");
    }

    core::MaterialShaderRegistry shaders;
    core::CoreMaterialShaders::Register(shaders);
    shaders.Freeze();
    const assetmeta::MaterialNodeLibrary library(shaders);
    std::vector<std::string> errors;
    const auto source = assetmeta::MaterialGraphFile::Read(*text, library, errors);
    std::vector<assetmeta::MaterialGraphDiagnostic> diagnostics;
    for (const std::string& message : errors)
    {
        diagnostics.push_back({assetmeta::MaterialGraphDiagnostic::Severity::Error, {}, message});
    }
    std::optional<core::GeneratedMaterialShader> program;
    if (source)
    {
        const auto compiled =
            assetmeta::MaterialGraphCompiler::Compile(*source, given.m_name, library, shaders, diagnostics);
        if (compiled)
        {
            const GeneratedShaderCompiler compiler(tools, shaderDirectory, given.m_cache);
            program = compiler.Compile(*compiled, shaders, diagnostics);
        }
    }
    if (!program)
    {
        Print(diagnostics);
        return 1;
    }

    assetmeta::MaterialSource material = assetmeta::MaterialGraphCompiler::MakeMaterial(*source, given.m_name);
    material.m_textures.clear(); // The editor binds its own.
    const auto description = assetmeta::MaterialResolver::Resolve(
        material, std::nullopt, *program->m_desc,
        [](std::string_view, core::MaterialTextureUsage) { return std::optional<core::AssetId>(); }, errors);
    Print(diagnostics);
    if (!description)
    {
        return Fail(errors.empty() ? "the material is not valid" : errors.front());
    }
    const std::vector<std::byte> bytes = assetmeta::MaterialWriter::Write(*description, &*program);
    if (!core::FileSystem::WriteBinary(given.m_output, bytes))
    {
        return Fail("cannot write the output");
    }
    return 0;
}

} // namespace reality::cooker
