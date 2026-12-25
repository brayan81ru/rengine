#include <Material/GeneratedShaderCompiler.h>

#include <Cache/CookVersions.h>
#include <Material/DxcMessageMapper.h>
#include <Material/ShaderCache.h>
#include <Material/ShaderIncludes.h>
#include <Shader/ShaderCompiler.h>

#include <RealityAssetMeta/MaterialGraph/CompiledMaterialGraph.h>
#include <RealityCore/Hash/Fnv1a64.h>
#include <RealityCore/Material/MaterialShaderRegistry.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Serialization/BinaryWriter.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <future>
#include <memory>
#include <random>
#include <span>
#include <string>
#include <system_error>
#include <utility>

namespace reality::cooker
{

namespace
{

constexpr const char* kProfile = "ps_6_6"; // As the material shaders of Shaders/CMakeLists.txt.

struct EntryPoint
{
    core::MaterialEntryPoint m_entryPoint = core::MaterialEntryPoint::GBuffer;
    const char* m_name = "";
};

struct EntryResult
{
    std::vector<std::byte> m_spirv{};
    std::string m_error{};
};

std::filesystem::path Absolute(const std::filesystem::path& path)
{
    std::error_code error;
    const std::filesystem::path result = path.empty() ? path : std::filesystem::absolute(path, error);
    return error ? path : result;
}

// The compiler is the library next to dxc, which may be all that changes with a new version.
std::uint64_t HashCompiler(const std::filesystem::path& compiler)
{
    const std::filesystem::path folder = compiler.parent_path();
    core::BinaryWriter hashes;
    for (const std::filesystem::path& file :
         {compiler, folder / "dxcompiler.dll", folder / "libdxcompiler.so", folder / "libdxcompiler.dylib",
          folder / ".." / "lib" / "libdxcompiler.so", folder / ".." / "lib" / "libdxcompiler.dylib"})
    {
        if (const auto content = core::FileSystem::ReadBinary(file))
        {
            hashes.Write<std::uint64_t>(core::Fnv1a64::Hash(std::span<const std::byte>(*content)));
        }
    }
    const std::vector<std::byte> bytes = hashes.Take();
    return core::Fnv1a64::Hash(std::span<const std::byte>(bytes));
}

} // namespace

GeneratedShaderCompiler::GeneratedShaderCompiler(ShaderTools tools, std::filesystem::path includeDirectory,
                                                 std::filesystem::path cacheDirectory)
    : m_tools(std::move(tools))
    , m_includeDirectory(Absolute(includeDirectory))
    , m_cacheDirectory(Absolute(cacheDirectory))
{
    // Absolute paths: ShaderToolRunner changes the working directory while spirv-val runs.
    m_tools.compiler = Absolute(m_tools.compiler);
    m_tools.validator = Absolute(m_tools.validator);
    if (!m_cacheDirectory.empty())
    {
        m_compilerHash = HashCompiler(m_tools.compiler);
    }
    std::random_device random;
    std::error_code error;
    m_workDirectory = std::filesystem::temp_directory_path(error) /
                      ("reality-graph-" + std::to_string(random()) + "-" + std::to_string(random()));
}

GeneratedShaderCompiler::~GeneratedShaderCompiler()
{
    std::error_code error;
    std::filesystem::remove_all(m_workDirectory, error);
}

std::optional<core::GeneratedMaterialShader>
GeneratedShaderCompiler::Compile(const assetmeta::CompiledMaterialGraph& graph,
                                 const core::MaterialShaderRegistry& shaders,
                                 std::vector<assetmeta::MaterialGraphDiagnostic>& diagnostics) const
{
    const auto fail = [&diagnostics](std::string message) {
        diagnostics.push_back({assetmeta::MaterialGraphDiagnostic::Severity::Error, {}, std::move(message)});
        return std::nullopt;
    };
    const core::ShaderBaseDesc* const base = shaders.FindShaderBase(graph.m_shader.m_shaderBase);
    if (base == nullptr)
    {
        return fail("the shader base \"" + graph.m_shader.m_shaderBase + "\" is not registered");
    }
    std::vector<EntryPoint> entryPoints{{core::MaterialEntryPoint::Masked, "maskedPS"},
                                        {core::MaterialEntryPoint::GBuffer, "gbufferPS"}};
    if (base->m_canBlend)
    {
        entryPoints.push_back({core::MaterialEntryPoint::Forward, "forwardPS"});
    }

    const ShaderCache cache(m_cacheDirectory);
    std::vector<std::byte> key;
    if (!m_cacheDirectory.empty())
    {
        core::BinaryWriter writer;
        writer.Write<std::uint32_t>(CookVersions::kMaterialGraph);
        writer.WriteString(m_tools.targetEnvironment);
        writer.WriteString(kProfile);
        writer.Write<std::uint64_t>(m_compilerHash);
        for (const EntryPoint& entry : entryPoints)
        {
            writer.WriteString(entry.m_name);
        }
        for (const auto& [name, hash] : ShaderIncludes::Hash(graph.m_hlsl, m_includeDirectory))
        {
            writer.WriteString(name);
            writer.Write<std::uint64_t>(hash);
        }
        writer.WriteString(graph.m_hlsl);
        key = writer.Take();
    }

    std::optional<std::vector<core::MaterialEntryCode>> code = cache.Find(key);
    if (!code)
    {
        const std::string name = std::to_string(m_nextFile.fetch_add(1)) + ".hlsl";
        const std::filesystem::path source = m_workDirectory / name;
        if (!core::FileSystem::CreateDirectories(m_workDirectory) || !core::FileSystem::WriteText(source, graph.m_hlsl))
        {
            return fail("cannot write a temporary file for DXC");
        }
        const auto compile = [this, &source](const EntryPoint& entry) {
            ShaderCompileRequest request;
            request.source = source;
            request.includeDirectory = m_includeDirectory;
            request.output = source;
            request.output += std::string(".") + entry.m_name + ".spv";
            request.profile = kProfile;
            request.entry = entry.m_name;
            EntryResult result;
            if (ShaderCompiler::Compile(request, m_tools, result.m_error))
            {
                if (auto spirv = core::FileSystem::ReadBinary(request.output))
                {
                    result.m_spirv = std::move(*spirv);
                }
                else
                {
                    result.m_error = "cannot read what DXC wrote";
                }
            }
            return result;
        };
        std::vector<std::future<EntryResult>> running;
        for (const EntryPoint& entry : entryPoints)
        {
            running.push_back(std::async(std::launch::async, compile, std::cref(entry)));
        }

        code.emplace();
        bool hasFailed = false;
        const std::size_t previous = diagnostics.size();
        for (std::size_t i = 0; i < running.size(); ++i)
        {
            EntryResult result = running[i].get();
            if (result.m_error.empty())
            {
                code->push_back({entryPoints[i].m_entryPoint, std::move(result.m_spirv)});
                continue;
            }
            hasFailed = true;
            // Every entry point compiles the same code: a message once.
            for (assetmeta::MaterialGraphDiagnostic& diagnostic :
                 DxcMessageMapper::Map(result.m_error, name, graph))
            {
                if (std::find(diagnostics.begin() + static_cast<std::ptrdiff_t>(previous), diagnostics.end(),
                              diagnostic) == diagnostics.end())
                {
                    diagnostics.push_back(std::move(diagnostic));
                }
            }
        }
        if (hasFailed)
        {
            return std::nullopt;
        }
        cache.Store(key, *code);
    }

    core::GeneratedMaterialShader result;
    result.m_entries = std::move(*code);
    auto desc = std::make_shared<core::MaterialShaderDesc>(graph.m_shader);
    desc->m_shader = core::GeneratedMaterialShader::MakePath(core::GeneratedMaterialShader::HashCode(result.m_entries));
    result.m_desc = std::move(desc);
    return result;
}

} // namespace reality::cooker
