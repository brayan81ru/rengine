#include <Shader/ShaderCommandLine.h>

#include <RealityCore/Platform/Paths.h>

#include <algorithm>
#include <cstddef>
#include <map>
#include <string_view>

namespace reality::cooker
{

namespace
{

bool IsLetter(char c) noexcept
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_';
}

bool IsDigit(char c) noexcept
{
    return c >= '0' && c <= '9';
}

bool IsIdentifier(std::string_view text) noexcept
{
    return !text.empty() && IsLetter(text.front()) &&
           std::ranges::all_of(text, [](char c) { return IsLetter(c) || IsDigit(c); });
}

// Such as "cs_6_6".
bool IsProfile(std::string_view text) noexcept
{
    constexpr std::string_view kStages[] = {"cs_", "vs_", "hs_", "ds_", "gs_", "ps_", "as_", "ms_", "lib_"};
    return std::ranges::any_of(kStages,
                               [text](std::string_view stage)
                               {
                                   const std::string_view model = text.substr(std::min(stage.size(), text.size()));
                                   return text.starts_with(stage) && model.size() == 3 && IsDigit(model[0]) &&
                                          model[1] == '_' && IsDigit(model[2]);
                               });
}

// NAME=<unsigned integer without leading zeros>, as ShaderPermutation writes it.
bool IsDefine(std::string_view text) noexcept
{
    const std::size_t equals = text.find('=');
    if (equals == std::string_view::npos || !IsIdentifier(text.substr(0, equals)))
    {
        return false;
    }
    const std::string_view value = text.substr(equals + 1);
    return !value.empty() && std::ranges::all_of(value, IsDigit) && (value.size() == 1 || value.front() != '0');
}

// Such as "Sandbox/Quad": identifiers, which are also the namespaces of the generated header.
bool IsShaderName(std::string_view text) noexcept
{
    for (;;)
    {
        const std::size_t slash = text.find('/');
        if (!IsIdentifier(text.substr(0, slash)))
        {
            return false;
        }
        if (slash == std::string_view::npos)
        {
            return true;
        }
        text.remove_prefix(slash + 1);
    }
}

// The options of a command, by name, each one once; "--define" and the positional arguments apart.
struct Options
{
    std::map<std::string, std::string, std::less<>> values;
    std::vector<std::string> defines;
    std::vector<std::string> files;
};

std::optional<Options> Read(std::span<const std::string> arguments, std::string& error)
{
    Options options;
    for (std::size_t i = 0; i < arguments.size(); ++i)
    {
        const std::string& argument = arguments[i];
        if (argument.starts_with("--cvar="))
        {
            continue;
        }
        if (!argument.starts_with("--"))
        {
            options.files.push_back(argument);
            continue;
        }
        if (i + 1 >= arguments.size())
        {
            error = argument + " needs a value";
            return std::nullopt;
        }
        const std::string& value = arguments[++i];
        if (argument == "--cvar")
        {
            continue;
        }
        if (argument == "--define")
        {
            options.defines.push_back(value);
        }
        else if (!options.values.emplace(argument, value).second)
        {
            error = argument + " is given twice";
            return std::nullopt;
        }
    }
    return options;
}

// Takes an option out. Empty, with the reason in error, if it is missing.
std::optional<std::string> Take(Options& options, std::string_view name, std::string& error)
{
    const auto at = options.values.find(name);
    if (at == options.values.end() || at->second.empty())
    {
        error = std::string(name) + " is required";
        return std::nullopt;
    }
    std::string value = std::move(at->second);
    options.values.erase(at);
    return value;
}

bool TakePath(Options& options, std::string_view name, std::filesystem::path& path, std::string& error)
{
    const std::optional<std::string> value = Take(options, name, error);
    if (!value)
    {
        return false;
    }
    std::optional<std::filesystem::path> converted = core::Paths::FromUtf8(*value);
    if (!converted)
    {
        error = std::string(name) + " is not a valid path";
        return false;
    }
    path = std::move(*converted);
    return true;
}

bool ReadCompile(Options& options, ShaderTools& tools, ShaderCompileRequest& request, std::string& error)
{
    if (!TakePath(options, "--dxc", tools.compiler, error) ||
        !TakePath(options, "--source", request.source, error) ||
        !TakePath(options, "--include", request.includeDirectory, error) ||
        !TakePath(options, "--output", request.output, error) ||
        !TakePath(options, "--depfile", request.dependencyFile, error))
    {
        return false;
    }
    const std::optional<std::string> profile = Take(options, "--profile", error);
    const std::optional<std::string> entry = profile ? Take(options, "--entry", error) : std::nullopt;
    if (!profile || !entry)
    {
        return false;
    }
    if (!IsProfile(*profile) || !IsIdentifier(*entry) || !options.files.empty())
    {
        error = "the profile, the entry point or an argument is not valid";
        return false;
    }
    request.profile = *profile;
    request.entry = *entry;

    // By name, as rendercore::ShaderPermutation: '=' sorts before any letter but after the digits.
    const auto nameOf = [](const std::string& define) { return std::string_view(define).substr(0, define.find('=')); };
    std::ranges::sort(options.defines, {}, nameOf);
    for (std::size_t i = 0; i < options.defines.size(); ++i)
    {
        if (!IsDefine(options.defines[i]))
        {
            error = "\"" + options.defines[i] + "\" is not NAME=<unsigned integer>";
            return false;
        }
        if (i > 0 && nameOf(options.defines[i - 1]) == nameOf(options.defines[i]))
        {
            error = "\"" + std::string(nameOf(options.defines[i])) + "\" is defined twice";
            return false;
        }
    }
    request.defines = std::move(options.defines);
    return true;
}

bool ReadLayouts(Options& options, ShaderLayoutRequest& request, std::string& error)
{
    const std::optional<std::string> name = Take(options, "--name", error);
    if (!name || !TakePath(options, "--header", request.header, error) ||
        !TakePath(options, "--stamp", request.stamp, error))
    {
        return false;
    }
    if (!IsShaderName(*name) || options.files.empty() || !options.defines.empty())
    {
        error = "the layouts command needs a name made of identifiers and .spv files";
        return false;
    }
    request.name = *name;
    for (const std::string& file : options.files)
    {
        std::optional<std::filesystem::path> path = core::Paths::FromUtf8(file);
        if (!path || path->empty())
        {
            error = "an input is not a valid path";
            return false;
        }
        request.shaders.push_back(std::move(*path));
    }
    return true;
}

} // namespace

