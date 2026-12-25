#include <Material/ShaderToolDefaults.h>

#include <RealityCore/Platform/Paths.h>

namespace reality::cooker
{

namespace
{

std::filesystem::path OrBuiltIn(const std::filesystem::path& given, const char* builtIn)
{
    return given.empty() ? core::Paths::FromUtf8(builtIn).value_or(std::filesystem::path()) : given;
}

} // namespace

ShaderTools ShaderToolDefaults::MakeTools(const std::filesystem::path& compiler,
                                          const std::filesystem::path& validator, std::chrono::milliseconds timeout)
{
    ShaderTools tools;
    tools.compiler = OrBuiltIn(compiler, REALITY_DXC);
    tools.validator = OrBuiltIn(validator, REALITY_SPIRV_VAL);
    tools.targetEnvironment = REALITY_SHADER_TARGET_ENV;
    tools.timeout = timeout;
    return tools;
}

std::filesystem::path ShaderToolDefaults::GetShaderDirectory(const std::filesystem::path& given)
{
    return OrBuiltIn(given, REALITY_SHADER_SOURCE_DIR);
}

} // namespace reality::cooker
