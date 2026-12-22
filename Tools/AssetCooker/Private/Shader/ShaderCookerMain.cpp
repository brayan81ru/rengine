// Offline shader cooker: dxc, spirv-val and the C++ checks of the layouts. It runs while the engine is built,
// also for Shipping, so it needs none of the libraries of the asset cooker.
#include <Shader/ShaderCommandLine.h>
#include <Shader/ShaderCompiler.h>
#include <Shader/ShaderLayoutGenerator.h>

#include <RealityCore/CVar/CVar.h>
#include <RealityCore/CVar/CVarRegistry.h>
#include <RealityCore/Config/CVarCommandLine.h>
#include <RealityCore/Platform/PlatformCommandLine.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <variant>

namespace
{

constexpr int kExitSuccess = 0;
constexpr int kExitCookFailed = 1;
constexpr int kExitBadArguments = 2;
constexpr std::int32_t kDefaultTimeoutMilliseconds = 120000;

reality::core::CVar<std::int32_t> CVarTimeout("sys.Cooker.Shader.Timeout", kDefaultTimeoutMilliseconds,
                                              "Milliseconds for each run of dxc or spirv-val.");

} // namespace

int main()
{
    using namespace reality;

    const auto arguments = core::PlatformCommandLine::GetArguments();
    if (!arguments)
    {
        std::fputs("ShaderCooker: cannot read the command line\n", stderr);
        return kExitBadArguments;
    }
    std::string error;
    auto command = cooker::ShaderCommandLine::Parse(*arguments, error);
    if (!command)
    {
        std::fprintf(stderr, "ShaderCooker: %s\n%s\n", error.c_str(), cooker::ShaderCommandLine::Usage());
        return kExitBadArguments;
    }
    if (!core::CVarCommandLine::Load(*arguments, core::CVarRegistry::Get()).empty())
    {
        std::fputs("ShaderCooker: malformed --cvar option\n", stderr);
        return kExitBadArguments;
    }
    command->tools.timeout = std::chrono::milliseconds(std::max(CVarTimeout.Get(), 1));

    bool succeeded = false;
    if (const auto* compile = std::get_if<cooker::ShaderCompileRequest>(&command->request))
    {
        succeeded = cooker::ShaderCompiler::Compile(*compile, command->tools, error);
    }
    else
    {
        succeeded = cooker::ShaderLayoutGenerator::Generate(std::get<cooker::ShaderLayoutRequest>(command->request),
                                                            command->tools, error);
    }
    if (!succeeded)
    {
        std::fprintf(stderr, "error: %s\n", error.c_str());
        return kExitCookFailed;
    }
    return kExitSuccess;
}