std::optional<ShaderCommandLine::Command> ShaderCommandLine::Parse(std::span<const std::string> arguments,
                                                                   std::string& error)
{
    if (arguments.empty() || (arguments.front() != "compile" && arguments.front() != "layouts"))
    {
        error = "the first argument must be compile or layouts";
        return std::nullopt;
    }
    std::optional<Options> options = Read(arguments.subspan(1), error);
    if (!options)
    {
        return std::nullopt;
    }
    Command command{};
    const std::optional<std::string> target = Take(*options, "--target-env", error);
    if (!target || !TakePath(*options, "--spirv-val", command.tools.validator, error))
    {
        return std::nullopt;
    }
    command.tools.targetEnvironment = *target;
    const bool isRead = arguments.front() == "compile"
                            ? ReadCompile(*options, command.tools, command.request.emplace<ShaderCompileRequest>(), error)
                            : ReadLayouts(*options, command.request.emplace<ShaderLayoutRequest>(), error);
    if (!isRead)
    {
        return std::nullopt;
    }
    if (!options->values.empty())
    {
        error = "unknown argument \"" + options->values.begin()->first + "\"";
        return std::nullopt;
    }
    return command;
}

const char* ShaderCommandLine::Usage() noexcept
{
    return "ShaderCooker compile --dxc <file> --spirv-val <file> --target-env <env> --include <dir>\n"
           "    --source <file.hlsl> --profile <cs_6_6> --entry <name> [--define NAME=value]...\n"
           "    --output <file.spv> --depfile <file.d>\n"
           "ShaderCooker layouts --spirv-val <file> --target-env <env> --name <Folder/File>\n"
           "    --header <file.h> --stamp <file> <file.spv>...\n"
           "Both accept [--cvar name=value]...";
}

} // namespace reality::cooker
