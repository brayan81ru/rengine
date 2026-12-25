#include <Shader/ShaderCompiler.h>

#include <Shader/DependencyFile.h>
#include <Shader/ShaderToolRunner.h>

#include <RealityCore/Platform/FileSystem.h>
#include <RealityCore/Platform/Paths.h>

#include <optional>
#include <system_error>
#include <vector>

namespace reality::cooker
{

namespace
{

// Removes a partial file unless it was renamed.
struct Partial
{
    std::filesystem::path path;

    ~Partial()
    {
        std::error_code error;
        std::filesystem::remove(path, error);
    }
};

std::filesystem::path WithSuffix(const std::filesystem::path& path, const char* suffix)
{
    std::filesystem::path result = path;
    result += suffix;
    return result;
}

} // namespace

bool ShaderCompiler::Compile(const ShaderCompileRequest& request, const ShaderTools& tools, std::string& error)
{
    const Partial code{WithSuffix(request.output, ".tmp")};
    const bool listsDependencies = !request.dependencyFile.empty();
    const Partial list{listsDependencies ? WithSuffix(request.dependencyFile, ".tmp") : std::filesystem::path()};
    const std::optional<std::string> source = core::Paths::ToUtf8(request.source);
    const std::optional<std::string> includes = core::Paths::ToUtf8(request.includeDirectory);
    const std::optional<std::string> output = core::Paths::ToUtf8(request.output);
    const std::optional<std::string> partialCode = core::Paths::ToUtf8(code.path);
    const std::optional<std::string> partialList = core::Paths::ToUtf8(list.path);
    if (!source || !includes || !output || !partialCode || !partialList)
    {
        error = "a path of the compilation is not valid Unicode";
        return false;
    }
    if (!core::FileSystem::CreateDirectories(request.output.parent_path()) ||
        (listsDependencies && !core::FileSystem::CreateDirectories(request.dependencyFile.parent_path())))
    {
        error = "cannot create the folder of " + *output;
        return false;
    }

    std::vector<std::string> common = {"-T", request.profile,
                                       "-E", request.entry,
                                       "-spirv", "-fspv-target-env=" + tools.targetEnvironment,
                                       "-WX"};
    for (const std::string& define : request.defines)
    {
        common.push_back("-D");
        common.push_back(define);
    }
    common.insert(common.end(), {"-I", *includes});

    std::vector<std::string> compile = common;
    compile.insert(compile.end(), {"-Fo", *partialCode, *source});
    if (!ShaderToolRunner::Run(tools.compiler, compile, tools.timeout, error))
    {
        return false;
    }
    if (!ShaderToolRunner::RunOnFile(tools.validator, {"--target-env", tools.targetEnvironment}, code.path,
                                     tools.timeout, error))
    {
        return false;
    }

    if (listsDependencies)
    {
        // A second run, which only preprocesses: dxc does not write the list while it compiles.
        std::vector<std::string> depend = common;
        depend.insert(depend.end(), {"-MF", *partialList, *source});
        if (!ShaderToolRunner::Run(tools.compiler, depend, tools.timeout, error))
        {
            return false;
        }
        const std::optional<std::string> listed = core::FileSystem::ReadText(list.path);
        std::vector<std::string> dependencies = DependencyFile::ParseDxc(listed.value_or(std::string()));
        if (dependencies.empty())
        {
            error = "dxc did not list the files that " + *source + " includes";
            return false;
        }
        for (std::string& dependency : dependencies)
        {
            // '/' as separator on every OS.
            const std::optional<std::filesystem::path> path = core::Paths::FromUtf8(dependency);
            const std::optional<std::string> generic = path ? core::Paths::ToUtf8(*path) : std::nullopt;
            if (!generic)
            {
                error = "dxc listed a path that is not valid Unicode";
                return false;
            }
            dependency = *generic;
        }
        if (!core::FileSystem::WriteText(request.dependencyFile, DependencyFile::Format(*output, dependencies)))
        {
            error = "cannot write the dependencies of " + *output;
            return false;
        }
    }

    std::error_code renamed;
    std::filesystem::rename(code.path, request.output, renamed);
    if (renamed)
    {
        error = "cannot write " + *output + ": " + renamed.message();
        return false;
    }
    return true;
}

} // namespace reality::cooker
