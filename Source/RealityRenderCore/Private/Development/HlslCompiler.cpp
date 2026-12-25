#include <RealityRenderCore/Development/HlslCompiler.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>
#include <RealityCore/Platform/PlatformProcess.h>
#include <RealityRenderCore/Shaders/ShaderKey.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <random>
#include <string_view>
#include <system_error>
#include <utility>

namespace reality::rendercore
{

namespace
{

constexpr std::int32_t kDefaultTimeoutMilliseconds = 30000;
// The one of the profiles of Shaders/CMakeLists.txt.
constexpr const char* kShaderModel = "6_6";

core::CVar<std::string> CVarCompiler("r.Shaders.Compiler", std::string(),
                                     "Path of dxc. Empty: the one that built the engine.",
                                     core::CVarFlags::StartupOnly | core::CVarFlags::DevelopmentOnly);
core::CVar<std::int32_t> CVarCompileTimeout("r.Shaders.CompileTimeout", kDefaultTimeoutMilliseconds,
                                            "Milliseconds for the compilation of each shader.",
                                            core::CVarFlags::DevelopmentOnly);

// The first letters of the profile, or empty for stages that are not compiled one by one.
std::string_view ProfilePrefix(nvrhi::ShaderType stage)
{
    switch (stage)
    {
    case nvrhi::ShaderType::Compute:
        return "cs";
    case nvrhi::ShaderType::Vertex:
        return "vs";
    case nvrhi::ShaderType::Hull:
        return "hs";
    case nvrhi::ShaderType::Domain:
        return "ds";
    case nvrhi::ShaderType::Geometry:
        return "gs";
    case nvrhi::ShaderType::Pixel:
        return "ps";
    case nvrhi::ShaderType::Amplification:
        return "as";
    case nvrhi::ShaderType::Mesh:
        return "ms";
    default:
        return {};
    }
}

// A folder of its own for each compilation, removed with what it has.
class TemporaryFolder
{
public:
    TemporaryFolder()
    {
        static std::atomic<std::uint64_t> counter{0};
        std::error_code error;
        const std::filesystem::path base = std::filesystem::temp_directory_path(error);
        if (error)
        {
            return;
        }
        std::random_device random;
        // Other processes use the same base: create_directory tells whether the name was free.
        for (int attempt = 0; attempt < 16; ++attempt)
        {
            std::filesystem::path path = base / ("reality-hlsl-" + std::to_string(random()) + "-" +
                                                 std::to_string(counter.fetch_add(1)));
            if (std::filesystem::create_directory(path, error))
            {
                m_path = std::move(path);
                return;
            }
        }
    }

    ~TemporaryFolder()
    {
        if (!m_path.empty())
        {
            std::error_code error;
            std::filesystem::remove_all(m_path, error);
        }
    }

    TemporaryFolder(const TemporaryFolder&) = delete;
    TemporaryFolder& operator=(const TemporaryFolder&) = delete;

    // Empty if it could not be created.
    const std::filesystem::path& GetPath() const noexcept { return m_path; }

private:
    std::filesystem::path m_path;
};

} // namespace

HlslCompilerDesc HlslCompiler::GetBuildDesc()
{
    const std::string chosen = CVarCompiler.Get();
    HlslCompilerDesc desc;
    desc.compiler = core::Paths::FromUtf8(chosen.empty() ? std::string_view(REALITY_DXC) : std::string_view(chosen))
                        .value_or(std::filesystem::path());
    desc.sourceRoot = core::Paths::FromUtf8(REALITY_SHADER_SOURCE_DIR).value_or(std::filesystem::path());
    desc.shaderModel = kShaderModel;
    desc.targetEnvironment = REALITY_SHADER_TARGET_ENV;
    desc.timeout = std::chrono::milliseconds(std::max(CVarCompileTimeout.Get(), 1));
    return desc;
}

HlslCompiler::HlslCompiler(HlslCompilerDesc desc)
    : m_desc(std::move(desc))
{
}

bool HlslCompiler::Compile(const ShaderKey& key, std::vector<std::byte>& spirv, std::string& error) const
{
    const std::string_view prefix = ProfilePrefix(key.stage);
    if (prefix.empty())
    {
        error = "shaders of its stage cannot be compiled";
        return false;
    }
    const std::optional<std::filesystem::path> relative = core::Paths::FromUtf8(key.path + ".hlsl");
    if (key.path.empty() || key.entry.empty() || !relative || relative->has_root_path() ||
        key.path.find('\\') != std::string::npos || key.path.find("..") != std::string::npos)
    {
        error = "\"" + key.path + "\" with the entry \"" + key.entry + "\" is not a valid shader path";
        return false;
    }

    const TemporaryFolder folder;
    if (folder.GetPath().empty())
    {
        error = "cannot create a temporary folder";
        return false;
    }
    const std::filesystem::path output = folder.GetPath() / "shader.spv";
    const std::optional<std::string> source = core::Paths::ToUtf8(m_desc.sourceRoot / *relative);
    const std::optional<std::string> includes = core::Paths::ToUtf8(m_desc.sourceRoot);
    const std::optional<std::string> target = core::Paths::ToUtf8(output);
    if (!source || !includes || !target)
    {
        error = "a path of the compilation is not valid Unicode";
        return false;
    }

    // The options of the shader cooker (Tools/AssetCooker, ShaderCompiler).
    std::vector<std::string> arguments = {"-T",     std::string(prefix) + "_" + m_desc.shaderModel,
                                          "-E",     key.entry,
                                          "-spirv", "-fspv-target-env=" + m_desc.targetEnvironment,
                                          "-WX"};
    for (const ShaderDefine& define : key.permutation.GetDefines())
    {
        arguments.push_back("-D");
        arguments.push_back(define.name + "=" + std::to_string(define.value));
    }
    arguments.insert(arguments.end(), {"-I", *includes, "-Fo", *target, *source});

    const core::ProcessResult result = core::PlatformProcess::Run(m_desc.compiler, arguments, m_desc.timeout);
    const std::string compiler = core::Paths::ToUtf8(m_desc.compiler).value_or("dxc");
    switch (result.status)
    {
    case core::ProcessStatus::NotStarted:
        error = "cannot run " + compiler + ": " + result.output;
        return false;
    case core::ProcessStatus::TimedOut:
        error = compiler + " did not finish in " + std::to_string(m_desc.timeout.count()) + " ms\n" + result.output;
        return false;
    case core::ProcessStatus::Crashed:
        error = compiler + " crashed\n" + result.output;
        return false;
    case core::ProcessStatus::Cancelled: // Never: it is run without ProcessRunOptions.
    case core::ProcessStatus::Exited:
        break;
    }
    if (result.exitCode != 0)
    {
        error = compiler + " failed with the code " + std::to_string(result.exitCode) + "\n" + result.output;
        return false;
    }
    std::optional<std::vector<std::byte>> code = core::FileSystem::ReadBinary(output);
    if (!code)
    {
        error = compiler + " wrote no output\n" + result.output;
        return false;
    }
    spirv = std::move(*code);
    return true;
}

} // namespace reality::rendercore
